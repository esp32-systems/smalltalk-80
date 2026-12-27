// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of Smalltalk-80 from the PC, over the serial link.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between the machine's frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK SMALLTALKCONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      PEEK <address> <n>          OK <data> : up to 4096 bytes of the object memory, as the image has them
//      POKE <address> <data>
//      RESET                       Load the image again
//      TYPE [<text>]               Type it. With nothing, OK <how many are left to type>
//      MOUSE <x> <y> [<buttons> [<wheel>]]  Where it is on the display, its buttons : 1 left, 2 right, 4 middle, and clicks of its wheel
//      WHERE                       OK <x> <y> <left> <top> <width> <height> : the pointer, and Smalltalk's screen, on the display
//      IMAGE                       OK <name> <error> : which is loaded, and why it stopped
//      START <name>                Load this one, and run it
//      SAVE                        Have the image save itself
//      CLOCK <seconds>             The time, since 1970 : the board has no clock
//      MENU                        OK <row> <text> : what the menu shows, if it is open
//      FRAMES                      OK <context>:<text>, ... : what is running, as names. The first is the newest
//      CODE <context>              Its address, or which it is of FRAMES. OK <pc> <offset>:<text>, ...
//      STACK <context>             OK <receiver>:<text>, <value>:<text> ...
//      OBJECT <oop>                OK <text>, <field>:<text> ...
//      STEP [<n>]                  That many bytecodes
//      BREAK [<method> <offset>]   Stop there, or if it is there take it away. None : take all away
//      CHECK                       OK <text> : look through all of memory for anything wrong
//      COLLECT                     A full collection
//      MEMORY                      OK <words used> <room> <objects> <most> <collections> <us>
//      PROCESSES                   OK <process>:<text>, ... : the running one, then those that are ready
//      PAUSE, RESUME               Stop and start the machine
//      RUN <frames>                Run that many frames, then pause
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <bytecodes> <us busy> <frames> <drawn> <free memory> <us in a frame>
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>
#ifndef RUNTIME
#include <sys/time.h>
#endif
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "smalltalk_module.h"
#include "input_module.h"
#include "screen_module.h"
#include "keyboard_module.h"
#include "../../../smalltalk-80/menu.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

#define ARGUMENTS       (8)                                                         // The command, and what follows it
static char *arguments[ARGUMENTS];
static int argumentCount;

static int _Digit(char c) {
    c = toupper(c);
    return (c >= '0' && c <= '9') ? c - '0' : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
}

//
//      An argument as a number.
//
static bool _Number(int n,uint32_t *value) {
    if (n >= argumentCount || *arguments[n] == '\0') return false;
    *value = 0;
    for (char *p = arguments[n];*p != '\0';p++) {
        int d = _Digit(*p);
        if (d < 0) return false;
        *value = (*value << 4) | d;
    }
    return true;
}

//
//      An argument as bytes (two digits each), into a buffer : returns the count, -1 if bad.
//
static int _Bytes(int n,uint8_t *buffer,int size) {
    if (n >= argumentCount) return -1;
    char *p = arguments[n];
    int count = 0;
    while (p[0] != '\0') {
        int h = _Digit(p[0]),l = (p[1] != '\0') ? _Digit(p[1]) : -1;
        if (h < 0 || l < 0 || count >= size) return -1;
        buffer[count++] = (h << 4) | l;
        p += 2;
    }
    return count;
}

//
//      An argument as a name (bytes, ended with a zero).
//
static bool _Name(int n,char *name) {
    int count = _Bytes(n,(uint8_t *)name,FS_MAXFILENAMESIZE);
    if (count < 0) return false;
    name[count] = '\0';
    return true;
}

// *******************************************************************************************
//
//                                      Replies
//
// *******************************************************************************************

static void _Reply(const char *text) {
    strcpy(reply,text);
}

static void _AddHex(const uint8_t *bytes,int count) {
    static const char hex[] = "0123456789ABCDEF";
    char *p = reply + strlen(reply);
    for (int i = 0;i < count && p - reply < LINE_SIZE - 4;i++) {
        *p++ = hex[bytes[i] >> 4];*p++ = hex[bytes[i] & 15];
    }
    *p = '\0';
}

static void _AddText(const char *format,uint32_t value) {
    int n = strlen(reply);
    snprintf(reply + n,LINE_SIZE - n,format,(unsigned)value);
}

