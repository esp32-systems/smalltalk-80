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
#include "app.h"

static char *imageName = NULL;                                                      // -image <file>, or the last snapshot
static bool imageGiven = false;
static int traceCount = 0;                                                          // -trace <n> or -trace2 <n>
static bool traceBytecodes = false;
static const char *scriptName = NULL;                                               // -script <file>
static int bbTests = 0;                                                             // -bbtest <n>
static char chosenImage[FS_MAXFILENAMESIZE + 1];                                    // From the menu
static bool reloadSame = false;                                                     // The menu's reset

/**
 * @brief      Read the application's options (help.txt). None on the board.
 */
static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        char *a = COMArgument(i),*next = (i + 1 < COMArgumentCount()) ? COMArgument(i + 1) : NULL;
        if (strcmp(a,"-image") == 0 && next != NULL) { imageName = next;imageGiven = true;i++; }
        if (strcmp(a,"-trace") == 0 && next != NULL) { traceCount = atoi(next);i++; }
        if (strcmp(a,"-script") == 0 && next != NULL) { scriptName = next;i++; }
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
    int r = INT_STOP_NONE,idleSlices = 0;
    uint32_t idleTime = 0;
    uint64_t runMicros = 0,screenMicros = 0,ioMicros = 0;                           // Where the time goes (the 5 s log)
    while (r == INT_STOP_NONE && COMAppRunning()) {
        CTLUpdate();
        if (CTLResetWanted()) { LOG("Reset");return INT_STOP_NONE; }
        if (CTLIsPaused()) { COMUpdate();COMWait(10);continue; }
        uint8_t key = CTLMenuKey();
        if (key != 0) MENUKey(key);
        int menu = MENUUpdate();                                                    // The system menu (Print Screen)
        if (menu == MENU_RESET) { LOG("Reset (menu)");reloadSame = true;return INT_STOP_NONE; }
        if (menu == MENU_CHOOSE) {
            LOG("Image %s chosen (menu)",MENUChosen());
            strcpy(chosenImage,MENUChosen());imageName = chosenImage;
            reloadSame = true;imageGiven = false;                                   // (Later resets : lastimage)
            return INT_STOP_NONE;
        }
        if (menu == MENU_OPEN) {
            COMUpdate();SCRIPTUpdate();COMWait(10);
            continue;
        }
        INTCheckTimer();
        uint32_t polls = intMousePolls,writes = bbScreenWrites;
        uint64_t t0 = COMClockMicroseconds();
        r = INTRun(5000);
        runMicros += COMClockMicroseconds() - t0;
        //
        //      Idle : the image polls the mouse in its controllers' loops. A slice that
        //      polled it, drew nothing on the screen and left no input unread is idle ;
        //      after a few, sleep until the next frame or the timer.
        //
        bool idle = (intMousePolls - polls >= 10) && bbScreenWrites == writes && INTInputWordsWaiting() == 0;
        idleSlices = idle ? idleSlices + 1 : 0;
        if (idleSlices >= 3) {
            int32_t wait = (int32_t)(nextFrame - COMClock());
            uint32_t timer = INTTimerDue();
            if (wait > (int32_t)timer) wait = (int32_t)timer;
            if (wait > 0) { COMWait(wait);idleTime += wait; }
        }
        uint32_t now = COMClock();
        if (now >= nextFrame) {
            nextFrame = now + 16;
            uint64_t t1 = COMClockMicroseconds();
            COMUpdate();
            INPUpdate();
            uint64_t t2 = COMClockMicroseconds();
            SCRUpdate();
            screenMicros += COMClockMicroseconds() - t2;ioMicros += t2 - t1;
            if (!SCRIPTUpdate()) {
                #ifdef RUNTIME
                SYSExit(0);
                #endif
            }
        }
        if (now >= nextReport) {                                                    // Progress, every 5 seconds
            nextReport = now + 5000;
            LOG("%u bytecodes, %u words used, %u objects, %u collections, idle %u%%",(unsigned)INTCycles(),
                (unsigned)omMemoryUsed,(unsigned)omObjectCount,(unsigned)INTCollections(),(unsigned)(idleTime / 50));
            LOG("  ms : run %u (collect %u), screen %u, io %u, idle %u ; %u contexts reused",(unsigned)((runMicros - intCollectMicros) / 1000),
                (unsigned)(intCollectMicros / 1000),(unsigned)(screenMicros / 1000),(unsigned)(ioMicros / 1000),(unsigned)idleTime,
                (unsigned)intContextsReused);
            LOG("  screen jobs %u posted, %u done",(unsigned)scrJobsPosted,(unsigned)scrJobsDone);
            intContextsReused = 0;
            idleTime = 0;runMicros = screenMicros = ioMicros = 0;intCollectMicros = 0;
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
    while (COMAppRunning()) {
        if (!imageGiven && !reloadSame) imageName = (char *)INTStartImage("VirtualImage");  // Each time : RESET may follow install
        reloadSame = false;
        SCRWaitIdle();
        DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0x404040);                            // Grey : loading
        DSPFlush(0,DSP_HEIGHT);
        SCRRedrawAll();
        CTLSetImageRunning(false);
        if (!_LoadImage()) {
            LOG("Can't run %s",imageName);
            DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0xA00000);                        // Red : no image (the log says why)
            DSPFlush(0,DSP_HEIGHT);
            _ListStorage();
        } else {
            INTInitialise();
            INTSetImageName(imageName);
            MENUSetImage(imageName);
            if (bbTests > 0) {                                                      // -bbtest n : BitBlt cases, then stop
                BBTest(bbTests);
                #ifdef RUNTIME
                SYSExit(0);
                #endif
            } else if (traceCount > 0) {                                            // -trace n : n bytecodes, traced, then stop
                INTSetTrace(traceCount,traceBytecodes);
                int r = INTRun(traceCount);
                LOG("Stopped after %u bytecodes (%d)",(unsigned)INTCycles(),r);
                #ifdef RUNTIME
                SYSExit(r);
                #endif
            } else {
                INTSetLocalTimeZone();
                if (scriptName != NULL) { SCRIPTOpen(scriptName);scriptName = NULL; }
                CTLSetImageRunning(true);
                if (_Run() == INT_STOP_NONE) continue;                              // RESET : load it again
                CTLSetImageRunning(false);
            }
        }
        while (COMAppRunning() && !CTLResetWanted()) {                              // No image, or it stopped :
            CTLUpdate();                                                            // files can still be sent,
            COMUpdate();                                                            // then RESET tries again.
            COMWait(10);
        }
    }
    return 0;
}
