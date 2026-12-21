// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      app.h
//      Purpose :   The application's own parts : the test script, BitBlt tests, the menu.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

bool SCRIPTOpen(const char *name);                                                  // script.c : -script (the PC)
bool SCRIPTUpdate(void);
void BBTest(int n);                                                                 // bbtest.c : -bbtest

#define MENU_CLOSED     (0)                                                         // menu.c : the system menu
#define MENU_OPEN       (1)
#define MENU_RESET      (2)
#define MENU_CHOOSE     (3)

int MENUUpdate(void);
void MENUKey(uint8_t key);
void MENUSetImage(const char *name);
const char *MENUChosen(void);
