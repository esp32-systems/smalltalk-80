// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      menu.c
//      Purpose :   The system menu : choose an image, save the running one, reset.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen opens it, over the Smalltalk screen, and Smalltalk stops while it is
//      open. It lists the images on the storage (VirtualImage, and the .im files).
//
//          Up, down                        Move
//          Return                          Start the image (and start from it from now on)
//          S                               Save : the image saves itself (as its own save
//                                          does), to its file if that is a .im, else to
//                                          snapshot.im. Needs HostFiles.st filed in.
//          R                               Reset : load the running image again
//          Print Screen, Escape, Backspace Close it
//
//      (As the C65 emulator's disk menu.) It is drawn with the image's own font, the
//      default text style's (TextConstants at: #DefaultTextStyle), at twice its size.
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "stpc.h"
#include "app.h"
#include "usb_keycodes.h"

#define MAX_IMAGES      (32)
#define LIST_ROWS       (10)
#define SCALE           (2)                                                         // Pixel size
#define LINE_HEIGHT     (13 * SCALE + 4)                                            // (Sans-Serif10 is 13 high)
#define ROWS            (LIST_ROWS + 6)
#define BOX_WIDTH       (720)
#define BOX_HEIGHT      (ROWS * LINE_HEIGHT + 24)
#define BOX_X           ((DSP_WIDTH - BOX_WIDTH) / 2)
#define BOX_Y           ((DSP_HEIGHT - BOX_HEIGHT) / 2)
#define MARGIN          (16)

#define COLOUR_BORDER   (0x000000)                                                  // Black on white, as Smalltalk
#define COLOUR_PAPER    (0xFFFFFF)
#define COLOUR_INK      (0x000000)

#define FONT_XTABLE     (0)                                                         // StrikeFont fields
#define FONT_GLYPHS     (1)
#define FONT_ASCENT     (9)
#define FONT_DESCENT    (10)
#define FONT_RASTER     (12)

static bool open = false;
static bool releasing = false;                                                      // Closed : waiting for keys to go up
static char images[MAX_IMAGES][FS_MAXFILENAMESIZE + 1];
static int imageCount,selected,top;
static char current[FS_MAXFILENAMESIZE + 1];                                        // The running image
static char message[80];                                                            // The last thing done
static char chosen[FS_MAXFILENAMESIZE + 1];
static int result = MENU_CLOSED;
static bool wasDown[256];
static OOP font = 0;

// *******************************************************************************************
//
//                                          Images
//
// *******************************************************************************************

static bool _IsImage(const char *name) {
    int n = strlen(name);
    return strcmp(name,"VirtualImage") == 0 || (n > 3 && strcasecmp(name + n - 3,".im") == 0);
}

static int _Compare(const void *a,const void *b) {
    return strcasecmp((const char *)a,(const char *)b);
}

static void _ReadImages(void) {
    imageCount = 0;
    int32_t h = FSOpenDirectory("/");
    if (h >= 0) {
        FSOBJECTINFO info;
        int32_t e;
        while (imageCount < MAX_IMAGES && ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME)) {
            if (e != 0 || info.isDirectory || !_IsImage(info.name)) continue;
            strcpy(images[imageCount++],info.name);
        }
        FSCloseDirectory(h);
    }
    qsort(images,imageCount,sizeof(images[0]),_Compare);
    selected = top = 0;
    for (int i = 0;i < imageCount;i++) if (strcmp(images[i],current) == 0) selected = i;
}

// *******************************************************************************************
//
//                                          Drawing
//
// *******************************************************************************************

static void _Pixel(uint8_t *fb,int x,int y,uint32_t rgb) {
    if (x < 0 || y < 0 || x + SCALE > DSP_WIDTH || y + SCALE > DSP_HEIGHT) return;
    for (int dy = 0;dy < SCALE;dy++) {
        uint8_t *p = fb + (y + dy) * DSP_STRIDE + x * DSP_BYTES_PER_PIXEL;
        for (int dx = 0;dx < SCALE;dx++) { *p++ = rgb & 0xFF;*p++ = (rgb >> 8) & 0xFF;*p++ = rgb >> 16; }
    }
}

