// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Smalltalk-80 application. Stage 2 : the framework check : the screen
//                  area, the keyboard, the mouse and the storage, on the board and the PC.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "stpc.h"

#define ST_WIDTH    (640)                                                           // The Smalltalk screen (hardware.md)
#define ST_HEIGHT   (480)
#define ST_X        ((DSP_WIDTH - ST_WIDTH) / 2)                                    // Placed 1:1, centred.
#define ST_Y        ((DSP_HEIGHT - ST_HEIGHT) / 2)

static char *imageName = "VirtualImage";                                            // -image <file>
static int traceCount = 0;                                                          // -trace <n> or -trace2 <n>
static bool traceBytecodes = false;

/**
 * @brief      Read the application's options (help.txt). None on the board.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *a = COMArgument(i),*next = (i + 1 < COMArgumentCount()) ? COMArgument(i + 1) : NULL;
        if (strcmp(a,"-image") == 0 && next != NULL) { imageName = next;i++; }
        if (strcmp(a,"-trace") == 0 && next != NULL) { traceCount = atoi(next);i++; }
        if (strcmp(a,"-gccheck") == 0) intCheckAfterCollect = true;
        if (strcmp(a,"-trace2") == 0 && next != NULL) { traceCount = atoi(next);traceBytecodes = true;i++; }
    }
}

/**
 * @brief      Log the files in the storage's top directory.
 */
static void _ListStorage(void) {
    if (!STGIsAvailable()) { LOG("No storage");return; }
    int32_t h = FSOpenDirectory("");
    if (h < 0) { LOG("Can't open the storage (%d)",(int)h);return; }
    FSOBJECTINFO info;
    while (FSReadDirectory(h,&info) == 0) LOG("  %s%s",info.name,info.isDirectory ? "/" : "");
    FSCloseDirectory(h);
}

/**
 * @brief      Draw the test picture : the Smalltalk screen area, white, with a border and
 *             a checkerboard in one corner, on a grey background.
 */
static void _DrawTestPicture(void) {
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x404040);
    DSPFillRect(ST_X - 2,ST_Y - 2,ST_WIDTH + 4,ST_HEIGHT + 4,0x000000);
    DSPFillRect(ST_X,ST_Y,ST_WIDTH,ST_HEIGHT,0xFFFFFF);
    for (int y = 0;y < 64;y++)
        for (int x = 0;x < 64;x++)
            if (((x ^ y) & 1) != 0) DSPSetPixel(ST_X + x,ST_Y + y,0x000000);
    DSPFlush(0,DSP_HEIGHT);
}

/**
 * @brief      Stage 2 : the test picture, then log the keys and mouse, and move a box with
 *             the mouse inside the Smalltalk screen, until the application ends.
 *
 * @return     0 (never returns on the board).
 */
int MAINPROGRAM(void) {
    _Options();
    DSPInitialise();
    STGInitialise();
    HIDInitialise();
    LOG("Smalltalk-80 : %s, free %u bytes",COMPlatformName(),(unsigned)COMGetFreeSystemMemory());
    LOG("Image %s, trace %d",imageName,traceCount);
    _ListStorage();
    _DrawTestPicture();
    uint32_t start = COMClock();                                                    // Stage 3 : load and check the image
    if (OMLoadImage(imageName)) {
        uint32_t loaded = COMClock();
        int errors = OMCheck(true);
        uint32_t checked = COMClock();
        LOG("Image %s : %u objects, %u words, %d errors, checksum %08X",imageName,(unsigned)OMCountObjects(),
            (unsigned)omMemoryUsed,errors,(unsigned)OMChecksum());
        LOG("Load %u ms, check %u ms, checksum %u ms",(unsigned)(loaded - start),(unsigned)(checked - loaded),
            (unsigned)(COMClock() - checked));
        INTInitialise();                                                            // Stage 4 : run it
        if (traceCount > 0) {                                                       // -trace n : n bytecodes, traced, then stop
            INTSetTrace(traceCount,traceBytecodes);
            int r = INTRun(traceCount);
            LOG("Stopped after %u bytecodes (%d)",(unsigned)INTCycles(),r);
            #ifdef RUNTIME
            SYSExit(r);
            #endif
        }
        uint32_t started = COMClock();                                              // Run, in slices, until it stops
        int r = INT_STOP_NONE;
        while (r == INT_STOP_NONE && COMAppRunning()) {
            INTCheckTimer();
            r = INTRun(20000);
            COMUpdate();
            static uint32_t nextReport = 0;
            if (COMClock() >= nextReport) {                                         // Progress, every 5 seconds
                nextReport = COMClock() + 5000;
                LOG("%u bytecodes, %u words used, %u objects, %u collections",(unsigned)INTCycles(),(unsigned)omMemoryUsed,
                    (unsigned)omObjectCount,(unsigned)INTCollections());
            }
        }
        uint32_t ms = COMClock() - started;
        LOG("Stopped (%d) after %u bytecodes, %u ms : %u words used, %u objects",r,(unsigned)INTCycles(),(unsigned)ms,
            (unsigned)omMemoryUsed,(unsigned)OMCountObjects());
    }

    int32_t lastX = -1,lastY = -1,lastButtons = -1;
    int boxX = -1,boxY = -1;
    while (COMAppRunning()) {
        COMUpdate();
        int key = KBDGetKey();
        if (key != 0) LOG("Key %d '%c'",key,(key >= ' ' && key < 127) ? key : '.');
        int32_t x,y,buttons;
        HIDGetMouseStatus(&x,&y,&buttons);
        if (x != lastX || y != lastY || buttons != lastButtons) {
            LOG("Mouse %d,%d buttons %d",(int)x,(int)y,(int)buttons);
            lastX = x;lastY = y;lastButtons = buttons;
            int nx = x - ST_X,ny = y - ST_Y;                                        // Mouse in Smalltalk screen coordinates
            if (nx < 0) nx = 0;
            if (ny < 0) ny = 0;
            if (nx > ST_WIDTH - 16) nx = ST_WIDTH - 16;
            if (ny > ST_HEIGHT - 16) ny = ST_HEIGHT - 16;
            if (boxX >= 0) { DSPFillRect(ST_X + boxX,ST_Y + boxY,16,16,0xFFFFFF);DSPFlush(ST_Y + boxY,16); }
            boxX = nx;boxY = ny;
            DSPFillRect(ST_X + boxX,ST_Y + boxY,16,16,buttons ? 0xC00000 : 0x000000);
            DSPFlush(ST_Y + boxY,16);
        }
        COMWait(10);
    }
    return 0;
}