static void _Error(const char *message,int32_t code) {
    snprintf(reply,LINE_SIZE,"ERR %s (%d)",message,(int)code);
}

// *******************************************************************************************
//
//                                      File commands
//
// *******************************************************************************************

static void _Dir(void) {
    char name[FS_MAXFILENAMESIZE+1];
    if (!_Name(1,name)) { _Error("name",0);return; }
    int32_t h = FSOpenDirectory(name[0] == '\0' ? "/" : name);
    if (h < 0) { _Error("directory",h);return; }
    _Reply("OK ");
    FSOBJECTINFO info;
    bool first = true;
    int32_t e;
    while ((e = FSReadDirectory(h,&info)) == 0 || e == FSERR_BADNAME) {
        if (e != 0) continue;                                                       // (Too long a name.)
        if (strlen(reply) + strlen(info.name) * 2 + 16 >= LINE_SIZE) break;
        if (!first) strcat(reply,",");
        first = false;
        _AddText(info.isDirectory ? "D:%X:" : "F:%X:",info.size);
        _AddHex((uint8_t *)info.name,strlen(info.name));
    }
    FSCloseDirectory(h);
}

static void _Read(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t offset,count;
    if (!_Name(1,name) || !_Number(2,&offset) || !_Number(3,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    int32_t h = FSOpen(name);
    if (h < 0) { _Error("open",h);return; }
    int32_t got = FSSeek(h,offset);
    if (got >= 0) got = FSRead(h,data,count);
    FSClose(h);
    if (got < 0 && got != FSERR_EOF) { _Error("read",got);return; }
    _Reply("OK ");
    _AddHex(data,got < 0 ? 0 : got);
}

static void _Write(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t offset;
    int count = _Bytes(3,data,MAX_DATA);
    if (!_Name(1,name) || !_Number(2,&offset) || count < 0) { _Error("arguments",0);return; }
    int32_t h = FSOpen(name);
    if (h < 0) { _Error("open",h);return; }
    int32_t done = FSSeek(h,offset);
    if (done >= 0) done = FSWrite(h,data,count);
    int32_t closed = FSClose(h);
    if (done != count) { _Error("write",done);return; }
    if (closed < 0) { _Error("close",closed);return; }
    _Reply("OK");
}

static void _Zero(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t offset,count;
    if (!_Name(1,name) || !_Number(2,&offset) || !_Number(3,&count)) { _Error("arguments",0);return; }
    int32_t h = FSOpen(name);
    if (h < 0) { _Error("open",h);return; }
    int32_t done = FSSeek(h,offset);
    memset(data,0,MAX_DATA);
    while (done >= 0 && count > 0) {
        const uint32_t size = (count > MAX_DATA) ? MAX_DATA : count;
        done = FSWrite(h,data,size);
        if (done != (int32_t)size) done = -1;
        count -= size;
    }
    int32_t closed = FSClose(h);
    if (done < 0 || closed < 0) _Error("write",done); else _Reply("OK");
}

static void _NameCommand(int32_t (*action)(char *),const char *what) {
    char name[FS_MAXFILENAMESIZE+1];
    if (!_Name(1,name)) { _Error("name",0);return; }
    int32_t e = action(name);
    if (e < 0) _Error(what,e); else _Reply("OK");
}

static int32_t _DeleteAny(char *name) {                                             // A file, or an empty directory
    int32_t h = FSOpenDirectory(name);
    if (h >= 0) {                                                                   // It is a directory.
        FSCloseDirectory(h);
        return FSDeleteDirectory(name);
    }
    return FSDelete(name);
}

static void _Rename(void) {
    char from[FS_MAXFILENAMESIZE+1],to[FS_MAXFILENAMESIZE+1];
    if (!_Name(1,from) || !_Name(2,to)) { _Error("names",0);return; }
    int32_t e = FSRename(from,to);
    if (e < 0) _Error("rename",e); else _Reply("OK");
}

// *******************************************************************************************
//
//                                      The machine's commands
//
// *******************************************************************************************

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = STPeek(address + i);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) STPoke(address + i,data[i]);
    _Reply("OK");
}

