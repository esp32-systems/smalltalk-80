// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      menu.h
//      Purpose :   The menu, the settings, and starting an image.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

bool MENKey(uint8_t code);                                                          // One has gone down : true if it is the menu's
bool MENUpdate(void);                                                               // Call it all the time : true if it is open
void MENOpen(const char *why);                                                      // Open it, saying something
void MENClose(void);
int MENText(const char **textPtr);                                                  // For control.py : the row chosen, or -1
void SETLoad(void);                                                                 // Before the command line's options
bool SETSave(void);
const char *SETGetImage(void);                                                      // The last that was used, "" for none
void SETSetImage(const char *name);

bool APPStart(const char *name);                                                    // Load an image, and run it. It is the one to start next time
