// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Smalltalk-80 application : load the image, run it, show its screen.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "stpc.h"

static char *imageName = "VirtualImage";                                            // -image <file>
static int traceCount = 0;                                                          // -trace <n> or -trace2 <n>
static bool traceBytecodes = false;
static int bbTests = 0;                                                             // -bbtest <n>
void BBTest(int n);

/**
 * @brief      Read the application's options (help.txt). None on the board.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *a = COMArgument(i),*next = (i + 1 < COMArgumentCount()) ? COMArgument(i + 1) : NULL;
        if (strcmp(a,"-image") == 0 && next != NULL) { imageName = next;i++; }
        if (strcmp(a,"-trace") == 0 && next != NULL) { traceCount = atoi(next);i++; }
        if (strcmp(a,"-bbtest") == 0 && next != NULL) { bbTests = atoi(next);i++; }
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
 * @brief      Load the image and check it.
 *
 * @return     true if it can be run.
 */
static bool _LoadImage(void) {
    uint32_t start = COMClock();
    if (!OMLoadImage(imageName)) return false;
    int errors = OMCheck(true);
    LOG("Image %s : %u objects, %u words, %d errors, checksum %08X, %u ms",imageName,(unsigned)omObjectCount,
        (unsigned)omMemoryUsed,errors,(unsigned)OMChecksum(),(unsigned)(COMClock() - start));
    return errors == 0;
}

/**
 * @brief      Run the image : bytecodes in slices, the screen about 60 times a second,
 *             until it stops (or the application is closed).
 *
 * @return     Why it stopped (INT_STOP_...).
 */
static int _Run(void) {
    uint32_t nextFrame = 0,nextReport = COMClock() + 5000;
    int r = INT_STOP_NONE;
    while (r == INT_STOP_NONE && COMAppRunning()) {
        INTCheckTimer();
        r = INTRun(5000);
        uint32_t now = COMClock();
        if (now >= nextFrame) {
            nextFrame = now + 16;
            COMUpdate();
            SCRUpdate();
        }
        if (now >= nextReport) {                                                    // Progress, every 5 seconds
            nextReport = now + 5000;
            LOG("%u bytecodes, %u words used, %u objects, %u collections",(unsigned)INTCycles(),
                (unsigned)omMemoryUsed,(unsigned)omObjectCount,(unsigned)INTCollections());
        }
    }
    LOG("Stopped (%d) after %u bytecodes",r,(unsigned)INTCycles());
    return r;
}

/**
 * @brief      The application.
 *
 * @return     0 (never returns on the board).
 */
int MAINPROGRAM(void) {
    _Options();
    DSPInitialise();
    STGInitialise();
    HIDInitialise();
    LOG("Smalltalk-80 : %s, free %u bytes",COMPlatformName(),(unsigned)COMGetFreeSystemMemory());
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x404040);
    DSPFlush(0,DSP_HEIGHT);
    if (!_LoadImage()) {
        LOG("Can't run %s",imageName);
        _ListStorage();
    } else {
        INTInitialise();
        if (bbTests > 0) {                                                          // -bbtest n : BitBlt cases, then stop
            BBTest(bbTests);
            #ifdef RUNTIME
            SYSExit(0);
            #endif
        } else if (traceCount > 0) {                                                       // -trace n : n bytecodes, traced, then stop
            INTSetTrace(traceCount,traceBytecodes);
            int r = INTRun(traceCount);
            LOG("Stopped after %u bytecodes (%d)",(unsigned)INTCycles(),r);
            #ifdef RUNTIME
            SYSExit(r);
            #endif
        } else {
            _Run();
        }
    }
    while (COMAppRunning()) {                                                       // Stopped : wait (the board), or end
        COMUpdate();
        COMWait(10);
    }
    return 0;
}