//
//      Draw text in the image's font, from (x,y), up to a right edge. Answers the end.
//
static int _Text(uint8_t *fb,int x,int y,int right,const char *s,uint32_t ink) {
    if (font == 0) return x;
    OOP xTable = OMFetchPointer(font,FONT_XTABLE);
    OOP bits = OMFetchPointer(OMFetchPointer(font,FONT_GLYPHS),0);
    int raster = OMIntegerValue(OMFetchPointer(font,FONT_RASTER));
    int height = OMIntegerValue(OMFetchPointer(font,FONT_ASCENT)) + OMIntegerValue(OMFetchPointer(font,FONT_DESCENT));
    int entries = OMWordLength(xTable);
    for (;*s != '\0';s++) {
        int c = (uint8_t)*s;
        if (c + 1 >= entries) c = '?';
        int left = OMIntegerValue(OMFetchPointer(xTable,c)),width = OMIntegerValue(OMFetchPointer(xTable,c + 1)) - left;
        if (width <= 0) continue;
        if (x + width * SCALE > right) break;
        for (int row = 0;row < height;row++) {
            for (int i = 0;i < width;i++) {
                int sx = left + i;
                uint16_t word = OMFetchWord(bits,row * raster + sx / 16);
                if (word & (0x8000 >> (sx & 15))) _Pixel(fb,x + i * SCALE,y + row * SCALE,ink);
            }
        }
        x += width * SCALE;
    }
    return x;
}

static void _Line(uint8_t *fb,int row,const char *s,bool inverse) {
    int y = BOX_Y + 12 + row * LINE_HEIGHT;
    if (inverse) DSPFillRect(BOX_X + MARGIN - 4,y - 2,BOX_WIDTH - 2 * MARGIN + 8,LINE_HEIGHT,COLOUR_INK);
    _Text(fb,BOX_X + MARGIN,y,BOX_X + BOX_WIDTH - MARGIN,s,inverse ? COLOUR_PAPER : COLOUR_INK);
}

static void _Draw(void) {
    SCRWaitIdle();                                                                  // (The screen task may be drawing)
    uint8_t *fb = DSPGetFrameBuffer();
    if (fb == NULL) return;
    char line[FS_MAXFILENAMESIZE + 32];
    DSPFillRect(BOX_X,BOX_Y,BOX_WIDTH,BOX_HEIGHT,COLOUR_BORDER);
    DSPFillRect(BOX_X + 3,BOX_Y + 3,BOX_WIDTH - 6,BOX_HEIGHT - 6,COLOUR_PAPER);
    snprintf(line,sizeof(line),"Smalltalk-80 : running %s",current);
    _Line(fb,0,line,false);
    if (selected < top) top = selected;
    if (selected >= top + LIST_ROWS) top = selected - LIST_ROWS + 1;
    for (int i = 0;i < LIST_ROWS;i++) {
        int n = top + i;
        if (n < imageCount) _Line(fb,2 + i,images[n],n == selected);
    }
    if (imageCount == 0) _Line(fb,2,"(no images on the storage)",false);
    _Line(fb,ROWS - 3,message,false);
    _Line(fb,ROWS - 2,"Return : start it   S : save   R : reset",false);
    _Line(fb,ROWS - 1,"Print Screen / Escape : close",false);
    DSPFlush(BOX_Y,BOX_HEIGHT);
}

// *******************************************************************************************
//
//                                      Keys and choosing
//
// *******************************************************************************************

static void _Close(void) {
    open = false;releasing = true;
    SCRRedrawAll();                                                                 // Smalltalk's screen again
}

