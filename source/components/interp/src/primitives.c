// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      primitives.c
//      Purpose :   Smalltalk-80 primitives (documents/development/primitives.md). Written from the Blue
//                  Book, chapter 29, and its errata (vm.md). A primitive that fails leaves
//                  the stack as it found it and clears success.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <math.h>
#include "interp_local.h"

OOP intDisplayOop = 0,intCursorOop = 0,intInputSemaphore = 0;
int intSampleInterval = 0;
uint32_t intMousePolls = 0;                                                         // mousePoint calls (idle detection)
bool intCursorLinked = true;
int intCursorX = 0,intCursorY = 0,intMouseX = 0,intMouseY = 0;

static OOP lowSpaceSemaphore = 0;                                                   // signal:atOopsLeft:wordsLeft:
static int lowSpaceOops = 0;
static uint32_t lowSpaceWords = 0;
static OOP timerSemaphore = 0;                                                      // signal:atMilliseconds:
static uint32_t timerTime = 0;

void flushMethodCache(void);

// *******************************************************************************************
//
//                                    Helpers
//
// *******************************************************************************************

/**
 * @brief      A non-negative integer as a SmallInteger, or a LargePositiveInteger of as
 *             few bytes as it needs (least significant first).
 */
OOP positive32BitIntegerFor(uint32_t value) {
    if (value <= 16383) return OMIntegerObject(value);
    int bytes = (value > 0xFFFFFF) ? 4 : (value > 0xFFFF) ? 3 : 2;
    OOP r = instantiateBytes(OOP_CLASS_LARGEPOSITIVEINTEGER,bytes);
    for (int i = 0;i < bytes;i++) OMStoreByte(r,i,(value >> (i * 8)) & 0xFF);
    return r;
}

OOP positive16BitIntegerFor(int value) {
    if (value < 0) { primitiveFail();return OOP_NIL; }
    return positive32BitIntegerFor(value);
}

/**
 * @return     A SmallInteger's value, or a 2-byte LargePositiveInteger's ; else fails.
 */
int positive16BitValueOf(OOP p) {
    if (OMIsInteger(p)) return OMIntegerValue(p);
    if (OMClassOf(p) != OOP_CLASS_LARGEPOSITIVEINTEGER || OMByteLength(p) != 2) { primitiveFail();return 0; }
    return OMFetchByte(p,0) | (OMFetchByte(p,1) << 8);
}

/**
 * @return     The number of fields of an object, by its class : words, or bytes.
 */
static int lengthOf(OOP array) {
    return isWords(OMClassOf(array)) ? (int)OMWordLength(array) : (int)OMByteLength(array);
}

static void checkIndexableBounds(int index,OOP array) {
    if (OMIsInteger(array)) { primitiveFail();return; }
    if (index < 1 || index + fixedFieldsOf(OMClassOf(array)) > lengthOf(array)) primitiveFail();
}

/**
 * @brief      Field index (one-based, fixed fields included) of an object, by its class.
 */
static OOP subscript(OOP array,int index) {
    OOP c = OMClassOf(array);
    if (isWords(c)) {
        if (isPointers(c)) return OMFetchPointer(array,index - 1);
        return positive16BitIntegerFor(OMFetchWord(array,index - 1));
    }
    return OMIntegerObject(OMFetchByte(array,index - 1));
}

static void subscriptStoring(OOP array,int index,OOP value) {
    OOP c = OMClassOf(array);
    if (isWords(c)) {
        if (isPointers(c)) { OMStorePointer(array,index - 1,value);return; }
        int v = positive16BitValueOf(value);
        if (success && v >= 0 && v <= 0xFFFF) OMStoreWord(array,index - 1,v); else primitiveFail();
        return;
    }
    if (!OMIsInteger(value) || OMIntegerValue(value) < 0 || OMIntegerValue(value) > 255) { primitiveFail();return; }
    OMStoreByte(array,index - 1,OMIntegerValue(value));
}

/**
 * @brief      Floats : IEEE single, high word first (vm.md).
 */
OOP newFloat(float f) {
    union { float f;uint32_t u; } v = { .f = f };
    OOP r = instantiateClass(OOP_CLASS_FLOAT,2,0);
    OMStoreWord(r,0,v.u >> 16);OMStoreWord(r,1,v.u & 0xFFFF);
    return r;
}

