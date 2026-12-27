// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control_module.h
//      Purpose :   Control of Smalltalk-80 from the PC, over the serial link, interface.
//      Date :      11th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "common_module.h"

void CTLUpdate(void);                                                               // Do any commands that have come.
const char *CTLStartWanted(void);                                                   // START came : a file's name, or "" for the same one again. Or NULL