//
//      Save : the image saves itself (HostFiles.st's process), as its .im file, or as
//      snapshot.im. The menu closes so it can run.
//
static bool _Save(void) {
    char prefix[FS_MAXFILENAMESIZE + 1];
    strcpy(prefix,current);
    int n = strlen(prefix);
    if (n > 3 && strcasecmp(prefix + n - 3,".im") == 0) prefix[n - 3] = '\0';
    else strcpy(prefix,"snapshot");
    if (!INTRequestSave(prefix)) {
        snprintf(message,sizeof(message),"Save : file in HostFiles.st first");
        return false;
    }
    return true;
}

/**
 * @brief      A key for the menu (from the keyboard, or a test script).
 *
 * @param[in]  key   The USB key code.
 */
void MENUKey(uint8_t key) {
    if (!open) {
        if (key != KEY_SYSRQ) return;
        open = true;
        result = MENU_OPEN;
        message[0] = '\0';
        OOP style = OMDictionaryAt(OMGlobalValue("TextConstants"),"DefaultTextStyle");
        font = 0;
        if (style != 0 && !OMIsInteger(style) && OMHasPointers(style)) {
            OOP fonts = OMFetchPointer(style,0);
            if (!OMIsInteger(fonts) && OMHasPointers(fonts) && OMWordLength(fonts) > 0) font = OMFetchPointer(fonts,0);
        }
        if (font == 0) LOG("Menu : no font in the image");
        _ReadImages();
        _Draw();
        return;
    }
    switch (key) {
        case KEY_UP:   if (selected > 0) selected--;break;
        case KEY_DOWN: if (selected < imageCount - 1) selected++;break;
        case KEY_S:    if (_Save()) { result = MENU_CLOSED;_Close();return; }
                       break;
        case KEY_R:    result = MENU_RESET;_Close();return;
        case KEY_ENTER:
        case KEY_KPENTER:
            if (imageCount == 0) break;
            strcpy(chosen,images[selected]);
            INTSetStartImage(chosen);
            result = MENU_CHOOSE;_Close();return;
        case KEY_SYSRQ:
        case KEY_ESC:
        case KEY_BACKSPACE:
            result = MENU_CLOSED;_Close();return;
    }
    _Draw();
}

static bool _Pressed(uint8_t key) {                                                 // Newly down
    bool down = KBDIsUSBKeyDown(key);
    bool pressed = down && !wasDown[key];
    wasDown[key] = down;
    return pressed;
}

/**
 * @brief      The running image's name, shown in the menu (and saved to, if it is a .im).
 */
void MENUSetImage(const char *name) {
    strncpy(current,name,FS_MAXFILENAMESIZE);current[FS_MAXFILENAMESIZE] = '\0';
}

/**
 * @brief      The image chosen (after MENU_CHOOSE).
 */
const char *MENUChosen(void) {
    return chosen;
}

/**
 * @brief      The system menu : call it each frame.
 *
 * @return     MENU_CLOSED (run Smalltalk), MENU_OPEN (don't), MENU_RESET (load the running
 *             image again) or MENU_CHOOSE (load MENUChosen()) : each of the last two once.
 */
int MENUUpdate(void) {
    static const uint8_t keys[] = { KEY_SYSRQ,KEY_UP,KEY_DOWN,KEY_S,KEY_R,KEY_ENTER,KEY_KPENTER,KEY_ESC,KEY_BACKSPACE };
    for (unsigned i = 0;i < sizeof(keys);i++) {
        if (_Pressed(keys[i])) MENUKey(keys[i]);
    }
    if (open) return MENU_OPEN;
    if (releasing) {                                                                // So Smalltalk doesn't get them
        releasing = false;
        for (unsigned i = 0;i < sizeof(keys);i++) if (KBDIsUSBKeyDown(keys[i])) releasing = true;
        while (KBDGetKey() != 0) {}                                                 // (Nor the characters typed)
    }
    int r = result;
    if (r == MENU_RESET || r == MENU_CHOOSE) { result = MENU_CLOSED;return r; }
    return releasing ? MENU_OPEN : MENU_CLOSED;
}