static float floatValueOf(OOP p) {
    if (OMIsInteger(p) || OMClassOf(p) != OOP_CLASS_FLOAT) { primitiveFail();return 0; }
    union { float f;uint32_t u; } v = { .u = ((uint32_t)OMFetchWord(p,0) << 16) | OMFetchWord(p,1) };
    return v.f;
}

static float popFloat(void) { return floatValueOf(popStack()); }

// *******************************************************************************************
//
//                              Arithmetic (1-18, 40-54)
//
// *******************************************************************************************

static int floorDiv(int x,int y) { int q = x / y;if ((x % y != 0) && ((x < 0) != (y < 0))) q--;return q; }
static int floorMod(int x,int y) { int m = x % y;if (m != 0 && ((m < 0) != (y < 0))) m += y;return m; }

static void integerPrimitive(void) {
    if (primitiveIndex == 18 && !makePointAllowed(stackValue(1),stackValue(0))) { primitiveFail();return; }
    int y = popInteger(),x = popInteger(),v = 0;
    OOP result = 0;
    if (success) {
        switch (primitiveIndex) {
            case 1: v = x + y;break;
            case 2: v = x - y;break;
            case 3: result = x < y ? OOP_TRUE : OOP_FALSE;break;
            case 4: result = x > y ? OOP_TRUE : OOP_FALSE;break;
            case 5: result = x <= y ? OOP_TRUE : OOP_FALSE;break;
            case 6: result = x >= y ? OOP_TRUE : OOP_FALSE;break;
            case 7: result = x == y ? OOP_TRUE : OOP_FALSE;break;
            case 8: result = x != y ? OOP_TRUE : OOP_FALSE;break;
            case 9: v = x * y;break;
            case 10: if (y == 0 || x % y != 0) primitiveFail(); else v = x / y;break;
            case 11: if (y == 0) primitiveFail(); else v = floorMod(x,y);break;
            case 12: if (y == 0) primitiveFail(); else v = floorDiv(x,y);break;
            case 13: if (y == 0) primitiveFail(); else v = x / y;break;               // quo: truncates
            case 14: v = x & y;break;
            case 15: v = x | y;break;
            case 16: v = x ^ y;break;
            case 17:
                if (y >= 0) { if (y > 15 || ((x << y) >> y) != x) primitiveFail(); else v = x << y; }
                else v = (y < -15) ? (x < 0 ? -1 : 0) : (x >> -y);
                break;
            case 18: {                                                              // @ (Blue Book error : store the OOPs)
                OOP p = instantiateClass(OOP_CLASS_POINT,2,OM_FLAG_POINTERS);
                OMStorePointer(p,X_INDEX,OMIntegerObject(x));OMStorePointer(p,Y_INDEX,OMIntegerObject(y));
                result = p;break;
            }
            default: primitiveFail();
        }
    }
    if (success && result == 0) {
        if (OMIsIntegerValue(v)) result = OMIntegerObject(v); else primitiveFail();
    }
    if (success) push(result); else unPop(2);
}

static void floatPrimitive(void) {
    if (primitiveIndex == 40) {                                                     // SmallInteger asFloat
        int x = popInteger();
        if (success) push(newFloat((float)x)); else unPop(1);
        return;
    }
    if (primitiveIndex >= 51 && primitiveIndex <= 53) {                             // Unary
        float x = popFloat();
        if (success) {
            if (primitiveIndex == 51) {                                             // truncated
                if (x >= -16384.0f && x < 16384.0f) { push(OMIntegerObject((int)x));return; }
                primitiveFail();
            } else if (primitiveIndex == 52) {                                      // fractionPart
                push(newFloat(x - truncf(x)));return;
            } else {                                                                // exponent
                int e;
                frexpf(x,&e);
                push(OMIntegerObject(x == 0.0f ? 0 : e - 1));return;
            }
        }
        unPop(1);return;
    }
    if (primitiveIndex == 54) {                                                     // timesTwoPower:
        int n = popInteger();
        float x = popFloat();
        if (success) push(newFloat(ldexpf(x,n))); else unPop(2);
        return;
    }
    float y = popFloat(),x = popFloat(),v = 0;
    OOP result = 0;
    if (success) {
        switch (primitiveIndex) {
            case 41: v = x + y;break;
            case 42: v = x - y;break;
            case 43: result = x < y ? OOP_TRUE : OOP_FALSE;break;
            case 44: result = x > y ? OOP_TRUE : OOP_FALSE;break;
            case 45: result = x <= y ? OOP_TRUE : OOP_FALSE;break;
            case 46: result = x >= y ? OOP_TRUE : OOP_FALSE;break;
            case 47: result = x == y ? OOP_TRUE : OOP_FALSE;break;
            case 48: result = x != y ? OOP_TRUE : OOP_FALSE;break;
            case 49: v = x * y;break;
            case 50: if (y == 0.0f) primitiveFail(); else v = x / y;break;
            default: primitiveFail();
        }
    }
    if (success) push(result != 0 ? result : newFloat(v)); else unPop(2);
}

