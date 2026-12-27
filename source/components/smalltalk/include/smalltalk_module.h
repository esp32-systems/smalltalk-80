// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      smalltalk_module.h
//      Purpose :   The Smalltalk-80 machine : an image, running it, and looking inside it.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define ST_ORIGINAL     "VirtualImage"                                              // Xerox's image : never written over
#define ST_SAVED        "snapshot.im"                                               // Where it is saved instead

//
//      The machine (machine.c)
//
typedef struct {
    uint64_t bytecodes;                                                             // Since the image started
    uint64_t busy;                                                                  // Microseconds it wasn't waiting for something to do
    uint32_t frames,drawn;
} STSTATISTICS;

bool STLoad(const char *name);                                                      // Load an image, and start it. STError() says why not
void STStop(void);                                                                  // Forget it
bool STIsLoaded(void);
const char *STImageName(void);                                                      // "" if there is none
const char *STError(void);                                                          // Why it stopped, or wouldn't load. "" if it's all right
bool STHasQuit(void);                                                               // The image said so
bool STUpdate(void);                                                                // Run it for a while. true if a frame was finished
void STPause(bool on);
bool STIsPaused(void);
void STRunFrames(uint32_t frames);                                                  // Then pause
uint32_t STFramesLeft(void);
void STSetSpeed(int n);                                                             // 0 : flat out, by a clock of its own
int STGetSpeed(void);
void STDrawAll(void);                                                               // Draw all of the display again, now
bool STSave(void);                                                                  // Ask the image to save itself. STError() isn't changed
bool STCanSave(void);                                                               // false : HostFiles.st isn't in it
STSTATISTICS *STGetStatistics(void);

typedef struct {
    uint32_t used,room;                                                             // Words
    uint32_t objects,mostObjects;
    uint32_t collections;
    uint64_t collectTime;                                                           // Microseconds
} STMEMORY;
void STGetMemory(STMEMORY *m);

//
//      For the debugger and control : what is running, and objects, as text. A context or an object is an OOP.
//
void STStep(int count);                                                             // This many bytecodes
void STStepOver(void);                                                              // Until this method, or what called it, is back
void STSetBreak(uint32_t method,int offset,bool on);                                // At a bytecode of a method
bool STIsBreak(uint32_t method,int offset);
void STClearBreaks(void);
bool STCheck(char *text,int size);                                                  // Look through all of memory for anything wrong
void STCollect(void);

//
//      (These are the interpreter's : interp/src/inspect.c)
//
int STGetFrames(uint32_t *contexts,int max);                                        // The contexts, the running one first
int STGetProcesses(uint32_t *processes,int max);                                    // The running one, then those that are ready
void STDescribeProcess(uint32_t process,char *text,int size);
void STDescribeContext(uint32_t context,char *text,int size);                       // Its class and method
uint32_t STContextMethod(uint32_t context);
int STContextPC(uint32_t context);                                                  // The offset of the bytecode it is at
int STContextStack(uint32_t context,uint32_t *values,int max);                      // Its temporaries and stack
uint32_t STContextReceiver(uint32_t context);
int STDisassemble(uint32_t context,int from,char *text,int size);                   // The bytecode at from, or -1 for the first. Gives the next's
int STDisassembleAt(void);                                                          // Where that was. 0 is past the end
void STDescribe(uint32_t oop,char *text,int size);                                  // Any object, shortly
int STFieldCount(uint32_t oop);
uint32_t STField(uint32_t oop,int n);
bool STIsObject(uint32_t oop);
uint32_t STAddress(uint32_t oop);                                                   // Where an object is, in words
uint8_t STPeek(uint32_t address);                                                   // The object memory, by bytes, as the image has them
void STPoke(uint32_t address,uint8_t d);
