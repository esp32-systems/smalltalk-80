// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_debugger.h
//      Purpose :   The debugger under Smalltalk's own, interface.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

void DBGStartStopped(void);                                                         // Start in the debugger (-debug)
void DBGUpdate(void);                                                               // Its keys, and its screen. Call it all the time
void DBGStop(void);                                                                 // Stop, and show it
void DBGRun(void);                                                                  // Go on, if it is stopped
bool DBGIsShowing(void);                                                            // The debugger's screen is on the display.
void DBGKeyPressed(uint8_t code);                                                   // For every key, as it goes down, that isn't the menu's
bool DBGIsStopped(void);