// *******************************************************************************************
//
//                        Subscripts and streams (60-67)
//
// *******************************************************************************************

static void primitiveAt(void) {
    int index = positive16BitValueOf(popStack());
    OOP array = popStack();
    OOP result = OOP_NIL;
    if (success) checkIndexableBounds(index,array);
    if (success) result = subscript(array,index + fixedFieldsOf(OMClassOf(array)));
    if (success) push(result); else unPop(2);
}

static void primitiveAtPut(void) {
    OOP value = popStack();
    int index = positive16BitValueOf(popStack());
    OOP array = popStack();
    if (success) checkIndexableBounds(index,array);
    if (success) subscriptStoring(array,index + fixedFieldsOf(OMClassOf(array)),value);
    if (success) push(value); else unPop(3);
}

static void primitiveSize(void) {
    OOP array = popStack();
    OOP length = OMIsInteger(array) ? (primitiveFail(),OOP_NIL) :
                    positive16BitIntegerFor(lengthOf(array) - fixedFieldsOf(OMClassOf(array)));
    if (success) push(length); else unPop(1);
}

static void primitiveStringAt(void) {
    int index = positive16BitValueOf(popStack());
    OOP array = popStack();
    OOP character = OOP_NIL;
    if (success) checkIndexableBounds(index,array);
    if (success && isWords(OMClassOf(array))) primitiveFail();                      // Bytes only
    if (success) character = OMFetchPointer(OOP_CHARACTER_TABLE,OMFetchByte(array,index - 1));
    if (success) push(character); else unPop(2);
}

static void primitiveStringAtPut(void) {
    OOP character = popStack();
    int index = positive16BitValueOf(popStack());
    OOP array = popStack();
    if (success) checkIndexableBounds(index,array);
    if (success && (isWords(OMClassOf(array)) || OMClassOf(character) != OOP_CLASS_CHARACTER)) primitiveFail();
    if (success) subscriptStoring(array,index,OMFetchPointer(character,CHARACTER_VALUE_INDEX));
    if (success) push(character); else unPop(3);
}

static void primitiveNext(void) {
    OOP stream = popStack();
    OOP array = OMFetchPointer(stream,STREAM_ARRAY_INDEX);
    OOP arrayClass = OMClassOf(array);
    int index = fetchInteger(STREAM_INDEX_INDEX,stream);
    int limit = fetchInteger(STREAM_READ_LIMIT_INDEX,stream);
    OOP result = OOP_NIL;
    if (success && index >= limit) primitiveFail();
    if (success && arrayClass != OOP_CLASS_ARRAY && arrayClass != OOP_CLASS_STRING) primitiveFail();
    if (success) checkIndexableBounds(index + 1,array);
    if (success) {
        index++;
        result = subscript(array,index);
        if (arrayClass == OOP_CLASS_STRING) result = OMFetchPointer(OOP_CHARACTER_TABLE,OMIntegerValue(result));
    }
    if (success) storeInteger(STREAM_INDEX_INDEX,stream,index);
    if (success) push(result); else unPop(1);
}

