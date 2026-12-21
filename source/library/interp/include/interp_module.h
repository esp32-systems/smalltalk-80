// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interp_module.h
//      Purpose :   Smalltalk-80 interpreter : bytecodes, sends, contexts, processes,
//                  primitives (documents/vm.md, documents/primitives.md).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INTInitialise(void);                                                           // Start from the loaded image's active process
int INTRun(uint32_t bytecodes);                                                     // Run : 0 ok, else stopped (INT_STOP_...)
void INTSetTrace(uint32_t cycles,bool bytecodes);                                   // Trace sends/primitives/returns (trace 3), bytecodes (2)
uint32_t INTCycles(void);                                                           // Bytecodes run so far
uint32_t INTSecondsSince1901(void);                                                  // Seconds clock (local time)
uint32_t INTMilliseconds(void);
void INTSetLocalTimeZone(void);
void INTSetImageName(const char *name);
int INTDebugContexts(char *buffer,int size);                                        // Debugger : the context chain
int INTDebugProcesses(char *buffer,int size);                                       // Debugger : the processes
const char *INTStartImage(const char *defaultName);
void INTSetStartImage(const char *name);                                            // Start from this one next time
bool INTSnapshot(const char *name);
bool INTRequestSave(const char *prefix);
extern uint64_t intCollectMicros;
extern uint32_t intContextsReused;                                                  // Sends that reused a context                                                   // Time spent collecting                                            // Ask the image to save itself                                                 // Save the image now                                 // The last snapshot, or the default                                             // Where snapshots are written
int INTActivePriority(void);                                                        // The active process's priority                                                     // The image shows local time                                                     // Millisecond clock
int INTInputWordsWaiting(void);
uint32_t INTTimerDue(void);                                                         // ms until the timer is due
extern uint32_t intMousePolls;                                                      // mousePoint calls so far                                                     // Input words not yet read
void INTCollectGarbage(void);                                                       // Collect now (between bytecodes)
uint32_t INTCollections(void);                                                      // Collections so far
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
