// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Smalltalk-80 : start an image, run it, and the options.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The image is the one -load or -image says, or the last that was used (smalltalk-80.cfg), or Xerox's own,
//      VirtualImage, in /software/smalltalk-80 or at the top of the storage. If none of them is there the menu says what
//      is needed.
//
//      Options, on the PC :
//
//          -image <file>       An image on the storage
//          -load <file>        One from the PC. Its directory is the storage then, so its sources are found
//          -speed 0            Flat out, by a clock of its own, which goes on when there is nothing to do
//          -frames <n>         Run for n frames (there are 60 a second), then close
//          -screenshot <file>  Save the display (a PPM file) when it closes
//          -type <text>        Type this once it has started. \\n Return, \\e Escape, \\p waits a second
//          -script <file>      Drive it from a test script (script.c)
//          -trace <n>          Run n bytecodes, printing them as Xerox's trace 3, then close. -trace2 : as its trace 2
//          -bbtest <n>         Print n BitBlt cases and their results (source/scripts/bbcheck.py). It needs no image
//          -gccheck            Check all of memory after each garbage collection
//          -report             What it did, at the end
//          -debug              Start stopped, in the debugger (Scroll Lock)
//

#include <stdlib.h>
#include <string.h>
#include "storage_module.h"
#include "stpc.h"
#include "control_module.h"
#include "usb_keycodes.h"
#include "menu.h"
#include "script.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#ifdef RUNTIME
bool SYSUseDirectoryOf(const char *file,char *name,int size);                       // (runtime/source/main.c)
#endif

#define REPORT_FRAMES   (600)
#define CTRL            (0x11)                                                      // Either
#define BACKGROUND      (0x404040)

static const char *imageFile = NULL,*loadFile = NULL,*typeText = NULL,*scriptFile = NULL,*pictureFile = NULL;
static int traceCount = 0,bbTests = 0;
static bool isTraceBytecodes = false,isReportWanted = false;
static uint32_t framesWanted = 0;
static volatile bool resetWanted = false;

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-gccheck") == 0) intCheckAfterCollect = true;
        if (strcmp(option,"-report") == 0) isReportWanted = true;
        if (value == NULL) continue;
        if (strcmp(option,"-image") == 0) imageFile = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-script") == 0) scriptFile = value;
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-speed") == 0) STSetSpeed(atoi(value));
        if (strcmp(option,"-bbtest") == 0) bbTests = atoi(value);
        if (strcmp(option,"-trace") == 0) traceCount = atoi(value);
        if (strcmp(option,"-trace2") == 0) { traceCount = atoi(value);isTraceBytecodes = true; }
    }
}

// *******************************************************************************************
//
//                                    Starting an image
//
// *******************************************************************************************

/**
 * @brief      Load an image on the storage, and run it. It is the one that is used next time.
 *
 * @return     false if it can't be : STError() says why.
 */
bool APPStart(const char *name) {
    char copy[FS_MAXFILENAMESIZE+2] = "/";
    snprintf(copy + 1,FS_MAXFILENAMESIZE,"%.*s",FS_MAXFILENAMESIZE - 1,(name[0] == '/') ? name + 1 : name);
    #ifdef CPU_DEBUGGER
    DBGRun();
    #endif
    SCRWaitIdle();
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,BACKGROUND);
    DSPFlush(0,DSP_HEIGHT);
    if (!STLoad(copy)) return false;
    SETSetImage(copy);
    return true;
}

static const char *_FindImage(void) {
    static const char *const usual[] = { STG_ROMS "smalltalk-80/" ST_ORIGINAL,"/software/smalltalk-80/" ST_ORIGINAL,"/" ST_ORIGINAL };
    FSOBJECTINFO info;
    if (SETGetImage()[0] != '\0' && FSStatus((char *)SETGetImage(),&info) >= 0) return SETGetImage();
    for (int i = 0;i < 3;i++) if (FSStatus((char *)usual[i],&info) >= 0) return usual[i];
    return NULL;
}