static void primitiveNextPut(void) {
    OOP value = popStack();
    OOP stream = popStack();
    OOP array = OMFetchPointer(stream,STREAM_ARRAY_INDEX);
    OOP arrayClass = OMClassOf(array);
    int index = fetchInteger(STREAM_INDEX_INDEX,stream);
    int limit = fetchInteger(STREAM_WRITE_LIMIT_INDEX,stream);
    if (success && index >= limit) primitiveFail();
    if (success && arrayClass != OOP_CLASS_ARRAY && arrayClass != OOP_CLASS_STRING) primitiveFail();
    if (success) checkIndexableBounds(index + 1,array);
    if (success && arrayClass == OOP_CLASS_STRING && OMClassOf(value) != OOP_CLASS_CHARACTER) primitiveFail();
    if (success) {
        index++;
        subscriptStoring(array,index,arrayClass == OOP_CLASS_ARRAY ? value : OMFetchPointer(value,CHARACTER_VALUE_INDEX));
    }
    if (success) storeInteger(STREAM_INDEX_INDEX,stream,index);
    if (success) push(value); else unPop(2);
}

static void primitiveAtEnd(void) {                                                  // (errata : no index >= length test needed)
    OOP stream = popStack();
    OOP array = OMFetchPointer(stream,STREAM_ARRAY_INDEX);
    OOP arrayClass = OMClassOf(array);
    int index = fetchInteger(STREAM_INDEX_INDEX,stream);
    int limit = fetchInteger(STREAM_READ_LIMIT_INDEX,stream);
    if (success && arrayClass != OOP_CLASS_ARRAY && arrayClass != OOP_CLASS_STRING) primitiveFail();
    if (success) push((index >= limit || index >= lengthOf(array)) ? OOP_TRUE : OOP_FALSE); else unPop(1);
}

// *******************************************************************************************
//
//                            Storage management (68-79)
//
// *******************************************************************************************

static int objectPointerCountOf(OOP m) { return literalCountOf(m) + 1; }

static void storagePrimitive(void) {
    switch (primitiveIndex) {
        case 68: {                                                                  // objectAt:
            int index = popInteger();
            OOP r = popStack();
            if (success && (index < 1 || index > objectPointerCountOf(r))) primitiveFail();
            if (success) push(OMFetchPointer(r,index - 1)); else unPop(2);
            return;
        }
        case 69: {                                                                  // objectAt:put:
            OOP value = popStack();
            int index = popInteger();
            OOP r = popStack();
            if (success && (index < 1 || index > objectPointerCountOf(r))) primitiveFail();
            if (success) { OMStorePointer(r,index - 1,value);push(value); } else unPop(3);
            return;
        }
        case 70: {                                                                  // new
            OOP c = popStack();
            if (isIndexable(c)) { primitiveFail();unPop(1);return; }
            push(instantiateClass(c,fixedFieldsOf(c),isPointers(c) ? OM_FLAG_POINTERS : 0));
            return;
        }
        case 71: {                                                                  // new:
            int size = positive16BitValueOf(popStack());
            OOP c = popStack();
            if (success && !isIndexable(c)) primitiveFail();
            if (!success) { unPop(2);return; }
            size += fixedFieldsOf(c);
            if (isPointers(c)) push(instantiateClass(c,size,OM_FLAG_POINTERS));
            else if (isWords(c)) push(instantiateClass(c,size,0));
            else push(instantiateBytes(c,size));
            return;
        }
        case 72: {                                                                  // become:
            OOP other = popStack(),r = popStack();
            if (OMIsInteger(other) || OMIsInteger(r)) { primitiveFail();unPop(2);return; }
            OMSwapPointers(r,other);
            flushMethodCache();
            push(r);
            return;
        }
        case 73: {                                                                  // instVarAt:
            int index = popInteger();
            OOP r = popStack();
            OOP value = OOP_NIL;
            if (success && (OMIsInteger(r) || index < 1 || index > lengthOf(r))) primitiveFail();
            if (success) value = subscript(r,index);
            if (success) push(value); else unPop(2);
            return;
        }
        case 74: {                                                                  // instVarAt:put:
            OOP value = popStack();
            int index = popInteger();
            OOP r = popStack();
            if (success && (OMIsInteger(r) || index < 1 || index > lengthOf(r))) primitiveFail();
            if (success) subscriptStoring(r,index,value);
            if (success) push(value); else unPop(3);
            return;
        }
        case 75: {                                                                  // asOop
            OOP r = popStack();
            if (OMIsInteger(r)) { primitiveFail();unPop(1);return; }
            push(r | 1);
            return;
        }
        case 76: {                                                                  // asObject (errata : hasObject: = in use)
            OOP r = popStack();
            OOP p = r & 0xFFFE;
            if (!OMIsInteger(r) || p == 0 || !OMIsValid(p)) { primitiveFail();unPop(1);return; }
            push(p);
            return;
        }
        case 77: {                                                                  // someInstance
            OOP c = popStack();
            OOP i = OMInstanceAfter(0,c);
            if (i == OOP_NIL) { primitiveFail();unPop(1);return; }
            push(i);
            return;
        }
        case 78: {                                                                  // nextInstance
            OOP r = popStack();
            OOP i = OMIsInteger(r) ? OOP_NIL : OMInstanceAfter(r,OMClassOf(r));
            if (i == OOP_NIL) { primitiveFail();unPop(1);return; }
            push(i);
            return;
        }
        case 79: {                                                                  // newMethod:header: (errata : literals nil)
            OOP header = popStack();
            int bytecodeCount = popInteger();
            OOP c = popStack();
            if (!success || !OMIsInteger(header)) { primitiveFail();unPop(3);return; }
            int literals = (header >> 1) & 63;
            OOP m = instantiateBytes(c,(literals + 1) * 2 + bytecodeCount);
            OMStorePointer(m,0,header);
            for (int i = 0;i < literals;i++) OMStorePointer(m,1 + i,OOP_NIL);
            push(m);
            return;
        }
    }
    primitiveFail();
}