static void _Report(void) {                                                         // As if from a device plugged in
    static uint8_t report[MAX_REPORT];
    uint32_t id;
    int count = (argumentCount > 3) ? _Bytes(3,report,MAX_REPORT) : 0;
    if (argumentCount < 3 || !_Number(2,&id) || count < 0) { _Error("arguments",0);return; }
    USBREPORT r = { .type = arguments[1][0],.device = 90 + (id & 7),.vid = id >> 16,.pid = id,.data = report,.length = count };
    USBPretend(&r);
    _Reply("OK");
}

static void _Keys(void) {
    uint32_t modifiers;
    int count = (argumentCount > 2) ? _Bytes(2,data,6) : 0;
    if (!_Number(1,&modifiers) || count < 0) { _Error("arguments",0);return; }
    KBDHoldKeys(modifiers,data,count);
    _Reply("OK");
}

//
//      PROFILE <us> <core> starts it, and PROFILE 0 <n> gets the addresses from the nth (none at the end).
//
static void _Profile(void) {
    #ifndef RUNTIME
    uint32_t us,from = 0;
    if (!_Number(1,&us)) { _Error("arguments",0);return; }
    _Reply("OK");
    _Number(2,&from);
    if (us != 0) { COMStartProfile(from & 1,us);return; }
    const uint32_t *where;
    const int count = COMGetProfile(&where);
    for (int i = 0;i < 400 && from + i < (uint32_t)count;i++) _AddText(" %X",where[from + i]);
    #else
    _Error("only on the board",0);
    #endif
}

//
//      Places are on the display, as they are in a picture of it.
//
static void _Mouse(void) {
    uint32_t x,y,b = 0,wheel;
    int left,top,width,height;
    if (!_Number(1,&x) || !_Number(2,&y)) { _Error("arguments",0);return; }
    _Number(3,&b);
    SCRScreenPosition(&left,&top,&width,&height);
    INPMoveTo((int16_t)x - left,(int16_t)y - top);
    INPSetButtons((b & 1) | ((b & 2) ? 4 : 0) | ((b & 4) ? 2 : 0));                 // (The mouse module has the middle one second)
    if (_Number(4,&wheel)) INPTurnWheel((int16_t)wheel);
    _Reply("OK");
}

static void _Where(void) {
    int x,y,left,top,width,height;
    INPGetPointer(&x,&y);SCRScreenPosition(&left,&top,&width,&height);
    _Reply("OK");_AddText(" %X",x + left);_AddText(" %X",y + top);
    _AddText(" %X",left);_AddText(" %X",top);_AddText(" %X",width);_AddText(" %X",height);
}

// *******************************************************************************************
//
//                                      What is running
//
// *******************************************************************************************

#define FRAMES          (100)                                                       // The most that are sent
#define TEXT            (100)

