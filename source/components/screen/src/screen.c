// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   Showing the Smalltalk screen. The DisplayScreen's bits (1 black, 0 white,
//                  the top bit of a word leftmost) are copied to the frame buffer, 1:1 and
//                  centred : only the area BitBlt changed, and where the cursor was and is.
//                  The cursor (a 16 x 16 Form) is ORed onto the copy, not into the bits.
//
//                  The interpreter's core decides what to draw each frame (a "job" : the
//                  bits, the areas, the cursor) ; the drawing is done on the board's second
//                  core, in a task, while the interpreter goes on (in the runtime, at once).
//                  If the last job is not finished, the frame is skipped and the areas wait.
//                  The bits are read in place, so the object memory must not move them while
//                  a job runs : it calls SCRWaitIdle() (as a hook) before it compacts or loads.
//
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <string.h>
#include "stpc.h"

#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#define SCREEN_TASK_CORE        (1)                                                 // With USB, which is mostly idle
#define SCREEN_TASK_PRIORITY    (6)                                                 // Above USB (5), which polls : it waits between frames
#endif

#define BACKGROUND_BYTE (0x40)                                                      // Round the Smalltalk screen : dark grey
#define PART        (128)                                                           // Dots that are drawn together, as DSPRowOutput() likes it
#define MAX_AREAS   (3)

typedef struct {
    int x1,y1,x2,y2;
} AREA;

typedef struct {                                                                    // A frame's drawing
    const uint16_t *words;                                                          // The bits (in the object memory)
    int raster,width,height;
    bool isNew;                                                                     // A new screen : draw round it too
    int areaCount;
    AREA areas[MAX_AREAS];
    uint16_t cursor[16];                                                            // The cursor, copied
    int cursorX,cursorY;
} JOB;

static JOB job;
static volatile bool busy = false;                                                  // A job is being drawn
volatile uint32_t scrJobsPosted = 0,scrJobsDone = 0;                               // (Counts, for the log)

static OOP shownDisplay = 0;                                                        // The DisplayScreen last drawn
static int shownWidth = 0,shownHeight = 0;
static int originX = 0,originY = 0;                                                 // Its top left on the display
static int lastCursorX = -1000,lastCursorY = -1000;
static bool redrawAll = true;
static uint8_t expand[256][24];                                                     // A byte of bits : 8 RGB pixels

#ifndef RUNTIME
static TaskHandle_t screenTask = NULL;
#endif

void SCRRedrawAll(void) {
    redrawAll = true;
    shownDisplay = 0;                                                               // (Clear round it too)
}

void SCRForget(void) {                                                              // There is no image : its size isn't known
    SCRRedrawAll();
    shownWidth = shownHeight = 0;
}

void SCRScreenPosition(int *x,int *y,int *w,int *h) {
    *x = originX;*y = originY;*w = shownWidth;*h = shownHeight;
}

// *******************************************************************************************
//
//                                  Drawing (either core)
//
// *******************************************************************************************

/**
 * @brief      Draw rows y1..y2-1, columns x1..x2-1 of the job's screen : whole bytes of
 *             bits at a time, through the table, then the cursor over them. Each row is built
 *             in internal RAM, and the display's DMA copies it. (Written to the frame buffer
 *             through the cache, and the whole of it written back at once, the other core
 *             sometimes read the wrong memory, and stopped.)
 *
 *             DSPRowOutput() likes PARTs of the display's width, so a little more is drawn on
 *             each side : the screen there, or the background.
 */
static void _DrawArea(const JOB *j,const AREA *a) {
    int x1 = a->x1 < 0 ? 0 : a->x1,y1 = a->y1 < 0 ? 0 : a->y1;
    int x2 = a->x2 > j->width ? j->width : a->x2,y2 = a->y2 > j->height ? j->height : a->y2;
    if (j->isNew) { x1 = y1 = 0;x2 = j->width;y2 = j->height; }
    if (x1 >= x2 || y1 >= y2) return;
    int left = (originX + x1) & ~(PART - 1),right = (originX + x2 + PART - 1) & ~(PART - 1);  // On the display
    if (j->isNew) { left = 0;right = DSP_WIDTH; }
    if (right > DSP_WIDTH) right = DSP_WIDTH;
    x1 = (left > originX) ? (left - originX) & ~7 : 0;                              // The screen's, in whole bytes
    x2 = (right - originX < j->width) ? right - originX : j->width;
    const int from = j->isNew ? 0 : originY + y1,to = j->isNew ? DSP_HEIGHT : originY + y2;
    for (int line = from;line < to;line++) {
        const int y = line - originY;
        uint8_t *whole = DSPRowBuffer(),*pixels = whole + originX * DSP_BYTES_PER_PIXEL;
        const bool isScreen = (y >= 0 && y < j->height);
        if (!isScreen || left < originX || right > originX + j->width)              // Beside, above or below it
            memset(whole + left * DSP_BYTES_PER_PIXEL,BACKGROUND_BYTE,(right - left) * DSP_BYTES_PER_PIXEL);
        if (isScreen) {
            const uint16_t *row = j->words + y * j->raster;
            for (int x = x1;x < x2;x += 8) {                                        // 8 pixels
                uint16_t w = row[x >> 4];
                uint8_t bits = (x & 8) ? (w & 0xFF) : (w >> 8);
                int n = (x2 - x < 8) ? x2 - x : 8;
                memcpy(pixels + x * DSP_BYTES_PER_PIXEL,expand[bits],n * DSP_BYTES_PER_PIXEL);
            }
            int cy = y - j->cursorY;                                                // The cursor : black where it is set
            if (cy >= 0 && cy < 16 && j->cursor[cy] != 0) {
                for (int i = 0;i < 16;i++) {
                    int x = j->cursorX + i;
                    if (x < x1 || x >= x2 || !(j->cursor[cy] & (0x8000 >> i))) continue;
                    memset(pixels + x * DSP_BYTES_PER_PIXEL,0,DSP_BYTES_PER_PIXEL);
                }
            }
        }
        DSPRowOutput(whole,left * DSP_BYTES_PER_PIXEL,(right - left) * DSP_BYTES_PER_PIXEL,line,1);
    }
}