// *******************************************************************************************
//
//                                  Control (80-89)
//
// *******************************************************************************************

static void primitiveBlockCopy(void) {
    OOP blockArgumentCount = popStack();
    OOP context = popStack();
    OOP methodContext = OMIsInteger(OMFetchPointer(context,METHOD_INDEX)) ? OMFetchPointer(context,HOME_INDEX) : context;
    int contextSize = OMWordLength(methodContext);
    OOP newContext = instantiateClass(OOP_CLASS_BLOCKCONTEXT,contextSize,OM_FLAG_POINTERS);
    OOP initialIP = OMIntegerObject(instructionPointer + 3);
    OMStorePointer(newContext,INITIAL_IP_INDEX,initialIP);
    OMStorePointer(newContext,INSTRUCTION_POINTER_INDEX,initialIP);
    OMStorePointer(newContext,STACK_POINTER_INDEX,OMIntegerObject(0));
    OMStorePointer(newContext,BLOCK_ARGUMENT_COUNT_INDEX,blockArgumentCount);
    OMStorePointer(newContext,HOME_INDEX,methodContext);
    push(newContext);
}

static void startBlock(OOP blockContext,int count) {
    OMStorePointer(blockContext,INSTRUCTION_POINTER_INDEX,OMFetchPointer(blockContext,INITIAL_IP_INDEX));
    OMStorePointer(blockContext,STACK_POINTER_INDEX,OMIntegerObject(count));
    exposeContext(activeContext);                                                   // The block refers to it
    OMStorePointer(blockContext,CALLER_INDEX,activeContext);
    newActiveContext(blockContext);
}

static void primitiveValue(void) {
    OOP blockContext = stackValue(argumentCount);
    if (OMClassOf(blockContext) != OOP_CLASS_BLOCKCONTEXT ||
                argumentCount != fetchInteger(BLOCK_ARGUMENT_COUNT_INDEX,blockContext)) { primitiveFail();return; }
    for (int i = 0;i < argumentCount;i++)
        OMStorePointer(blockContext,TEMP_FRAME_START + i,stackValue(argumentCount - 1 - i));
    pop(argumentCount + 1);
    startBlock(blockContext,argumentCount);
}

static void primitiveValueWithArgs(void) {
    OOP argumentArray = popStack();
    OOP blockContext = popStack();
    if (OMClassOf(argumentArray) != OOP_CLASS_ARRAY || OMClassOf(blockContext) != OOP_CLASS_BLOCKCONTEXT) primitiveFail();
    int n = success ? (int)OMWordLength(argumentArray) : 0;
    if (success && n != fetchInteger(BLOCK_ARGUMENT_COUNT_INDEX,blockContext)) primitiveFail();
    if (!success) { unPop(2);return; }
    for (int i = 0;i < n;i++) OMStorePointer(blockContext,TEMP_FRAME_START + i,OMFetchPointer(argumentArray,i));
    startBlock(blockContext,n);
}

