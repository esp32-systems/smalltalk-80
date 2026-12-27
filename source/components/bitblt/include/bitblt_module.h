// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bitblt_module.h
//      Purpose :   BitBlt (Blue Book chapter 18) : primitive 96, copyBits.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

bool BBCopyBits(uint16_t bitBlt);                                                   // false : the primitive fails
extern uint32_t bbScreenWrites;                                                     // copyBits to the screen so far
extern int bbDirtyX1,bbDirtyY1,bbDirtyX2,bbDirtyY2;                                 // Screen area changed (x2 < x1 : none)
