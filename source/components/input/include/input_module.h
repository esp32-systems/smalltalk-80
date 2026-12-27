// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input_module.h
//      Purpose :   The mouse and keyboard, as the image's input words (primitives.md,
//                  Input words ; hardware.md, Mouse and Keyboard).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPUpdate(void);                                                               // Read the mouse and keyboard, post words
void INPReset(void);                                                                // An image has been loaded
void INPFlush(void);                                                                // Forget what the keyboard typed
void INPSetWheel(int on);                                                           // Turning the wheel is the middle button, or nothing
int INPGetWheel(void);

//
//      For control.py, and test scripts
//
void INPMoveTo(int x,int y);                                                        // The pointer, on Smalltalk's screen
void INPGetPointer(int *x,int *y);
void INPSetButtons(int buttons);                                                    // Held as well as the mouse's : 1 left, 2 middle, 4 right
void INPHoldShift(bool down);
void INPTurnWheel(int clicks);
void INPType(const char *text);                                                     // \n Return, \e Escape, \p waits a second
int INPTypingLeft(void);                                                            // Characters still to send
