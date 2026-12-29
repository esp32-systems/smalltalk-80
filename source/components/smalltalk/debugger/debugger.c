// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger.c
//      Purpose :   The debugger under Smalltalk's own : stopping, stepping and its keys.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Smalltalk has its own debugger. This one is for when that doesn't work, or to see what the virtual machine is doing.
//
//          Scroll Lock Stop (running), and show the debugger ; stopped, run
//          F5, Escape  Run
//          F7          One bytecode
//          F8          Step over a send : until this method goes on, or returns
//          F9          A break at the bytecode chosen, or take it away
//          Up, down    Choose a context
//          Page up, page down          Choose a bytecode, for F9
//          Left, right Choose one of the object's fields
//          Return      Look at that
//          R           The receiver again ; T the next thing on the stack
//          0-9 A-F     An address, of memory. M the memory, or the object again
//          TAB         Held, shows Smalltalk's display
//

#include <string.h>
#include "common_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "smalltalk_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

DEBUGGERSTATE dbg;

static bool startStopped = false,started = false,runOnRelease = false;
static uint32_t lastKeyCheck = 0;
static volatile bool pressed[256];                                                  // Since they were last looked at : DBGKeyPressed()
static bool hit[256];                                                               // Those that were, at this look

void DBGStartStopped(void) { startStopped = true; }
bool DBGIsShowing(void) { return dbg.showing; }
bool DBGIsStopped(void) { return dbg.stopped; }

static void _Redraw(void) { DBGDrawScreen();DBGPlatformShow(); }

static void _ChooseFrame(int n) {
    if (n < 0 || n >= dbg.frameCount) return;
    dbg.frame = n;
    dbg.code = STContextPC(dbg.frames[n]);
    dbg.object = STContextReceiver(dbg.frames[n]);dbg.field = 0;dbg.stackAt = -1;
}

static void _Look(void) {                                                           // It has run : everything may have moved
    dbg.frameCount = STGetFrames(dbg.frames,MAX_FRAMES);
    dbg.frame = 0;dbg.object = 0;dbg.code = 0;
    _ChooseFrame(0);
}

void DBGStop(void) {
    if (!STIsLoaded()) return;
    STPause(true);
    dbg.stopped = dbg.showing = true;
    for (int i = 0;i < 256;i++) pressed[i] = false;                                 // (Those were for the machine.)
    _Look();_Redraw();
}

static void _Hide(void) {
    dbg.stopped = dbg.showing = false;
    DBGPlatformShow();
}
void DBGRun(void) { if (dbg.stopped) { _Hide();STPause(false); } }

static void _NextOnStack(void) {
    uint32_t values[MAX_STACK];
    const int count = STContextStack(dbg.frames[dbg.frame],values,MAX_STACK);
    dbg.stackAt = (dbg.stackAt + 1 >= count) ? -1 : dbg.stackAt + 1;
    dbg.object = (dbg.stackAt < 0) ? STContextReceiver(dbg.frames[dbg.frame]) : values[dbg.stackAt];
    dbg.field = 0;dbg.isMemory = false;
}

/**
 * @brief      A key has been pressed. (This is in the keyboard's task.) It is kept until the debugger looks, so one that is
 *             let go again before that isn't missed.
 *
 * @param[in]  code  Its USB code
 */
void DBGKeyPressed(uint8_t code) { pressed[code] = true; }

/**
 * @brief      Take the keys pressed since last time, into hit[].
 */
static void _TakeKeys(void) {
    for (int i = 0;i < 256;i++) {
        hit[i] = pressed[i];
        if (hit[i]) pressed[i] = false;
    }
}

/**
 * @brief      The keys (at most once a millisecond) : act on those that have gone down.
 */
void DBGUpdate(void) {
    static const uint8_t hexKeys[16] = { KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7,KEY_8,KEY_9,KEY_A,KEY_B,KEY_C,KEY_D,KEY_E,KEY_F };
    if (!started) { started = true;DBGPlatformStart();}
    if (startStopped && STIsLoaded()) { startStopped = false;DBGStop(); }
    const uint32_t now = COMClock();
    if (now == lastKeyCheck) return;
    lastKeyCheck = now;
    if (!dbg.stopped) {
        if (pressed[KEY_SCROLLLOCK]) DBGStop();
        return;
    }
    if (!STIsLoaded()) { DBGRun();return; }
    if (!STIsPaused()) { _Hide();return; }                                          // (control.py had it go on.)
    bool keys[256],changed = false;
    for (int i = 0;i < 256;i++) keys[i] = KBDIsUSBKeyDown(i);
    _TakeKeys();
    #define PRESSED(k)  (hit[k])
    const uint32_t context = dbg.frameCount ? dbg.frames[dbg.frame] : 0;
    for (int i = 0;i < 16;i++) if (PRESSED(hexKeys[i])) { dbg.address = (dbg.address << 4) | i;dbg.isMemory = changed = true; }
    if (PRESSED(KEY_M)) {
        dbg.isMemory = !dbg.isMemory;changed = true;
        if (dbg.isMemory && STIsObject(dbg.object)) dbg.address = STAddress(dbg.object);  // Where the object is, to start with
    }
    if (PRESSED(KEY_UP)) { _ChooseFrame(dbg.frame - 1);changed = true; }
    if (PRESSED(KEY_DOWN)) { _ChooseFrame(dbg.frame + 1);changed = true; }
    if (context != 0) {
        if (PRESSED(KEY_PAGEUP)) { dbg.code = DBGNextCode(context,dbg.code,-1);changed = true; }
        if (PRESSED(KEY_PAGEDOWN)) { dbg.code = DBGNextCode(context,dbg.code,1);changed = true; }
        if (PRESSED(KEY_R)) { dbg.stackAt = -1;dbg.object = STContextReceiver(context);dbg.field = 0;dbg.isMemory = false;changed = true; }
        if (PRESSED(KEY_T)) { _NextOnStack();changed = true; }
        if (PRESSED(KEY_F9)) {
            const uint32_t method = STContextMethod(context);
            STSetBreak(method,dbg.code,!STIsBreak(method,dbg.code));changed = true;
        }
    }
    if (PRESSED(KEY_LEFT)) { if (dbg.isMemory) dbg.address -= 88; else if (dbg.field > 0) dbg.field--;changed = true; }
    if (PRESSED(KEY_RIGHT)) { if (dbg.isMemory) dbg.address += 88; else if (dbg.field < STFieldCount(dbg.object) - 1) dbg.field++;changed = true; }
    if (PRESSED(KEY_ENTER) && !dbg.isMemory && STFieldCount(dbg.object) > 0) { dbg.object = STField(dbg.object,dbg.field);dbg.field = 0;changed = true; }
    if (PRESSED(KEY_F7)) { STStep(1);_Look();changed = true; }
    const bool over = PRESSED(KEY_F8);
    if (PRESSED(KEY_F5) || PRESSED(KEY_ESC) || PRESSED(KEY_SCROLLLOCK)) runOnRelease = true;
    const bool showing = !keys[KEY_TAB];                                            // TAB held : the display.
    if (showing != dbg.showing) { dbg.showing = showing;changed = true; }
    if (over) { _Hide();STStepOver();return; }
    if (runOnRelease && !keys[KEY_F5] && !keys[KEY_ESC] && !keys[KEY_SCROLLLOCK]) { runOnRelease = false;DBGRun();return; } // (The image doesn't see it.)
    if (changed) _Redraw();
}
