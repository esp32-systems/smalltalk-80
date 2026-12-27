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

void INPUpdate(void);
void INPMoveTo(int x,int y);                                                        // Tests : move the pointer (screen pixels)
void INPSetButtons(int buttons);                                                    // Tests : host buttons held (as HID bits)
void INPHoldShift(bool down);                                                       // Tests : the shift key
void INPTurnWheel(int clicks);                                                      // Tests : and the wheel
void INPType(const char *text);
bool INPIsTyping(void);                                                             // Characters still to send                                                     // Tests : type text                                                               // Read the mouse and keyboard, post words
