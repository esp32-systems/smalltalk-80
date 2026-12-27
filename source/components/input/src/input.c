// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   The mouse and keyboard as input words.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      The mouse : the pointer is kept on the Smalltalk screen, its position (screen pixels)
//      sent as X and Y words no more often than the sample interval, and moved when the
//      image moves the cursor while it is linked. Buttons : left red (130), right yellow
//      (129), middle blue (128). Many mice haven't got a good middle button, so these are blue too :
//
//      Alt or Shift + left     For as long as left is down
//      Turning the wheel       Goes down, and stays down, as a menu is only there while its button is. Left (or any
//                              button), or turning it again, lets it go, which chooses what is pointed at
//
//      The keyboard : the image expects the Alto's undecoded keyboard (each key down and up,
//      by its unshifted character ; shift, control and lock separate). Shift and control
//      are sent as they go down and up. Each character typed is sent as the key that the
//      image's own keyboard map (Sensor's first field) turns into that character, with
//      shift changed round it if the character needs the other shift. With control down,
//      the key is sent as it is and the image applies control. Caps lock toggles lock.
//
// *******************************************************************************************
// *******************************************************************************************

#include "stpc.h"
#include "usb_keycodes.h"

#define WORD(type,value)    ((uint16_t)(((type) << 12) | ((value) & 0xFFF)))
#define DELTA_TIME          (0)
#define MOUSE_X             (1)
#define MOUSE_Y             (2)
#define DOWN                (3)
#define UP                  (4)
#define ABSOLUTE_TIME       (5)

#define RED                 (130)
#define YELLOW              (129)
#define BLUE                (128)
#define LEFT_SHIFT          (136)
#define CONTROL             (138)
#define LOCK                (139)
#define KEY_DEL             (127)

static uint32_t lastEventTime = 0;
static bool started = false;
#define NOWHERE     (-10000)                                                        // The pointer hasn't been anywhere yet
static int pointerX = NOWHERE,pointerY = 0;
static int lastX = -1,lastY = -1;                                                   // Last mouse position sent
static uint32_t lastMoveTime = 0;
static int lastButtons = 0;                                                         // Red 4, yellow 2, blue 1
static bool shiftDown = false,controlDown = false,lockDown = false;
static bool capsWasDown = false,deleteWasDown = false;
static OOP sensor = 0;
static int testButtons = 0,testWheel = 0;
static bool testShift = false;
                                                                                    // Those are held by a test, or control.py
#define TYPED_SIZE  (4096)                                                          // Characters typed, not yet sent
static uint8_t typed[TYPED_SIZE];
static int typedHead = 0,typedTail = 0;
#define WAIT        (0xFF)                                                          // In them : wait a second
static uint32_t typeAfter = 0;
static bool isWheelButton = true;                                                   // The wheel is the middle button
#define MAX_WAITING (16)                                                            // Send a character only below this

/**
 * @brief      Start an event : the time word (or words).
 */
static void _Time(void) {
    uint32_t now = INTMilliseconds();
    uint32_t delta = now - lastEventTime;
    if (!started || delta > 0xFFF) {
        INTPostInputWord(WORD(ABSOLUTE_TIME,0));
        INTPostInputWord((uint16_t)(now >> 16));
        INTPostInputWord((uint16_t)(now & 0xFFFF));
        started = true;
    } else {
        INTPostInputWord(WORD(DELTA_TIME,delta));
    }
    lastEventTime = now;
}

static void _Device(int type,int device) {
    _Time();
    INTPostInputWord(WORD(type,device));
}

// *******************************************************************************************
//
//                                        The mouse
//
// *******************************************************************************************

static bool _IsShift(void) {
    return testShift || KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
}

#define WHEEL_STILL (300)                                                           // Turned again after this long is another turn
#define WHEEL_AWAY  (1000)                                                          // Not asked for this long : it was the system menu's

/**
 * @brief      The buttons, with those that stand for the middle one.
 *
 * @param[in]  hb    The mouse's : 1 left, 2 middle, 4 right
 *
 * @return     Red 4, yellow 2, blue 1
 */