// *******************************************************************************************
//
//                                     Keys, and the end
//
// *******************************************************************************************

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown) return;
    if (MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { printf("Can't write %s\n",pictureFile);return false; }
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static void _Report(void) {
    const STSTATISTICS *s = STGetStatistics();
    STMEMORY m;
    STGetMemory(&m);
    printf("%llu bytecodes, %llums busy, %u frames, %u drawn\n",(unsigned long long)s->bytecodes,(unsigned long long)s->busy / 1000,
           (unsigned)s->frames,(unsigned)s->drawn);
    printf("%u words of %u, %u objects, %u collections, %llums\n",(unsigned)m.used,(unsigned)m.room,(unsigned)m.objects,(unsigned)m.collections,
           (unsigned long long)m.collectTime / 1000);
}

/**
 * @brief      How busy it is, in the log : now and then.
 */
static void _Log(void) {
    static STSTATISTICS last;
    const STSTATISTICS *s = STGetStatistics();
    if (s->frames < last.frames) memset(&last,0,sizeof(last));                      // (It was loaded again)
    if (s->frames - last.frames < REPORT_FRAMES || framesWanted != 0) return;
    LOG("%d%% busy, %u thousand bytecodes a second, %d of %d drawn, %u objects",(int)((s->busy - last.busy) / (REPORT_FRAMES * 167)),
        (unsigned)((s->bytecodes - last.bytecodes) * 1000 / (s->busy - last.busy + 1)),(int)(s->drawn - last.drawn),REPORT_FRAMES,(unsigned)omObjectCount);
    last = *s;
}

/**
 * @brief      What isn't running an image : tracing, and BitBlt's test.
 *
 * @return     false if there is nothing more to do
 */
static bool _Tests(void) {
    if (bbTests > 0) { BBTest(bbTests);return false; }
    if (traceCount == 0) return true;
    INTSetTrace(traceCount,isTraceBytecodes);
    STStep(traceCount);
    return false;
}

/**
 * @brief      The application.
 *
 * @return     0, or on the PC 1 if something went wrong. It never returns on the board.
 */
int MAINPROGRAM(void) {
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SETLoad();
    _Options();
    LOG("Smalltalk-80 : %s, free %u bytes",COMPlatformName(),(unsigned)COMGetFreeSystemMemory());
    if (bbTests > 0) { _Tests();return 0; }
    #ifdef RUNTIME
    static char name[FS_MAXFILENAMESIZE+1];
    if (loadFile != NULL) {
        if (!SYSUseDirectoryOf(loadFile,name,sizeof(name))) { printf("%s isn't there\n",loadFile);return 1; }
        imageFile = name;
    }
    #endif
    if (imageFile == NULL && STGIsAvailable()) imageFile = _FindImage();
    bool ok = imageFile != NULL && APPStart(imageFile);
    if (ok && !_Tests()) return (STError()[0] == '\0') ? 0 : 1;
    KBDSetKeyHandler(_KeyChanged);
    if (!ok) {
        printf("%s\n",(imageFile != NULL) ? STError() : "There is no image");
        if (imageFile == NULL) DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,BACKGROUND);
        DSPFlush(0,DSP_HEIGHT);
        MENOpen(!STGIsAvailable() ? "There is no SD card" : (imageFile != NULL) ? STError() : "There is no image");
    }
    if (typeText != NULL) { INPType("\\p\\p");INPType(typeText); }
    if (scriptFile != NULL && !SCRIPTOpen(scriptFile)) return 1;
    const STSTATISTICS *s = STGetStatistics();
    bool enough = false;
    while (COMAppRunning() && !enough) {
        CTLUpdate();
        const char *start = CTLStartWanted();
        if (resetWanted) { resetWanted = false;start = ""; }
        if (start != NULL && start[0] == '\0') start = STIsLoaded() ? STImageName() : _FindImage();
        if (start != NULL) {
            char copy[FS_MAXFILENAMESIZE+1];
            snprintf(copy,sizeof(copy),"%s",start);
            MENClose();
            if (!APPStart(copy)) MENOpen(STError());
        }
        const char *saved = INTSavedName();                                         // What was saved is what to start next time
        if (saved != NULL) { SETSetImage(saved);if (!SETSave()) LOG("Can't save the settings"); }
        #ifdef CPU_DEBUGGER
        DBGUpdate();
        #endif
        if (MENUpdate() || STIsPaused()) {
            if (STGetSpeed() == 0) INTAdvanceClock(1000); else COMWait(2);          // (A script's waits go on.)
            if (!SCRIPTUpdate()) break;
            #ifdef RUNTIME
            if (framesWanted != 0 && !STIsLoaded()) break;                          // (The menu would wait for ever.)
            #endif
            COMUpdate();
            if (STFramesLeft() == 0) continue;
        }
        if (STUpdate()) {
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (!SCRIPTUpdate()) break;
            _Log();
            COMUpdate();
        }
        if (STIsLoaded() && (STHasQuit() || STError()[0] != '\0')) {                // It is over
            static char why[160];
            snprintf(why,sizeof(why),"%s",STHasQuit() ? "Smalltalk has quit" : STError());
            printf("%s\n",why);
            #ifdef RUNTIME
            if (STHasQuit() || framesWanted != 0) { ok = STHasQuit();break; }
            #endif
            STStop();
            MENOpen(why);
        }
    }
    if (isReportWanted) _Report();
    SCRWaitIdle();
    if (pictureFile != NULL && !_SavePicture()) return 1;
    return ok ? 0 : 1;
}
