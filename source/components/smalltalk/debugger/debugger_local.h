// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger_local.h
//      Purpose :   The debugger, what its files share.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#define MAX_FRAMES      (200)                                                       // Contexts, the newest first
#define MAX_STACK       (100)

typedef struct _DebuggerState {
    bool stopped,showing;
    uint32_t frames[MAX_FRAMES];
    int frameCount,frame;                                                           // How many, and the one that is looked at
    int code;                                                                       // The bytecode chosen (its offset), for F9
    uint32_t object;                                                                // What is shown of an object, and which field is chosen
    int field;
    int stackAt;                                                                    // Which of the stack that is, -1 for the receiver
    bool isMemory;                                                                  // Memory, not an object
    uint32_t address;
} DEBUGGERSTATE;

extern DEBUGGERSTATE dbg;

//
//      The screen : a grid of characters, drawn by view.c, shown by platform.c.
//
#define GRID_WIDTH      (104)                                                       // With a blank column each side.
#define GRID_HEIGHT     (30)                                                        // 28, and a blank row above and below.
#define CELL_WIDTH      (6)                                                         // Character cell, in font pixels (5 x 7 font)
#define CELL_HEIGHT     (8)

#define DBG_BACKGROUND  (0)                                                         // Colours (indices into dbgColours[])
#define DBG_ADDRESS     (1)
#define DBG_DATA        (2)
#define DBG_HIGHLIGHT   (3)
#define DBG_BREAKPOINT  (4)
#define DBG_BLACK       (5)
#define DBG_COLOURS     (6)

typedef struct _DebuggerCell {
    uint8_t character;                                                              // $20-$7F
    uint8_t colours;                                                                // Foreground << 4 | background
} DBGCELL;

extern DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];
extern const uint16_t dbgColours[DBG_COLOURS];                                      // 0xRGB, 4 bits each.

#define CODE_LINES      (13)
void DBGDrawScreen(void);                                                           // Fill the grid.
int DBGNextCode(uint32_t context,int from,int by);                                  // The bytecode after (1) or before (-1) that

//
//      The platform (platform.c).
//
void DBGPlatformStart(void);
void DBGPlatformShow(void);                                                         // Show the grid, or take it off.