static bool _AddValue(uint32_t value,const char *text) {                            // false if there isn't the room
    if (strlen(reply) + strlen(text) * 2 + 16 >= LINE_SIZE) return false;
    _AddText(" %X:",value);
    _AddHex((const uint8_t *)text,strlen(text));
    return true;
}
static void _Image(void) {
    _Reply("OK ");
    _AddHex((const uint8_t *)STImageName(),strlen(STImageName()));strcat(reply," ");
    _AddHex((const uint8_t *)STError(),strlen(STError()));
}
static void _Frames(void) {
    static uint32_t contexts[FRAMES];
    char text[TEXT];
    const int count = (STIsLoaded() ? STGetFrames(contexts,FRAMES) : 0);
    _Reply("OK");
    for (int i = 0;i < count;i++) { STDescribeContext(contexts[i],text,sizeof(text));if (!_AddValue(contexts[i],text)) break; }
}
static bool _IsContext(uint32_t c) {                                                // One that is running : anything else isn't safe
    static uint32_t contexts[FRAMES];
    const int count = STIsLoaded() ? STGetFrames(contexts,FRAMES) : 0;
    for (int i = 0;i < count;i++) if (contexts[i] == c) return true;
    return false;
}
static bool _Context(uint32_t *c) {                                                 // Its address, or which it is, as it may be running
    static uint32_t contexts[FRAMES];
    if (!_Number(1,c)) return false;
    if (STIsLoaded() && *c < FRAMES) {
        const int count = STGetFrames(contexts,FRAMES);
        if ((int)*c < count) *c = contexts[*c];
    }
    return _IsContext(*c);
}
static void _Code(void) {
    uint32_t c;
    char text[TEXT];
    if (!_Context(&c)) { _Error("context",0);return; }
    _Reply("OK");_AddText(" %X",STContextPC(c));
    for (int at = -1,next;(next = STDisassemble(c,at,text,sizeof(text))) != 0;at = next) if (!_AddValue(STDisassembleAt(),text)) break;
}
static void _Stack(void) {
    static uint32_t values[64];
    uint32_t c;
    char text[TEXT];
    if (!_Context(&c)) { _Error("context",0);return; }
    _Reply("OK");
    STDescribe(STContextReceiver(c),text,sizeof(text));_AddValue(STContextReceiver(c),text);
    for (int i = 0,n = STContextStack(c,values,64);i < n;i++) { STDescribe(values[i],text,sizeof(text));if (!_AddValue(values[i],text)) break; }
}
static void _Object(void) {
    uint32_t o;
    char text[TEXT];
    if (!_Number(1,&o) || !STIsLoaded() || !STIsObject(o)) { _Error("object",0);return; }
    _Reply("OK");
    STDescribe(o,text,sizeof(text));_AddValue(o,text);
    for (int i = 0,n = STFieldCount(o);i < n;i++) { STDescribe(STField(o,i),text,sizeof(text));if (!_AddValue(STField(o,i),text)) break; }
}
static void _Step(void) {
    uint32_t n = 1;
    _Number(1,&n);
    if (!STIsPaused()) STPause(true);
    STStep(n);
    _Reply("OK");
}
static void _Break(void) {
    uint32_t method,offset;
    if (argumentCount < 2) STClearBreaks();
    else if (!_Number(1,&method) || !_Number(2,&offset)) { _Error("arguments",0);return; }
    else STSetBreak(method,offset,!STIsBreak(method,offset));
    _Reply("OK");
}
static void _Check(void) {
    char text[TEXT];
    STCheck(text,sizeof(text));
    _Reply("OK ");_AddHex((const uint8_t *)text,strlen(text));
}
static void _Memory(void) {
    STMEMORY m;
    STGetMemory(&m);
    snprintf(reply,LINE_SIZE,"OK %X %X %X %X %X %llX",(unsigned)m.used,(unsigned)m.room,(unsigned)m.objects,(unsigned)m.mostObjects,
             (unsigned)m.collections,(unsigned long long)m.collectTime);
}

static void _Processes(void) {
    static uint32_t processes[FRAMES];
    char text[TEXT];
    const int count = STIsLoaded() ? STGetProcesses(processes,FRAMES) : 0;
    _Reply("OK");
    for (int i = 0;i < count;i++) { STDescribeProcess(processes[i],text,sizeof(text));if (!_AddValue(processes[i],text)) break; }
}

static void _Save(void) { if (STSave()) _Reply("OK"); else _Error("HostFiles.st has to be filed in first",0); }

static bool startWanted = false;
static char startName[FS_MAXFILENAMESIZE+1];
const char *CTLStartWanted(void) { const bool was = startWanted;startWanted = false;return was ? startName : NULL; }

static void _Start(void) {
    if (!_Name(1,startName)) { _Error("name",0);return; }
    startWanted = true;_Reply("OK");
}

static void _Type(void) {                                                           // With nothing, how many are still to be typed
    if (argumentCount < 2) { _Reply("OK");_AddText(" %X",INPTypingLeft());return; }
    int count = _Bytes(1,data,MAX_DATA - 1);
    if (count < 0) { _Error("arguments",0);return; }
    data[count] = '\0';
    INPType((char *)data);
    _Reply("OK");
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > 1) { _Error("arguments",0);return; }
        STSetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",STGetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    STRunFrames(frames);
    _Reply("OK");
}

//
//      The board has no clock that is kept, so it can be told the time : seconds since 1970, in local time.
//
static void _Clock(void) {
    uint32_t s;
    if (!_Number(1,&s)) { _Error("arguments",0);return; }
    #ifndef RUNTIME
    struct timeval tv = { .tv_sec = s,.tv_usec = 0 };
    settimeofday(&tv,NULL);
    #endif
    _Reply("OK");
}

static void _Menu(void) {
    const char *text;
    const int row = MENText(&text);
    _Reply("OK");
    if (row >= 0) { _AddText(" %X ",row);_AddHex((const uint8_t *)text,strlen(text)); }
}