static void _DrawJob(const JOB *j) {
    for (int i = 0;i < (j->isNew ? 1 : j->areaCount);i++) _DrawArea(j,&j->areas[i]);
}

#ifndef RUNTIME
static void _ScreenTask(void *parameter) {
    while (true) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        _DrawJob(&job);
        scrJobsDone++;
        busy = false;
    }
}
#endif

/**
 * @brief      Wait until the last job is drawn : before the bits may move (the object
 *             memory's hook), or the frame buffer is drawn on by anything else.
 */
void SCRWaitIdle(void) {
    while (busy) {}
}

// *******************************************************************************************
//
//                              Deciding what to draw (core 0)
//
// *******************************************************************************************

static void _Initialise(void) {
    static bool done = false;
    if (done) return;
    done = true;
    for (int b = 0;b < 256;b++) {
        for (int i = 0;i < 8;i++) memset(expand[b] + i * 3,(b & (0x80 >> i)) ? 0x00 : 0xFF,3);
    }
    omBeforeMove = SCRWaitIdle;
    #ifndef RUNTIME
    xTaskCreatePinnedToCore(_ScreenTask,"screen",4096,NULL,SCREEN_TASK_PRIORITY,&screenTask,SCREEN_TASK_CORE);
    #endif
}

static void _AddArea(int x1,int y1,int x2,int y2) {
    if (job.areaCount < MAX_AREAS) job.areas[job.areaCount++] = (AREA){ x1,y1,x2,y2 };
}

/**
 * @brief      Bring the display up to date with the Smalltalk screen (each frame).
 *
 * @return     true if there was anything new
 */
bool SCRUpdate(void) {
    _Initialise();
    if (busy) return false;                                                         // Still drawing : next frame
    if (intDisplayOop == 0 || OMIsInteger(intDisplayOop) || OMIsFree(intDisplayOop)) return false;
    OOP bits = OMFetchPointer(intDisplayOop,0);
    OOP w = OMFetchPointer(intDisplayOop,1),h = OMFetchPointer(intDisplayOop,2);
    if (!OMIsInteger(w) || !OMIsInteger(h) || OMIsInteger(bits)) return false;
    int width = OMIntegerValue(w),height = OMIntegerValue(h),raster = (width + 15) / 16;
    if (width <= 0 || height <= 0 || width > DSP_WIDTH || height > DSP_HEIGHT ||
                (uint32_t)(raster * height) > OMWordLength(bits)) return false;
    bool isNew = false;
    if (intDisplayOop != shownDisplay || width != shownWidth || height != shownHeight) {
        shownDisplay = intDisplayOop;shownWidth = width;shownHeight = height;     // A new screen : clear round it
        originX = (DSP_WIDTH - width) / 2;originY = (DSP_HEIGHT - height) / 2;
        redrawAll = isNew = true;
    }
    job.isNew = isNew;
    job.words = OMObject(bits) + 2;job.raster = raster;job.width = width;job.height = height;
    job.areaCount = 0;
    const bool isChanged = redrawAll || bbDirtyX2 >= bbDirtyX1 || lastCursorX != intCursorX || lastCursorY != intCursorY;
    job.cursorX = intCursorX;job.cursorY = intCursorY;
    memset(job.cursor,0,sizeof(job.cursor));
    if (intCursorOop != 0 && !OMIsInteger(intCursorOop)) {
        OOP c = OMFetchPointer(intCursorOop,0);
        if (!OMIsInteger(c) && OMWordLength(c) >= 16) for (int i = 0;i < 16;i++) job.cursor[i] = OMFetchWord(c,i);
    }
    if (redrawAll) {
        redrawAll = false;
        bbDirtyX1 = 1;bbDirtyX2 = 0;
        _AddArea(0,0,width,height);
    } else {
        if (bbDirtyX2 >= bbDirtyX1) {
            _AddArea(bbDirtyX1,bbDirtyY1,bbDirtyX2,bbDirtyY2);
            bbDirtyX1 = 1;bbDirtyX2 = 0;
        }
        if (lastCursorX != intCursorX || lastCursorY != intCursorY)                 // Where the cursor was
            _AddArea(lastCursorX,lastCursorY,lastCursorX + 16,lastCursorY + 16);
        _AddArea(intCursorX,intCursorY,intCursorX + 16,intCursorY + 16);           // and is
    }
    lastCursorX = intCursorX;lastCursorY = intCursorY;
    #ifdef RUNTIME
    _DrawJob(&job);
    #else
    busy = true;
    scrJobsPosted++;
    xTaskNotifyGive(screenTask);
    #endif
    return isChanged;
}
