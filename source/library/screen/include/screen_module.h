// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen_module.h
//      Purpose :   Showing the Smalltalk screen (the last beDisplay) and its cursor on the
//                  board's display (hardware.md, Display and Cursor).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void SCRUpdate(void);                                                               // Draw what has changed, and the cursor
void SCRRedrawAll(void);
void SCRWaitIdle(void);
extern volatile uint32_t scrJobsPosted,scrJobsDone;                                                             // Wait until the screen task has finished                                                            // Draw it all at the next update
void SCRScreenPosition(int *x,int *y,int *w,int *h);                                // Where it is on the display