static void _Reset(void) { startName[0] = '\0';startWanted = true;_Reply("OK"); }

static void _Statistics(void) {
    const STSTATISTICS *s = STGetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)s->bytecodes,(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory(),16667);
}

static void _Tasks(void) {
    static COMTASKTIME tasks[24];
    int count = COMGetTaskTimes(tasks,24);
    _Reply("OK ");
    for (int i = 0;i < count;i++) {
        for (char *p = tasks[i].name;*p != '\0';p++) if (*p == ' ' || *p == ',' || *p == ':') *p = '_';
        int n = strlen(reply);
        snprintf(reply + n,LINE_SIZE - n,"%s%s:%d:%X",i ? "," : "",tasks[i].name,tasks[i].core,(unsigned)tasks[i].us);
    }
}

//
//      A line of the display, as runs of a colour : most are the same as the one above, or have
//      few, so a picture is quick to send.
//
static void _Line(void) {
    uint32_t y;
    if (!_Number(1,&y) || y >= DSP_HEIGHT) { _Error("line",0);return; }
    static const uint8_t *fb = NULL;
    if (y == 0 || fb == NULL) fb = DSPGetFrameBuffer();                             // (It waits for lines being drawn.)
    if (fb == NULL) { _Error("no display",0);return; }
    const uint8_t *p = fb + y * DSP_STRIDE;
    if (y > 0 && memcmp(p,p - DSP_STRIDE,DSP_STRIDE) == 0) { _Reply("OK =");return; }
    _Reply("OK ");
    char *out = reply + 3;
    for (int x = 0;x < DSP_WIDTH && out - reply < LINE_SIZE - 16;) {
        int start = x;
        const uint8_t *c = p + x * 3;
        while (x < DSP_WIDTH && memcmp(p + x * 3,c,3) == 0) x++;
        out += sprintf(out,"%03X%02X%02X%02X",x - start,c[2],c[1],c[0]);
    }
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < ARGUMENTS) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK SMALLTALKCONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",STIsPaused());_AddText(" %X",STFramesLeft());_AddText(" %X",STGetStatistics()->frames); }
    else if (strcmp(word,"DIR") == 0) _Dir();
    else if (strcmp(word,"READ") == 0) _Read();
    else if (strcmp(word,"WRITE") == 0) _Write();
    else if (strcmp(word,"ZERO") == 0) _Zero();
    else if (strcmp(word,"CREATE") == 0) _NameCommand(FSCreate,"create");
    else if (strcmp(word,"DELETE") == 0) _NameCommand(_DeleteAny,"delete");
    else if (strcmp(word,"MKDIR") == 0) _NameCommand(FSCreateDirectory,"mkdir");
    else if (strcmp(word,"RENAME") == 0) _Rename();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"START") == 0) _Start();
    else if (strcmp(word,"MOUSE") == 0) _Mouse();
    else if (strcmp(word,"IMAGE") == 0) _Image();
    else if (strcmp(word,"FRAMES") == 0) _Frames();
    else if (strcmp(word,"CODE") == 0) _Code();
    else if (strcmp(word,"STACK") == 0) _Stack();
    else if (strcmp(word,"OBJECT") == 0) _Object();
    else if (strcmp(word,"STEP") == 0) _Step();
    else if (strcmp(word,"BREAK") == 0) _Break();
    else if (strcmp(word,"CHECK") == 0) _Check();
    else if (strcmp(word,"MEMORY") == 0) _Memory();
    else if (strcmp(word,"COLLECT") == 0) { STCollect();_Reply("OK"); }
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"PAUSE") == 0) { STPause(true);_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { STPause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"REPORT") == 0) _Report();
    else if (strcmp(word,"PROCESSES") == 0) _Processes();
    else if (strcmp(word,"SAVE") == 0) _Save();
    else if (strcmp(word,"WHERE") == 0) _Where();
    else if (strcmp(word,"CLOCK") == 0) _Clock();
    else if (strcmp(word,"MENU") == 0) _Menu();
    else if (strcmp(word,"KEYS") == 0) _Keys();
    else if (strcmp(word,"PROFILE") == 0) _Profile();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (strcmp(word,"TASKS") == 0) _Tasks();
    else if (strcmp(word,"LINE") == 0) _Line();
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
