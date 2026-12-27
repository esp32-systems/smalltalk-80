// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interp_module.h
//      Purpose :   Smalltalk-80 interpreter : bytecodes, sends, contexts, processes,
//                  primitives (documents/development/vm.md, primitives.md).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INTInitialise(void);                                                           // Start from the loaded image's active process
bool INTIsStartable(void);                                                          // Has what was loaded got one ?
int INTRun(uint32_t bytecodes);                                                     // Run : 0 ok, else stopped (INT_STOP_...)
int INTRunUntil(uint32_t bytecodes,bool (*isStop)(uint16_t context,uint16_t method,int offset),bool *hit);
const char *INTError(void);                                                         // What went wrong, after INT_STOP_ERROR
void INTSetTrace(uint32_t cycles,bool bytecodes);                                   // Trace sends/primitives/returns (trace 3), bytecodes (2)
uint32_t INTCycles(void);                                                           // Bytecodes run so far
extern uint32_t intContextsReused;                                                  // Sends that used a context again

uint32_t INTSecondsSince1901(void);                                                 // Seconds clock (local time)
uint64_t INTMicroseconds(void);                                                     // The machine's clock
uint32_t INTMilliseconds(void);
void INTSetOwnClock(bool own);                                                      // At speed 0 : it goes on only by the next
void INTAdvanceClock(uint32_t us);
void INTSetLocalTimeZone(void);                                                     // The image shows local time

void INTSetImageName(const char *name);                                             // The image : its directory is where files are
const char *INTSavedName(void);                                                     // Once after each save : the file it is in, or NULL
bool INTSnapshot(const char *name);                                                 // Save the image now, in that directory
bool INTCanSave(void);                                                              // Is HostFiles.st in it ?
bool INTRequestSave(const char *prefix);                                            // Ask the image to save itself, as prefix.im

uint32_t INTTimerDue(void);                                                         // ms until the timer is due
extern uint32_t intMousePolls;                                                      // mousePoint calls so far
int INTInputWordsWaiting(void);                                                     // Input words not yet read
void INTCollectGarbage(void);                                                       // Collect now (between bytecodes)
uint32_t INTCollections(void);                                                      // Collections so far
extern uint64_t intCollectMicros;                                                   // Time spent on them
extern bool intCheckAfterCollect;                                                   // Integrity check after each collection

void INTAsynchronousSignal(uint16_t semaphore);                                     // Signal a Semaphore before the next bytecode
void INTPostInputWord(uint16_t word);                                               // Queue an input word, signal the input semaphore
void INTCheckTimer(void);                                                           // Signal the timer semaphore if it is due
void INTCheckLowSpace(void);                                                        // Signal the low space semaphore if needed

#define INT_STOP_NONE       (0)
#define INT_STOP_ERROR      (1)                                                     // The VM found something impossible
#define INT_STOP_QUIT       (2)                                                     // quitPrimitive
#define INT_STOP_DEBUGGER   (3)                                                     // exitToDebugger

//
//      What the image's I/O primitives (90-105) use : set by the interpreter, read by the
//      display and input code (stages 6, 7).
//
extern uint16_t intDisplayOop;                                                      // Last beDisplay (0 : none)
extern uint16_t intCursorOop;                                                       // Last beCursor (0 : none)
extern uint16_t intInputSemaphore;                                                  // primInputSemaphore: (0 : none)
extern int intSampleInterval;                                                       // primSampleInterval:
extern bool intCursorLinked;                                                        // cursorLink:
extern int intCursorX,intCursorY;                                                   // Cursor location
extern int intMouseX,intMouseY;                                                     // Mouse location
