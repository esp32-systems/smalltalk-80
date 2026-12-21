// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interp_local.h
//      Purpose :   The interpreter's registers and helpers, shared by its source files.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      Names follow the Blue Book's Part Four (chapters 28, 29), so the code can be checked
//      against it. stackPointer is the field index of the stack top in the active context
//      (as the book's register), instructionPointer the zero-based byte index of the next
//      bytecode in the method.
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdlib.h>
#include <string.h>
#include "stpc.h"

//
//      Field indices (vm.md)
//
#define SUPERCLASS_INDEX            (0)                                             // Class
#define MESSAGE_DICTIONARY_INDEX    (1)
#define INSTANCE_SPECIFICATION_INDEX (2)
#define METHOD_ARRAY_INDEX          (1)                                             // MethodDictionary
#define SELECTOR_START              (2)
#define VALUE_INDEX                 (1)                                             // Association
#define SENDER_INDEX                (0)                                             // MethodContext
#define INSTRUCTION_POINTER_INDEX   (1)
#define STACK_POINTER_INDEX         (2)
#define METHOD_INDEX                (3)
#define RECEIVER_INDEX              (5)
#define TEMP_FRAME_START            (6)
#define CALLER_INDEX                (0)                                             // BlockContext
#define BLOCK_ARGUMENT_COUNT_INDEX  (3)
#define INITIAL_IP_INDEX            (4)
#define HOME_INDEX                  (5)
#define MESSAGE_SELECTOR_INDEX      (0)                                             // Message
#define MESSAGE_ARGUMENTS_INDEX     (1)
#define MESSAGE_SIZE                (2)
#define PROCESS_LISTS_INDEX         (0)                                             // ProcessorScheduler
#define ACTIVE_PROCESS_INDEX        (1)
#define FIRST_LINK_INDEX            (0)                                             // LinkedList
#define LAST_LINK_INDEX             (1)
#define EXCESS_SIGNALS_INDEX        (2)                                             // Semaphore
#define NEXT_LINK_INDEX             (0)                                             // Link
#define SUSPENDED_CONTEXT_INDEX     (1)                                             // Process
#define PRIORITY_INDEX              (2)
#define MY_LIST_INDEX               (3)
#define CHARACTER_VALUE_INDEX       (0)                                             // Character
#define X_INDEX                     (0)                                             // Point
#define Y_INDEX                     (1)
#define STREAM_ARRAY_INDEX          (0)                                             // ReadStream / WriteStream
#define STREAM_INDEX_INDEX          (1)
#define STREAM_READ_LIMIT_INDEX     (2)
#define STREAM_WRITE_LIMIT_INDEX    (3)

//
//      Registers
//
extern OOP activeContext,homeContext,method,receiver;
extern int instructionPointer,stackPointer;
extern OOP messageSelector,newMethod;
extern int argumentCount,primitiveIndex;
extern bool success;
extern int currentBytecode;
extern int stopReason;
extern uint32_t cycleCount;

//
//      The stack of the active context
//
static inline void push(OOP v)              { OMStorePointer(activeContext,++stackPointer,v); }
static inline OOP popStack(void)            { return OMFetchPointer(activeContext,stackPointer--); }
static inline OOP stackTop(void)            { return OMFetchPointer(activeContext,stackPointer); }
static inline OOP stackValue(int n)         { return OMFetchPointer(activeContext,stackPointer - n); }
static inline void pop(int n)               { stackPointer -= n; }
static inline void unPop(int n)             { stackPointer += n; }
static inline void primitiveFail(void)      { success = false; }

