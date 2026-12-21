// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   Showing the Smalltalk screen. The DisplayScreen's bits (1 black, 0 white,
//                  the top bit of a word leftmost) are copied to the frame buffer, 1:1 and
//                  centred : only the area BitBlt changed, and where the cursor was and is.
//                  The cursor (a 16 x 16 Form) is ORed onto the copy, not into the bits.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "stpc.h"

#define WHITE   (0xFF)
#define BLACK   (0x00)

static OOP shownDisplay = 0;                                                        // The DisplayScreen last drawn
static int shownWidth = 0,shownHeight = 0;
static int originX = 0,originY = 0;                                                 // Its top left on the display
static int lastCursorX = -1000,lastCursorY = -1000;
static bool redrawAll = true;

void SCRRedrawAll(void) {
    redrawAll = true;
    shownDisplay = 0;                                                               // (Clear round it too)
}

void SCRScreenPosition(int *x,int *y,int *w,int *h) {
    *x = originX;*y = originY;*w = shownWidth;*h = shownHeight;
}

/**
 * @brief      The cursor's 16 bits for a row of the screen (0 if the cursor is not on it).
 */
static uint16_t _CursorRow(int y) {
    if (intCursorOop == 0 || OMIsInteger(intCursorOop) || y < intCursorY || y >= intCursorY + 16) return 0;
    OOP bits = OMFetchPointer(intCursorOop,0);
    if (OMIsInteger(bits) || OMWordLength(bits) < 16) return 0;
    return OMFetchWord(bits,y - intCursorY);
}

/**
 * @brief      Draw rows y1..y2-1, columns x1..x2-1 of the Smalltalk screen.
 */
static void _DrawArea(OOP bits,int raster,int x1,int y1,int x2,int y2) {
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > shownWidth) x2 = shownWidth;
    if (y2 > shownHeight) y2 = shownHeight;
    if (x1 >= x2 || y1 >= y2) return;
    uint8_t *fb = DSPGetFrameBuffer();
    uint16_t *words = OMObject(bits) + 2;
    for (int y = y1;y < y2;y++) {
        uint16_t *row = words + y * raster;
        uint32_t cursor = _CursorRow(y);
        uint8_t *out = fb + (originY + y) * DSP_STRIDE + (originX + x1) * DSP_BYTES_PER_PIXEL;
        for (int x = x1;x < x2;x++) {
            int bit = (row[x >> 4] >> (15 - (x & 15))) & 1;
            int cx = x - intCursorX;
            if (cx >= 0 && cx < 16 && ((cursor >> (15 - cx)) & 1)) bit = 1;
            uint8_t c = bit ? BLACK : WHITE;
            *out++ = c;*out++ = c;*out++ = c;
        }
    }
    DSPFlush(originY + y1,y2 - y1);
}

/**
 * @brief      Bring the display up to date with the Smalltalk screen.
 */
void SCRUpdate(void) {
    if (intDisplayOop == 0 || OMIsInteger(intDisplayOop) || OMIsFree(intDisplayOop)) return;
    OOP bits = OMFetchPointer(intDisplayOop,0);
    OOP w = OMFetchPointer(intDisplayOop,1),h = OMFetchPointer(intDisplayOop,2);
    if (!OMIsInteger(w) || !OMIsInteger(h) || OMIsInteger(bits)) return;
    int width = OMIntegerValue(w),height = OMIntegerValue(h),raster = (width + 15) / 16;
    if (width <= 0 || height <= 0 || width > DSP_WIDTH || height > DSP_HEIGHT ||
                (uint32_t)(raster * height) > OMWordLength(bits)) return;
    if (intDisplayOop != shownDisplay || width != shownWidth || height != shownHeight) {
        shownDisplay = intDisplayOop;shownWidth = width;shownHeight = height;     // A new screen : clear round it
        originX = (DSP_WIDTH - width) / 2;originY = (DSP_HEIGHT - height) / 2;
        DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x404040);
        DSPFlush(0,DSP_HEIGHT);
        redrawAll = true;
    }
    if (redrawAll) {
        redrawAll = false;
        bbDirtyX1 = 1;bbDirtyX2 = 0;
        _DrawArea(bits,raster,0,0,width,height);
    } else {
        if (bbDirtyX2 >= bbDirtyX1) {
            _DrawArea(bits,raster,bbDirtyX1,bbDirtyY1,bbDirtyX2,bbDirtyY2);
            bbDirtyX1 = 1;bbDirtyX2 = 0;
        }
        if (lastCursorX != intCursorX || lastCursorY != intCursorY) {              // Where the cursor was
            _DrawArea(bits,raster,lastCursorX,lastCursorY,lastCursorX + 16,lastCursorY + 16);
        }
        _DrawArea(bits,raster,intCursorX,intCursorY,intCursorX + 16,intCursorY + 16);  // and is
    }
    lastCursorX = intCursorX;lastCursorY = intCursorY;
}