static void primitivePerform(void) {
    OOP performSelector = messageSelector;
    messageSelector = stackValue(argumentCount - 1);
    OOP newReceiver = stackValue(argumentCount);
    lookupMethodInClass(OMClassOf(newReceiver));
    if (argumentCountOf(newMethod) != argumentCount - 1) {
        messageSelector = performSelector;primitiveFail();return;
    }
    int selectorIndex = stackPointer - argumentCount + 1;                          // Close the gap the selector leaves
    for (int i = selectorIndex;i < stackPointer;i++) OMStorePointer(activeContext,i,OMFetchPointer(activeContext,i + 1));
    pop(1);
    argumentCount--;
    if (traceCycles != 0) TRCSend(newReceiver,messageSelector,argumentCount);
    executeNewMethod();
    success = true;
}

static void primitivePerformWithArgs(void) {
    OOP argumentArray = popStack();
    if (OMIsInteger(argumentArray) || OMClassOf(argumentArray) != OOP_CLASS_ARRAY) { primitiveFail();unPop(1);return; }
    int arraySize = OMWordLength(argumentArray);
    if (stackPointer + arraySize >= (int)OMWordLength(activeContext)) { primitiveFail();unPop(1);return; }
    OOP performSelector = messageSelector;
    messageSelector = popStack();
    OOP thisReceiver = stackTop();
    argumentCount = arraySize;
    for (int i = 0;i < arraySize;i++) push(OMFetchPointer(argumentArray,i));
    lookupMethodInClass(OMClassOf(thisReceiver));
    if (argumentCountOf(newMethod) != argumentCount) {
        pop(argumentCount);
        push(messageSelector);push(argumentArray);
        argumentCount = 2;messageSelector = performSelector;
        primitiveFail();
        return;
    }
    if (traceCycles != 0) TRCSend(thisReceiver,messageSelector,argumentCount);
    executeNewMethod();
    success = true;
}

static void controlPrimitive(void) {
    switch (primitiveIndex) {
        case 80: primitiveBlockCopy();return;
        case 81: primitiveValue();return;
        case 82: primitiveValueWithArgs();return;
        case 83: primitivePerform();return;
        case 84: primitivePerformWithArgs();return;
        case 85: synchronousSignal(stackTop());return;                              // signal
        case 86: {                                                                  // wait
            OOP s = stackTop();
            int excess = fetchInteger(EXCESS_SIGNALS_INDEX,s);
            if (!success) return;
            if (excess > 0) storeInteger(EXCESS_SIGNALS_INDEX,s,excess - 1);
            else { addLastLinkToList(activeProcess(),s);suspendActive(); }
            return;
        }
        case 87: resumeProcess(stackTop());return;                                  // resume
        case 88:                                                                    // suspend
            if (stackTop() != activeProcess()) { primitiveFail();return; }
            pop(1);push(OOP_NIL);
            suspendActive();
            return;
        case 89: flushMethodCache();return;
    }
    primitiveFail();
}

// *******************************************************************************************
//
//                   Input and output (90-105) : the display and input (stages 6, 7)
//
// *******************************************************************************************

#define INPUT_QUEUE (256)
static uint16_t inputQueue[INPUT_QUEUE];
static int inputHead = 0,inputTail = 0;

/**
 * @brief      Queue an input word (primitives.md), and signal the input semaphore.
 */
/**
 * @brief      Forget everything the primitives hold (a new image is starting).
 */
void resetPrimitives(void) {
    intDisplayOop = intCursorOop = intInputSemaphore = 0;
    intSampleInterval = 0;intCursorLinked = true;
    lowSpaceSemaphore = timerSemaphore = 0;
    inputHead = inputTail = 0;
}

int INTInputWordsWaiting(void) {
    return (inputTail - inputHead + INPUT_QUEUE) % INPUT_QUEUE;
}

void INTPostInputWord(uint16_t word) {
    int next = (inputTail + 1) % INPUT_QUEUE;
    if (next == inputHead) return;                                                  // Full : lost.
    inputQueue[inputTail] = word;inputTail = next;
    if (intInputSemaphore != 0) INTAsynchronousSignal(intInputSemaphore);
}

