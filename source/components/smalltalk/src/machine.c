// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      machine.c
//      Purpose :   The machine : loading an image, running it a frame at a time, and stopping it.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      STUpdate() is called all the time. It runs some bytecodes, and 60 times a second it reads the
//      keyboard and mouse, and has what changed drawn. Nothing in it waits for longer than the next frame.
//
//      The image is idle when it only polls the mouse, in its controllers' loops : a turn that polled it,
//      drew nothing, and left no input unread. After a few of those it sleeps until the next frame, or the
//      image's timer.
//
//      At speed 0 there is no real time : each turn is TURN_US of a clock of its own, and when the image
//      is idle that clock goes straight to the next frame. So a test gives the same picture every time, as
//      quickly as the PC can.
//

#include <string.h>
#include <strings.h>
#include "stpc.h"
#include "smalltalk_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define FRAME_US        (16667)
#define TURN            (5000)                                                      // Bytecodes at a time
#define TURN_US         (1000)                                                      // and how long that is, at speed 0 : 5 million a second
#define IDLE_POLLS      (10)                                                        // A turn polls the mouse this often, if it is idle
#define IDLE_TURNS      (3)
#define BREAKS          (16)

static bool isLoaded = false,hasQuit = false,paused = false;
static uint32_t framesLeft = 0;
static int speed = 1;
static char imageName[FS_MAXFILENAMESIZE+1] = "";
static char error[160] = "";
static STSTATISTICS statistics;
static uint64_t frameDue = 0;
static uint32_t lastCycles = 0;
static int idleTurns = 0;

static struct { uint16_t method;int offset; } breaks[BREAKS];
static int breakCount = 0;
static bool stepping = false,passBreak = false;                                     // passBreak : it is at the one it stopped at
static uint16_t over[2] = { 0,0 };                                                  // Step over : stop in either of these contexts

static void _Error(const char *text) { snprintf(error,sizeof(error),"%s",text); }

// *******************************************************************************************
//
//                                    Loading, and stopping
//
// *******************************************************************************************

void STStop(void) {
    SCRWaitIdle();
    isLoaded = false;hasQuit = false;framesLeft = 0;
    imageName[0] = '\0';
    SCRForget();
}

/**
 * @brief      Load an image, and start it.
 *
 * @param[in]  name  Its name on the storage
 *
 * @return     false if it can't be : STError() says why, and nothing is running.
 */
bool STLoad(const char *name) {
    char copy[FS_MAXFILENAMESIZE+1];
    snprintf(copy,sizeof(copy),"%s",name);                                          // (It may be STImageName()'s)
    STStop();
    error[0] = '\0';
    uint32_t start = COMClock();
    if (!OMLoadImage(copy)) { _Error(OMError());return false; }
    const int errors = OMCheck(true);
    if (errors != 0 || !INTIsStartable()) {
        _Error("It isn't a Smalltalk-80 image, or it is damaged");
        LOG("%s : %d errors",copy,errors);
        return false;
    }
    LOG("Image %s : %u objects, %u words, checksum %08X, %u ms",copy,(unsigned)omObjectCount,(unsigned)omMemoryUsed,
        (unsigned)OMChecksum(),(unsigned)(COMClock() - start));
    strcpy(imageName,copy);
    INTInitialise();
    INTSetImageName(imageName);
    INTSetLocalTimeZone();
    INPReset();
    STClearBreaks();
    memset(&statistics,0,sizeof(statistics));
    lastCycles = 0;idleTurns = 0;frameDue = INTMicroseconds() + FRAME_US;
    over[0] = over[1] = 0;passBreak = false;
    isLoaded = true;
    return true;
}

bool STIsLoaded(void) { return isLoaded; }
const char *STImageName(void) { return imageName; }
const char *STError(void) { return error; }
bool STHasQuit(void) { return hasQuit; }
void STSetSpeed(int n) { speed = (n != 0);INTSetOwnClock(speed == 0);frameDue = INTMicroseconds() + FRAME_US; }
int STGetSpeed(void) { return speed; }
bool STIsPaused(void) { return paused; }
uint32_t STFramesLeft(void) { return framesLeft; }
void STRunFrames(uint32_t frames) { framesLeft = frames;paused = (frames != 0) || paused; }
STSTATISTICS *STGetStatistics(void) { return &statistics; }

void STPause(bool on) {
    if (paused && !on) { INPFlush();frameDue = INTMicroseconds() + FRAME_US; }      // Keys pressed while it was stopped weren't for it
    paused = on;framesLeft = 0;
    if (!on) passBreak = true;
}

void STDrawAll(void) {
    if (!isLoaded) return;
    SCRWaitIdle();SCRRedrawAll();SCRUpdate();SCRWaitIdle();
}

bool STCanSave(void) { return isLoaded && INTCanSave(); }

/**
 * @brief      Have the image save itself : over its own file if that is a .im, or else as snapshot.im.
 *
 * @return     false if it can't, as HostFiles.st isn't in it.
 */
bool STSave(void) {
    if (!STCanSave()) return false;
    const char *slash = strrchr(imageName,'/');
    char prefix[FS_MAXFILENAMESIZE+1];
    snprintf(prefix,sizeof(prefix),"%s",(slash == NULL) ? imageName : slash + 1);
    const int n = strlen(prefix);
    if (n > 3 && strcasecmp(prefix + n - 3,".im") == 0) prefix[n - 3] = '\0'; else strcpy(prefix,"snapshot");
    return INTRequestSave(prefix);
}

