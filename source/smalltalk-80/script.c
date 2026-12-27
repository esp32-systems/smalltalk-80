// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      script.c
//      Purpose :   -script <file> (the PC) : drive the image as a user would, for tests.
//                  One command a line, run in turn :
//                      wait <ms>           let the image run
//                      move <x> <y>        the pointer, in Smalltalk screen pixels
//                      press red|yellow|blue / release
//                      wheel <clicks>      turn it
//                      shift down|up
//                      type <text>         the rest of the line ; \n is return
//                      shot <file>         the display, as a PPM
//                      key <name>          a key for the system menu : sysrq up down
//                                          s r enter esc
//                      quit
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "stpc.h"
#include "usb_keycodes.h"
#include "script.h"
#include "menu.h"

#ifdef RUNTIME

static FILE *script = NULL;
static uint32_t waitUntil = 0;

bool SCRIPTOpen(const char *name) {
    script = fopen(name,"r");
    if (script == NULL) LOG("Can't open script %s",name);
    return script != NULL;
}

static void _Shot(const char *name) {
    FILE *f = fopen(name,"wb");
    if (f == NULL) return;
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    uint8_t *fb = DSPGetFrameBuffer();
    for (int y = 0;y < DSP_HEIGHT;y++) fwrite(fb + y * DSP_STRIDE,1,DSP_WIDTH * 3,f);
    fclose(f);
}

/**
 * @brief      Run the script's next commands, if it is time.
 *
 * @return     false when it has finished (quit, or the end).
 */
bool SCRIPTUpdate(void) {
    if (script == NULL) return true;
    char line[1024];
    while ((int32_t)(INTMilliseconds() - waitUntil) >= 0) {
        if (fgets(line,sizeof(line),script) == NULL) return false;
        line[strcspn(line,"\r\n")] = '\0';
        char *arg = strchr(line,' ');
        if (arg != NULL) *arg++ = '\0'; else arg = line + strlen(line);
        LOG("Script : %s %s",line,arg);
        if (strcmp(line,"wait") == 0) waitUntil = INTMilliseconds() + atoi(arg);
        if (strcmp(line,"move") == 0) { int x = 0,y = 0;sscanf(arg,"%d %d",&x,&y);INPMoveTo(x,y); }
        if (strcmp(line,"press") == 0) INPSetButtons(strcmp(arg,"red") == 0 ? 1 : strcmp(arg,"yellow") == 0 ? 4 : 2);
        if (strcmp(line,"release") == 0) INPSetButtons(0);
        if (strcmp(line,"shift") == 0) INPHoldShift(strcmp(arg,"down") == 0);
        if (strcmp(line,"wheel") == 0) INPTurnWheel(atoi(arg));
        if (strcmp(line,"type") == 0) INPType(arg);
        if (strcmp(line,"shot") == 0) _Shot(arg);
        if (strcmp(line,"key") == 0) {
            static const char *names[] = { "sysrq","up","down","s","r","enter","esc",NULL };
            static const uint8_t codes[] = { KEY_SYSRQ,KEY_UP,KEY_DOWN,KEY_S,KEY_R,KEY_ENTER,KEY_ESC };
            for (int i = 0;names[i] != NULL;i++) if (strcmp(arg,names[i]) == 0) { MENKey(codes[i]);MENUpdate(); };
        }
        if (strcmp(line,"quit") == 0) return false;
    }
    return true;
}

#else

bool SCRIPTOpen(const char *name) { return false; }
bool SCRIPTUpdate(void) { return true; }

#endif