//
//      Method headers (vm.md : bits numbered from the top, as the book)
//
static inline OOP headerOf(OOP m)            { return OMFetchPointer(m,0); }
static inline int literalCountOf(OOP m)      { return (headerOf(m) >> 1) & 63; }
static inline int flagValueOf(OOP m)         { return (headerOf(m) >> 13) & 7; }
static inline int temporaryCountOf(OOP m)    { return (headerOf(m) >> 8) & 31; }
static inline int fieldIndexOf(OOP m)        { return (headerOf(m) >> 8) & 31; }
static inline int largeContextFlagOf(OOP m)  { return (headerOf(m) >> 7) & 1; }
static inline OOP literalOfMethod(int i,OOP m) { return OMFetchPointer(m,1 + i); }
static inline OOP headerExtensionOf(OOP m)   { return literalOfMethod(literalCountOf(m) - 2,m); }

//
//      Classes
//
static inline int instanceSpecificationOf(OOP c) { return OMFetchPointer(c,INSTANCE_SPECIFICATION_INDEX) >> 1; }
static inline bool isPointers(OOP c)         { return (instanceSpecificationOf(c) & 0x4000) != 0; }
static inline bool isWords(OOP c)            { return (instanceSpecificationOf(c) & 0x2000) != 0; }
static inline bool isIndexable(OOP c)        { return (instanceSpecificationOf(c) & 0x1000) != 0; }
static inline int fixedFieldsOf(OOP c)       { return instanceSpecificationOf(c) & 0x7FF; }
static inline OOP superclassOf(OOP c)        { return OMFetchPointer(c,SUPERCLASS_INDEX); }

//
//      Integers in fields
//
static inline int fetchInteger(int i,OOP p) {
    OOP v = OMFetchPointer(p,i);
    if (!OMIsInteger(v)) { success = false;return 0; }
    return OMIntegerValue(v);
}
static inline void storeInteger(int i,OOP p,int v) {
    if (OMIsIntegerValue(v)) OMStorePointer(p,i,OMIntegerObject(v)); else success = false;
}
static inline int popInteger(void) {
    OOP v = popStack();
    if (!OMIsInteger(v)) { success = false;return 0; }
    return OMIntegerValue(v);
}

//
//      x @ y (bytecode 187, primitive 18). The Blue Book's primitiveMakePoint as Xerox ran it
//      tests isIntegerValue: on the two OOPs, not their values : so it succeeds only when
//      both are SmallIntegers from 0 to 8191, and otherwise Number>>@'s Smalltalk code makes
//      the same Point. The Xerox traces show this (cycle 1680 : 16383 @ 16383 fails), so it
//      is copied, to keep the traces comparable.
//
static inline bool makePointAllowed(OOP x,OOP y) {
    return OMIsInteger(x) && OMIsInteger(y) && x <= 16383 && y <= 16383;
}

//
//      Shared routines
//
OOP instantiateClass(OOP classOop,int fields,uint8_t flags);                       // Allocate, or stop the VM
OOP instantiateBytes(OOP classOop,int bytes);
void sendSelector(OOP selector,int count);
void executeNewMethod(void);
void lookupMethodInClass(OOP classOop);
void newActiveContext(OOP context);
void storeContextRegisters(void);
void fetchContextRegisters(void);
int argumentCountOf(OOP m);
int primitiveIndexOf(OOP m);
OOP activeProcess(void);
void synchronousSignal(OOP semaphore);
void resumeProcess(OOP process);
void suspendActive(void);
void addLastLinkToList(OOP link,OOP list);
OOP positive16BitIntegerFor(int value);
int positive16BitValueOf(OOP p);
OOP newFloat(float f);
void dispatchPrimitives(void);
bool filePrimitive(int index);                                                      // files.c
void VMError(char *message);

void TRCSend(OOP rcvr,OOP selector,int count);                                     // Trace (trace.c)
void TRCPrimitive(int index);
void TRCReturn(bool fromBlock,OOP value);
extern uint32_t traceCycles;
extern bool traceBytecodes;
void TRCBytecode(int bytecode);
void describe(OOP p,char *buffer,int size);
void exposeContext(OOP c);                                                          // It may be referred to : not reused                                          // As the traces (trace.c)