void STGetMemory(STMEMORY *m) {
    m->used = isLoaded ? omMemoryUsed : 0;m->room = omMemorySize;
    m->objects = isLoaded ? omObjectCount : 0;m->mostObjects = OM_MAX_OBJECTS;
    m->collections = INTCollections();m->collectTime = intCollectMicros;
}

// *******************************************************************************************
//
//                                         Running
//
// *******************************************************************************************

/**
 * @brief      Is it to stop here ? (Between bytecodes, only while there are breaks, or it is stepping over)
 */
static bool _IsStop(uint16_t context,uint16_t method,int offset) {
    if (passBreak) { passBreak = false;return false; }
    if (over[0] != 0 && (context == over[0] || context == over[1])) return true;
    for (int i = 0;i < breakCount;i++) if (breaks[i].method == method && breaks[i].offset == offset) return true;
    return false;
}

static void _Stopped(int why) {                                                     // The interpreter won't go on
    if (why == INT_STOP_QUIT) hasQuit = true;
    else if (why == INT_STOP_DEBUGGER) _Error("Smalltalk had an error that it couldn't show");
    else _Error(INTError());
    LOG("Stopped after %u bytecodes : %s",(unsigned)INTCycles(),hasQuit ? "quit" : error);
}

static void _Count(void) { statistics.bytecodes += (uint32_t)(INTCycles() - lastCycles);lastCycles = INTCycles(); }

static bool _Run(uint32_t bytecodes) {                                              // true if a break was reached
    bool hit = false;
    const int why = (breakCount == 0 && over[0] == 0) ? INTRun(bytecodes) : INTRunUntil(bytecodes,_IsStop,&hit);
    _Count();
    if (why != INT_STOP_NONE) _Stopped(why);
    return hit;
}

static void _Frame(void) {
    INPUpdate();
    #ifdef CPU_DEBUGGER
    if (!DBGIsShowing())                                                            // (Don't draw over its screen)
    #endif
    if (SCRUpdate()) statistics.drawn++;
    statistics.frames++;
    if (framesLeft != 0) framesLeft--;
}

/**
 * @brief      Run it for a while. Call it all the time.
 *
 * @return     true if a frame was finished
 */
bool STUpdate(void) {
    if (!isLoaded || hasQuit || error[0] != '\0' || (paused && framesLeft == 0)) { COMWait(2);return false; }
    INTCheckTimer();
    const uint32_t polls = intMousePolls,writes = bbScreenWrites;
    const uint64_t before = COMClockMicroseconds();
    if (_Run(TURN)) {                                                               // A break
        over[0] = over[1] = 0;paused = true;framesLeft = 0;
        #ifdef CPU_DEBUGGER
        DBGStop();
        #endif
        return false;
    }
    statistics.busy += COMClockMicroseconds() - before;
    if (speed == 0) INTAdvanceClock(TURN_US);
    const bool isIdle = intMousePolls - polls >= IDLE_POLLS && bbScreenWrites == writes && INTInputWordsWaiting() == 0;
    idleTurns = isIdle ? idleTurns + 1 : 0;
    uint64_t now = INTMicroseconds();
    if (idleTurns >= IDLE_TURNS && now < frameDue) {
        uint64_t wait = frameDue - now;
        const uint64_t timer = (uint64_t)INTTimerDue() * 1000;
        if (wait > timer) wait = timer;
        if (speed == 0) INTAdvanceClock(wait); else if (wait > 0) COMWait((wait + 999) / 1000);  // (Up, or it would run until then)
        now = INTMicroseconds();
    }
    if (now < frameDue) return false;
    frameDue += FRAME_US;
    if (now > frameDue) frameDue = now + FRAME_US;                                  // Too late : start again from here
    _Frame();
    return true;
}

// *******************************************************************************************
//
//                                 For the debugger, and control
//
// *******************************************************************************************

void STStep(int count) {
    if (!isLoaded || hasQuit || error[0] != '\0') return;
    const int why = INTRun(count);
    _Count();
    if (why != INT_STOP_NONE) _Stopped(why);
}

void STStepOver(void) {
    uint32_t c[2] = { 0,0 };
    if (!isLoaded || STGetFrames(c,2) == 0) return;
    STPause(false);
    over[0] = c[0];over[1] = (c[1] != 0) ? c[1] : c[0];
}

void STSetBreak(uint32_t method,int offset,bool on) {
    for (int i = 0;i < breakCount;i++) if (breaks[i].method == method && breaks[i].offset == offset) breaks[i--] = breaks[--breakCount];
    if (on && breakCount < BREAKS) { breaks[breakCount].method = method;breaks[breakCount++].offset = offset; }
}
bool STIsBreak(uint32_t method,int offset) {
    for (int i = 0;i < breakCount;i++) if (breaks[i].method == method && breaks[i].offset == offset) return true;
    return false;
}
void STClearBreaks(void) { breakCount = 0; }

bool STCheck(char *text,int size) {
    const int errors = isLoaded ? OMCheck(true) : 0;
    if (errors == 0) snprintf(text,size,"%s",isLoaded ? "" : "There is no image"); else snprintf(text,size,"%d objects are wrong",errors);
    return errors == 0;
}
void STCollect(void) { if (isLoaded) { SCRWaitIdle();INTCollectGarbage(); } }
