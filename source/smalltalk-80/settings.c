// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is smalltalk-80.cfg : a line for each, its name and value. A line that isn't known, or a value that can't be, is ignored.
//      It is written when the menu closes, if something was changed. The command line's options are used after it is read.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stpc.h"
#include "menu.h"

#ifdef RUNTIME
#define DIRECTORY       "/"
#define FILE_NAME       "/smalltalk-80.cfg"
#else
#define DIRECTORY       "/smalltalk-80"
#define FILE_NAME       "/smalltalk-80/smalltalk-80.cfg"                                        // The rest of the card is for other things.
#endif
#define FILE_SIZE       (1024)                                                      // The most that is read

static char image[FS_MAXFILENAMESIZE+1] = "";

const char *SETGetImage(void) { return image; }
void SETSetImage(const char *name) { snprintf(image,sizeof(image),"%s",name); }

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "wheel",0,1,INPGetWheel,INPSetWheel }                                         // 1 : it is the middle button
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        const int number = atoi(value);
        if (strcmp(line,"image") == 0) SETSetImage(value);
        for (int i = 0;i < SETTINGS;i++)
            if (strcmp(line,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
    }
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    if (image[0] != '\0') size += snprintf(data + size,sizeof(data) - size,"image %s\n",image);
    if (!STGIsAvailable()) return false;
    FSCreateDirectory(DIRECTORY);                                                   // A new card hasn't got it.
    int32_t h = FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE);
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