static int _Buttons(int hb) {
    static bool wasLeft = false,leftIsBlue = false;
    static bool isHeld = false,isIgnored = false;                                   // By the wheel ; the button that let it go
    static int32_t lastWheel = 0;
    static uint32_t turnedAt = 0,askedAt = 0;
    uint32_t now = INTMilliseconds();
    int32_t wheel = HIDGetMouseWheel() + testWheel;
    if (now - askedAt > WHEEL_AWAY) lastWheel = wheel;
    askedAt = now;
    if (!isWheelButton) { lastWheel = wheel;isHeld = false; }
    if (wheel != lastWheel) {
        if (now - turnedAt > WHEEL_STILL && hb == 0) isHeld = !isHeld;              // (However far it is turned at once)
        lastWheel = wheel;turnedAt = now;
    }
    if (isHeld && hb != 0) { isHeld = false;isIgnored = true; }                     // This click only lets go
    if (hb == 0) isIgnored = false;
    if (isIgnored) hb = 0;
    bool left = (hb & 1) != 0;                                                      // What was down with it when it went down
    if (left && !wasLeft) leftIsBlue = KBDIsUSBKeyDown(KEY_LEFTALT) || KBDIsUSBKeyDown(KEY_RIGHTALT) ||
                                       _IsShift();
    wasLeft = left;
    int buttons = isHeld ? 1 : 0;
    if (left) buttons |= leftIsBlue ? 1 : 4;                                        // Left : red, or blue
    if (hb & 4) buttons |= 2;                                                       // Right : yellow
    if (hb & 2) buttons |= 1;                                                       // Middle : blue
    return buttons;
}

//
//      Where the pointer is, on Smalltalk's screen. A mouse on the board only says how far it has moved. On the PC
//      it is wherever the PC's pointer is, once that has moved.
//
static void _MovePointer(void) {
    static int32_t movedX = 0,movedY = 0;
    static int hostX = -1,hostY = -1;
    static bool wasMouse = false;
    int32_t mx,my;
    int hx,hy,sx,sy,sw,sh;
    const bool isMouse = HIDGetMouseMovement(&mx,&my);
    if (HIDGetPointer(&hx,&hy)) {
        if (hx != hostX || hy != hostY) {
            hostX = hx;hostY = hy;
            SCRScreenPosition(&sx,&sy,&sw,&sh);
            pointerX = hx - sx;pointerY = hy - sy;
        }
    } else if (isMouse && wasMouse) {
        pointerX += mx - movedX;pointerY += my - movedY;
    }
    if (isMouse) { movedX = mx;movedY = my;wasMouse = true; }
}

static void _UpdateMouse(void) {
    int sx,sy,sw,sh;
    SCRScreenPosition(&sx,&sy,&sw,&sh);
    if (sw <= 0 || sh <= 0) return;
    int32_t hb;
    HIDGetMouseStatus(NULL,NULL,&hb);
    hb |= testButtons;
    if (pointerX == NOWHERE) { pointerX = sw / 2;pointerY = sh / 2; }
    if (lastX >= 0 && (intMouseX != lastX || intMouseY != lastY)) {                 // The image moved it (cursorLoc: linked)
        pointerX = lastX = intMouseX;pointerY = lastY = intMouseY;
    }
    _MovePointer();
    if (pointerX < 0) pointerX = 0;                                                 // Kept on the Smalltalk screen
    if (pointerX >= sw) pointerX = sw - 1;
    if (pointerY < 0) pointerY = 0;
    if (pointerY >= sh) pointerY = sh - 1;
    const int x = pointerX,y = pointerY;
    uint32_t now = INTMilliseconds();
    if ((x != lastX || y != lastY) && (int32_t)(now - lastMoveTime) >= intSampleInterval) {
        lastMoveTime = now;
        intMouseX = x;intMouseY = y;
        if (intCursorLinked) { intCursorX = x;intCursorY = y; }
        _Time();
        INTPostInputWord(WORD(MOUSE_X,x));
        INTPostInputWord(WORD(MOUSE_Y,y));
        lastX = x;lastY = y;
    }
    int buttons = _Buttons(hb);
    static const int device[3] = { BLUE,YELLOW,RED };                               // Bits 0,1,2
    for (int b = 0;b < 3;b++) {
        int m = 1 << b;
        if ((buttons ^ lastButtons) & m) _Device((buttons & m) ? DOWN : UP,device[b]);
    }
    lastButtons = buttons;
}

// *******************************************************************************************
//
//                                       The keyboard
//
// *******************************************************************************************

/**
 * @return     The image's keyboard map (a 1,280-byte String), or 0.
 */
static OOP _KeyboardMap(void) {
    if (sensor == 0) {
        sensor = OMGlobalValue("Sensor");
        if (sensor == 0) { sensor = OOP_NIL;LOG("No Sensor"); }
    }
    if (sensor == OOP_NIL || OMIsInteger(sensor) || !OMHasPointers(sensor)) return 0;
    OOP map = OMFetchPointer(sensor,0);
    if (OMIsInteger(map) || OMClassOf(map) != OOP_CLASS_STRING || OMByteLength(map) < 1280) return 0;
    return map;
}

static void _Shift(bool down) {
    if (down != shiftDown) { _Device(down ? DOWN : UP,LEFT_SHIFT);shiftDown = down; }
}