/**
 * @brief      Store a 32-bit value in the first four bytes of a byte object, least
 *             significant first (98, 99).
 */
static void storeFourBytes(OOP p,uint32_t v) {
    if (OMIsInteger(p) || isWords(OMClassOf(p)) || OMByteLength(p) < 4) { primitiveFail();return; }
    for (int i = 0;i < 4;i++) OMStoreByte(p,i,(v >> (i * 8)) & 0xFF);
}

static uint32_t fetchFourBytes(OOP p) {
    if (OMIsInteger(p) || isWords(OMClassOf(p)) || OMByteLength(p) < 4) { primitiveFail();return 0; }
    return OMFetchByte(p,0) | (OMFetchByte(p,1) << 8) | (OMFetchByte(p,2) << 16) | ((uint32_t)OMFetchByte(p,3) << 24);
}

bool BBCopyBits(OOP bitBlt);

static void ioPrimitive(void) {
    switch (primitiveIndex) {
        case 90: {                                                                  // mousePoint
            intMousePolls++;
            OOP p = instantiateClass(OOP_CLASS_POINT,2,OM_FLAG_POINTERS);
            OMStorePointer(p,X_INDEX,OMIntegerObject(intMouseX));OMStorePointer(p,Y_INDEX,OMIntegerObject(intMouseY));
            pop(1);push(p);
            return;
        }
        case 91: {                                                                  // cursorLocPut:
            OOP p = stackTop();
            if (OMIsInteger(p) || OMClassOf(p) != OOP_CLASS_POINT ||
                    !OMIsInteger(OMFetchPointer(p,X_INDEX)) || !OMIsInteger(OMFetchPointer(p,Y_INDEX))) { primitiveFail();return; }
            intCursorX = OMIntegerValue(OMFetchPointer(p,X_INDEX));intCursorY = OMIntegerValue(OMFetchPointer(p,Y_INDEX));
            if (intCursorLinked) { intMouseX = intCursorX;intMouseY = intCursorY; }
            pop(1);
            return;
        }
        case 92: intCursorLinked = (stackTop() == OOP_TRUE);pop(1);return;          // cursorLink:
        case 93: intInputSemaphore = stackTop();pop(1);return;                      // primInputSemaphore:
        case 94: {                                                                  // primSampleInterval:
            int v = OMIsInteger(stackTop()) ? OMIntegerValue(stackTop()) : -1;
            if (v < 0) { primitiveFail();return; }
            intSampleInterval = v;pop(1);
            return;
        }
        case 95:                                                                    // primInputWord
            if (inputHead == inputTail) { primitiveFail();return; }
            pop(1);push(positive16BitIntegerFor(inputQueue[inputHead]));
            inputHead = (inputHead + 1) % INPUT_QUEUE;
            return;
        case 96:                                                                    // copyBits
            if (!BBCopyBits(stackTop())) primitiveFail();
            return;
        case 98: storeFourBytes(stackTop(),INTSecondsSince1901());if (success) pop(1);return;
        case 99: storeFourBytes(stackTop(),INTMilliseconds());if (success) pop(1);return;
        case 100: {                                                                 // signal:atMilliseconds:
            uint32_t t = fetchFourBytes(stackValue(0));
            if (!success) return;
            OOP s = stackValue(1);
            if (!OMIsInteger(s) && OMClassOf(s) == OOP_CLASS_SEMAPHORE) { timerSemaphore = s;timerTime = t; }
            else timerSemaphore = 0;
            pop(2);
            return;
        }
        case 101: intCursorOop = stackTop();return;                                 // beCursor
        case 102: intDisplayOop = stackTop();return;                                // beDisplay
    }
    primitiveFail();                                                                // 97 snapshot (stage 8), 103-105 optional
}

/**
 * @brief      Add the objects the primitives hold to the collector's roots.
 *
 * @return     The new count.
 */
int addPrimitiveRoots(OOP *roots,int n) {
    OOP held[] = { intDisplayOop,intCursorOop,intInputSemaphore,lowSpaceSemaphore,timerSemaphore };
    for (int i = 0;i < (int)(sizeof(held) / sizeof(OOP));i++) if (held[i] != 0) roots[n++] = held[i];
    return n;
}

