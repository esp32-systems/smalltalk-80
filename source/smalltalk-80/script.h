// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      script.h
//      Purpose :   Driving the image for tests : -script and -bbtest.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdbool.h>

bool SCRIPTOpen(const char *name);                                                  // script.c (the PC)
bool SCRIPTUpdate(void);                                                            // false when it has finished
void BBTest(int n);                                                                 // bbtest.c : BitBlt cases, printed