static void _Key(int key) {
    _Device(DOWN,key);
    _Device(UP,key);
}

/**
 * @brief      Send a character typed.
 */
static void _Character(int c) {
    if (controlDown && c >= 1 && c <= 26) { _Key('a' + c - 1);return; }            // Control + letter
    if (c == KBD_BACKSPACE || c == KBD_TAB || c == KBD_RETURN || c == KBD_ESCAPE) { _Key(c);return; }
    OOP map = _KeyboardMap();
    if (map == 0) return;
    bool lock = lockDown && !controlDown;
    for (int pass = 0;pass < 2;pass++) {                                            // The shift as it is first, then the other
        bool shift = (pass == 0) ? shiftDown : !shiftDown;
        int base = shift ? 256 : (lock ? 1024 : 0);
        for (int key = 1;key < 256;key++) {
            if (OMFetchByte(map,base + key) != c) continue;
            bool was = shiftDown;
            _Shift(shift);
            _Key(key);
            _Shift(was);
            return;
        }
    }
}

static void _Queue(int c) {
    int next = (typedTail + 1) % TYPED_SIZE;
    if (next != typedHead) { typed[typedTail] = (uint8_t)c;typedTail = next; }
}

static void _UpdateKeyboard(void) {
    _Shift(_IsShift());
    bool control = KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL);
    if (control != controlDown) { _Device(control ? DOWN : UP,CONTROL);controlDown = control; }
    bool caps = KBDIsUSBKeyDown(KEY_CAPSLOCK);                                      // Lock : toggled
    if (caps && !capsWasDown) { lockDown = !lockDown;_Device(lockDown ? DOWN : UP,LOCK); }
    capsWasDown = caps;
    bool del = KBDIsUSBKeyDown(KEY_DELETE);
    if (del && !deleteWasDown) _Key(KEY_DEL);
    deleteWasDown = del;
    int c;
    while ((c = KBDGetKey()) != 0) _Queue(c);
    while (typedHead != typedTail && INTInputWordsWaiting() < MAX_WAITING && (int32_t)(INTMilliseconds() - typeAfter) >= 0) {
        const int next = typed[typedHead];                                          // A few at a time : the queue, and the signals, have limits
        typedHead = (typedHead + 1) % TYPED_SIZE;
        if (next == WAIT) typeAfter = INTMilliseconds() + 1000; else _Character(next);
    }
}

/**
 * @brief      Forget what was typed on the keyboard : it wasn't for the image.
 */
void INPFlush(void) { while (KBDGetKey() != 0) {} }

/**
 * @brief      An image has been loaded : nothing is known to be down, or typed, and its Sensor hasn't been found.
 */
void INPReset(void) {
    INPFlush();
    started = false;lastX = lastY = -1;lastMoveTime = 0;lastButtons = 0;
    shiftDown = controlDown = lockDown = false;
    sensor = 0;typedHead = typedTail = 0;typeAfter = 0;
    testButtons = 0;testShift = false;
}

/**
 * @brief      Read the mouse and keyboard and post their words. Nothing is posted until the
 *             image has given its input semaphore.
 */
void INPUpdate(void) {
    if (intInputSemaphore == 0 || intInputSemaphore == OOP_NIL) {
        while (KBDGetKey() != 0) {}                                                 // (Nothing reads them yet)
        return;
    }
    _UpdateMouse();
    _UpdateKeyboard();
}

// *******************************************************************************************
//
//                          For control.py, and test scripts (-script)
//
// *******************************************************************************************

void INPMoveTo(int x,int y) { pointerX = x;pointerY = y; }
void INPGetPointer(int *x,int *y) { *x = (pointerX == NOWHERE) ? 0 : pointerX;*y = pointerY; }

void INPSetWheel(int on) { isWheelButton = on != 0; }
int INPGetWheel(void) { return isWheelButton; }

void INPSetButtons(int buttons) {
    testButtons = buttons;
}

void INPHoldShift(bool down) {
    testShift = down;
}

void INPTurnWheel(int clicks) {
    testWheel += clicks;
}

void INPType(const char *text) {
    while (*text != '\0') {
        int c = (unsigned char)*text++;
        if (c == '\\' && *text == 'n') { c = KBD_RETURN;text++; }
        else if (c == '\\' && *text == 'e') { c = KBD_ESCAPE;text++; }
        else if (c == '\\' && *text == 'p') { c = WAIT;text++; }
        else if (c == '\n') c = KBD_RETURN;
        _Queue(c);
    }
}

int INPTypingLeft(void) { return (typedTail - typedHead + TYPED_SIZE) % TYPED_SIZE; }