/**
 * @brief      The timer (100) : signal its semaphore when its time comes. Called between
 *             runs of bytecodes.
 */
/**
 * @return     Milliseconds until the timer semaphore is due (0 if it is ; a large
 *             number if there is none).
 */
uint32_t INTTimerDue(void) {
    if (timerSemaphore == 0) return 0x7FFFFFFF;
    int32_t ms = (int32_t)(timerTime - INTMilliseconds());
    return ms < 0 ? 0 : (uint32_t)ms;
}

void INTCheckTimer(void) {
    if (timerSemaphore != 0 && (int32_t)(INTMilliseconds() - timerTime) >= 0) {
        INTAsynchronousSignal(timerSemaphore);
        timerSemaphore = 0;
    }
}

/**
 * @return     The low space semaphore if space is now below its limits (and forget it).
 */
void INTCheckLowSpace(void) {
    if (lowSpaceSemaphore == 0) return;
    uint32_t freeOops = OM_MAX_OBJECTS - OMCountObjects();
    if ((int)freeOops < lowSpaceOops || omMemorySize - omMemoryUsed < lowSpaceWords) {
        INTAsynchronousSignal(lowSpaceSemaphore);
        lowSpaceSemaphore = 0;
    }
}

// *******************************************************************************************
//
//                                 System (110-116)
//
// *******************************************************************************************

static void systemPrimitive(void) {
    switch (primitiveIndex) {
        case 110: { OOP a = popStack(),r = popStack();push(r == a ? OOP_TRUE : OOP_FALSE);return; }
        case 111: { OOP r = popStack();push(OMClassOf(r));return; }
        case 112: pop(1);push(positive32BitIntegerFor(omMemorySize - omMemoryUsed));return;  // coreLeft
        case 113: stopReason = INT_STOP_QUIT;return;                                // quit
        case 114: stopReason = INT_STOP_DEBUGGER;return;                            // exitToDebugger
        case 115: pop(1);push(positive32BitIntegerFor(OM_MAX_OBJECTS - OMCountObjects()));return; // oopsLeft
        case 116: {                                                                 // signal:atOopsLeft:wordsLeft:
            OOP words = stackValue(0),oops = stackValue(1),s = stackValue(2);
            if (!OMIsInteger(oops)) { primitiveFail();return; }
            uint32_t w = OMIsInteger(words) ? (uint32_t)OMIntegerValue(words) : 0;
            if (!OMIsInteger(words)) {                                              // A LargePositiveInteger
                if (OMClassOf(words) != OOP_CLASS_LARGEPOSITIVEINTEGER) { primitiveFail();return; }
                for (int i = OMByteLength(words) - 1;i >= 0;i--) w = (w << 8) | OMFetchByte(words,i);
            }
            lowSpaceSemaphore = (!OMIsInteger(s) && OMClassOf(s) == OOP_CLASS_SEMAPHORE) ? s : 0;
            lowSpaceOops = OMIntegerValue(oops);lowSpaceWords = w;
            pop(3);
            return;
        }
    }
    primitiveFail();
}

// *******************************************************************************************
//
//                                    Dispatch
//
// *******************************************************************************************

/**
 * @brief      Run primitive primitiveIndex. success is false afterwards if it failed.
 */
void dispatchPrimitives(void) {
    success = true;
    int p = primitiveIndex;
    if (p < 20) { integerPrimitive();return; }
    if (p < 40) { primitiveFail();return; }                                         // LargeInteger : optional
    if (p < 60) { floatPrimitive();return; }
    switch (p) {
        case 97: filePrimitive(97);return;                                         // Snapshot (files.c)
        case 60: primitiveAt();return;
        case 61: primitiveAtPut();return;
        case 62: primitiveSize();return;
        case 63: primitiveStringAt();return;
        case 64: primitiveStringAtPut();return;
        case 65: primitiveNext();return;
        case 66: primitiveNextPut();return;
        case 67: primitiveAtEnd();return;
    }
    if (p < 80) { storagePrimitive();return; }
    if (p < 90) { controlPrimitive();return; }
    if (p < 110) { ioPrimitive();return; }
    if (p < 128) { systemPrimitive();return; }
    if (filePrimitive(p)) return;                                                   // Host files (files.c)
    primitiveFail();                                                                // 128, 135 : the Alto's disk
}
