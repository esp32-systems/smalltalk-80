// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      interp.c
//      Purpose :   Smalltalk-80 interpreter : the bytecodes, message sending, returns,
//                  contexts and processes. Written from the Blue Book, chapter 28 (and the
//                  errata in vm.md) ; the routine names are the book's.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "interp_local.h"

OOP activeContext,homeContext,method,receiver;
int instructionPointer,stackPointer;
OOP messageSelector,newMethod;
int argumentCount,primitiveIndex;
bool success;
int currentBytecode;
int stopReason = INT_STOP_NONE;
uint32_t cycleCount = 0;

static bool newProcessWaiting = false;
static OOP newProcess = 0;
#define MAX_SEMAPHORES  (64)
static OOP semaphoreList[MAX_SEMAPHORES];                                           // Asynchronous signals waiting
static int semaphoreIndex = 0;

#define METHOD_CACHE_SIZE (1024)                                                    // Entries : selector, class, method, primitive
static uint16_t methodCache[METHOD_CACHE_SIZE][4];

/**
 * @brief      Something the VM cannot carry on from : log it and stop.
 */
static char intError[128] = "";
const char *INTError(void) { return intError; }

void VMError(char *message) {
    char sel[64];
    snprintf(intError,sizeof(intError),"The virtual machine stopped : %s",message);
    LOG("VM error : %s (cycle %u, selector %s)",message,(unsigned)cycleCount,
        OMSymbolText(messageSelector,sel,sizeof(sel)) ? sel : "?");
    stopReason = INT_STOP_ERROR;
}

// *******************************************************************************************
//
//                                    Allocation
//
// *******************************************************************************************

/**
 * @brief      A new instance : pointer fields nil, word fields 0.
 */
OOP instantiateClass(OOP classOop,int fields,uint8_t flags) {
    OOP p = OMAllocate(classOop,fields,flags);
    if (p == 0) { VMError("out of memory");return OOP_NIL; }
    return p;
}

/**
 * @brief      A new byte-indexed instance of n bytes.
 */
OOP instantiateBytes(OOP classOop,int bytes) {
    return instantiateClass(classOop,(bytes + 1) / 2,(bytes & 1) ? OM_FLAG_ODD : 0);
}

// *******************************************************************************************
//
//                                     Contexts
//
// *******************************************************************************************

static inline bool isBlockContext(OOP c) { return OMIsInteger(OMFetchPointer(c,METHOD_INDEX)); }

//
//      Reusing method contexts. A MethodContext that returns can be used again for the next
//      send, unless something else may refer to it : it was pushed as thisContext (which
//      also makes blocks), it called a block (the block's caller), or it was stored in a
//      Process. Then it, and so its senders, are "exposed" (an object table bit) and are
//      left to the collector. The lists are emptied before each collection, so a context
//      waiting to be used again holds nothing the collector has freed.
//
#define FREE_CONTEXTS   (64)
static OOP freeContexts[2][FREE_CONTEXTS];                                          // Small (12) and large (32)
static int freeContextCount[2];
uint32_t intContextsReused = 0;

/**
 * @brief      Expose a context and its senders (or callers), up to one already exposed.
 */
void exposeContext(OOP c) {
    while (c != OOP_NIL && !OMIsInteger(c) && !OMIsExposed(c)) {
        OMSetExposed(c);
        c = OMFetchPointer(c,SENDER_INDEX);                                         // (CALLER_INDEX for blocks : the same)
    }
}

/**
 * @brief      Load the registers from the active context.
 */
void fetchContextRegisters(void) {
    homeContext = isBlockContext(activeContext) ? OMFetchPointer(activeContext,HOME_INDEX) : activeContext;
    receiver = OMFetchPointer(homeContext,RECEIVER_INDEX);
    method = OMFetchPointer(homeContext,METHOD_INDEX);
    instructionPointer = OMIntegerValue(OMFetchPointer(activeContext,INSTRUCTION_POINTER_INDEX)) - 1;
    stackPointer = OMIntegerValue(OMFetchPointer(activeContext,STACK_POINTER_INDEX)) + TEMP_FRAME_START - 1;
}

/**
 * @brief      Save the IP and SP in the active context.
 */
void storeContextRegisters(void) {
    OMStorePointer(activeContext,INSTRUCTION_POINTER_INDEX,OMIntegerObject(instructionPointer + 1));
    OMStorePointer(activeContext,STACK_POINTER_INDEX,OMIntegerObject(stackPointer - TEMP_FRAME_START + 1));
}

/**
 * @brief      Make a context the active one, saving the registers of the old.
 */
void newActiveContext(OOP context) {
    storeContextRegisters();
    activeContext = context;
    fetchContextRegisters();
}

// *******************************************************************************************
//
//                                   Methods and lookup
//
// *******************************************************************************************

/**
 * @return     The number of arguments a method takes.
 */
int argumentCountOf(OOP m) {
    int flag = flagValueOf(m);
    if (flag < 5) return flag;
    if (flag < 7) return 0;
    return (headerExtensionOf(m) >> 9) & 31;
}

/**
 * @return     A method's primitive number, or 0.
 */
int primitiveIndexOf(OOP m) {
    if (flagValueOf(m) != 7) return 0;
    return (headerExtensionOf(m) >> 1) & 255;
}

/**
 * @brief      Look messageSelector up in one method dictionary.
 *
 * @return     true if found : newMethod and primitiveIndex are set.
 */
static bool lookupMethodInDictionary(OOP dictionary) {
    int length = OMWordLength(dictionary);
    int mask = length - SELECTOR_START - 1;
    int index = (mask & (messageSelector >> 1)) + SELECTOR_START;
    bool wrapAround = false;
    while (true) {
        OOP nextSelector = OMFetchPointer(dictionary,index);
        if (nextSelector == OOP_NIL) return false;
        if (nextSelector == messageSelector) {
            OOP methodArray = OMFetchPointer(dictionary,METHOD_ARRAY_INDEX);
            newMethod = OMFetchPointer(methodArray,index - SELECTOR_START);
            primitiveIndex = primitiveIndexOf(newMethod);
            return true;
        }
        if (++index == length) {
            if (wrapAround) return false;
            wrapAround = true;
            index = SELECTOR_START;
        }
    }
}

/**
 * @brief      Make a Message for doesNotUnderstand: from the arguments on the stack.
 */
static void createActualMessage(void) {
    OOP argumentArray = instantiateClass(OOP_CLASS_ARRAY,argumentCount,OM_FLAG_POINTERS);
    OOP message = instantiateClass(OOP_CLASS_MESSAGE,MESSAGE_SIZE,OM_FLAG_POINTERS);
    OMStorePointer(message,MESSAGE_SELECTOR_INDEX,messageSelector);
    OMStorePointer(message,MESSAGE_ARGUMENTS_INDEX,argumentArray);
    for (int i = 0;i < argumentCount;i++)
        OMStorePointer(argumentArray,i,OMFetchPointer(activeContext,stackPointer - argumentCount + 1 + i));
    pop(argumentCount);
    push(message);
    argumentCount = 1;
}

/**
 * @brief      Find the method for messageSelector, from a class up its superclasses ;
 *             if there is none, doesNotUnderstand:.
 */
void lookupMethodInClass(OOP classOop) {
    OOP currentClass = classOop;
    while (currentClass != OOP_NIL) {
        OOP dictionary = OMFetchPointer(currentClass,MESSAGE_DICTIONARY_INDEX);
        if (lookupMethodInDictionary(dictionary)) return;
        currentClass = superclassOf(currentClass);
    }
    if (messageSelector == OOP_SELECTOR_DOESNOTUNDERSTAND) {
        VMError("recursive doesNotUnderstand:");
        newMethod = OOP_NIL;primitiveIndex = 0;
        return;
    }
    createActualMessage();
    messageSelector = OOP_SELECTOR_DOESNOTUNDERSTAND;
    lookupMethodInClass(classOop);
}

/**
 * @brief      The method cache in front of lookupMethodInClass (Bits of History p. 244).
 */
static void findNewMethodInClass(OOP classOop) {
    uint16_t *e = methodCache[((messageSelector ^ classOop) >> 1) & (METHOD_CACHE_SIZE - 1)];
    if (e[0] == messageSelector && e[1] == classOop) {
        newMethod = e[2];primitiveIndex = e[3];
        return;
    }
    OOP selector = messageSelector;
    lookupMethodInClass(classOop);
    if (messageSelector == selector) {                                              // (Not a doesNotUnderstand:)
        e[0] = messageSelector;e[1] = classOop;e[2] = newMethod;e[3] = primitiveIndex;
    }
}

/**
 * @brief      Empty the method cache (flushCache, become:, new methods).
 */
void flushMethodCache(void) {
    memset(methodCache,0,sizeof(methodCache));
}

/**
 * @brief      Make a new context for newMethod, moving the receiver and arguments into it.
 */
static void activateNewMethod(void) {
    int large = largeContextFlagOf(newMethod) ? 1 : 0;
    OOP newContext;
    if (freeContextCount[large] > 0) {                                              // One that returned : clear its temps
        newContext = freeContexts[large][--freeContextCount[large]];
        intContextsReused++;
        int temporaries = temporaryCountOf(newMethod);
        for (int i = argumentCount + 1;i <= temporaries;i++) OMStorePointer(newContext,RECEIVER_INDEX + i,OOP_NIL);
    } else {
        newContext = instantiateClass(OOP_CLASS_METHODCONTEXT,(large ? 32 : 12) + TEMP_FRAME_START,OM_FLAG_POINTERS);
        if (stopReason != INT_STOP_NONE) return;
    }
    OMStorePointer(newContext,SENDER_INDEX,activeContext);
    OMStorePointer(newContext,INSTRUCTION_POINTER_INDEX,OMIntegerObject((literalCountOf(newMethod) + 1) * 2 + 1));
    OMStorePointer(newContext,STACK_POINTER_INDEX,OMIntegerObject(temporaryCountOf(newMethod)));
    OMStorePointer(newContext,METHOD_INDEX,newMethod);
    for (int i = 0;i <= argumentCount;i++)                                          // Receiver and arguments
        OMStorePointer(newContext,RECEIVER_INDEX + i,OMFetchPointer(activeContext,stackPointer - argumentCount + i));
    pop(argumentCount + 1);
    newActiveContext(newContext);
}

/**
 * @brief      Run newMethod : its primitive, or the quick returns, or a new context.
 */
void executeNewMethod(void) {
    int flag = flagValueOf(newMethod);
    if (primitiveIndex != 0) {
        if (traceCycles != 0) TRCPrimitive(primitiveIndex);
        success = true;
        dispatchPrimitives();
        if (success) return;
    } else if (flag == 5) {                                                         // Answers self : it is on the stack.
        return;
    } else if (flag == 6) {                                                         // Answers an instance variable
        OOP r = popStack();
        push(OMFetchPointer(r,fieldIndexOf(newMethod)));
        return;
    }
    activateNewMethod();
}

/**
 * @brief      Send messageSelector to a class (for super, not the receiver's).
 */
static void sendSelectorToClass(OOP classOop) {
    findNewMethodInClass(classOop);
    if (stopReason == INT_STOP_NONE) executeNewMethod();
}

/**
 * @brief      Send a selector to the receiver under the arguments.
 */
void sendSelector(OOP selector,int count) {
    messageSelector = selector;
    argumentCount = count;
    OOP newReceiver = stackValue(argumentCount);
    if (traceCycles != 0) TRCSend(newReceiver,selector,count);
    sendSelectorToClass(OMClassOf(newReceiver));
}

/**
 * @brief      Send to super : the superclass of the method's class (its last literal).
 *             (Not traced : the Xerox traces show only sends through sendSelector.)
 */
static void sendSuper(OOP selector,int count) {
    messageSelector = selector;
    argumentCount = count;
    OOP association = literalOfMethod(literalCountOf(method) - 1,method);
    sendSelectorToClass(superclassOf(OMFetchPointer(association,VALUE_INDEX)));
}

// *******************************************************************************************
//
//                                    Processes
//
// *******************************************************************************************

static inline OOP schedulerPointer(void) { return OMFetchPointer(OOP_SCHEDULER_ASSOCIATION,VALUE_INDEX); }
static inline bool isEmptyList(OOP list) { return OMFetchPointer(list,FIRST_LINK_INDEX) == OOP_NIL; }

OOP activeProcess(void) {
    return newProcessWaiting ? newProcess : OMFetchPointer(schedulerPointer(),ACTIVE_PROCESS_INDEX);
}

void addLastLinkToList(OOP link,OOP list) {
    if (isEmptyList(list)) OMStorePointer(list,FIRST_LINK_INDEX,link);
    else OMStorePointer(OMFetchPointer(list,LAST_LINK_INDEX),NEXT_LINK_INDEX,link);
    OMStorePointer(list,LAST_LINK_INDEX,link);
    OMStorePointer(link,MY_LIST_INDEX,list);
}

static OOP removeFirstLinkOfList(OOP list) {
    OOP firstLink = OMFetchPointer(list,FIRST_LINK_INDEX);
    OOP lastLink = OMFetchPointer(list,LAST_LINK_INDEX);
    if (firstLink == lastLink) {
        OMStorePointer(list,FIRST_LINK_INDEX,OOP_NIL);
        OMStorePointer(list,LAST_LINK_INDEX,OOP_NIL);
    } else {
        OMStorePointer(list,FIRST_LINK_INDEX,OMFetchPointer(firstLink,NEXT_LINK_INDEX));
    }
    OMStorePointer(firstLink,NEXT_LINK_INDEX,OOP_NIL);
    return firstLink;
}

static void transferTo(OOP process) {
    newProcessWaiting = true;
    newProcess = process;
}

static OOP wakeHighestPriority(void) {
    OOP processLists = OMFetchPointer(schedulerPointer(),PROCESS_LISTS_INDEX);
    int priority = OMWordLength(processLists);
    OOP processList;
    while (isEmptyList(processList = OMFetchPointer(processLists,priority - 1))) {
        if (--priority == 0) { VMError("no process to run");return OOP_NIL; }
    }
    return removeFirstLinkOfList(processList);
}

static void sleepProcess(OOP process) {
    int priority = fetchInteger(PRIORITY_INDEX,process);
    OOP processLists = OMFetchPointer(schedulerPointer(),PROCESS_LISTS_INDEX);
    addLastLinkToList(process,OMFetchPointer(processLists,priority - 1));
}

void suspendActive(void) {
    transferTo(wakeHighestPriority());
}

void resumeProcess(OOP process) {
    OOP active = activeProcess();
    int activePriority = fetchInteger(PRIORITY_INDEX,active);
    int newPriority = fetchInteger(PRIORITY_INDEX,process);
    if (newPriority > activePriority) {
        sleepProcess(active);
        transferTo(process);
    } else {
        sleepProcess(process);
    }
}

void synchronousSignal(OOP semaphore) {
    if (isEmptyList(semaphore)) {
        bool saved = success;
        storeInteger(EXCESS_SIGNALS_INDEX,semaphore,fetchInteger(EXCESS_SIGNALS_INDEX,semaphore) + 1);
        success = saved;
    } else {
        resumeProcess(removeFirstLinkOfList(semaphore));
    }
}

/**
 * @brief      Signal a Semaphore from outside the interpreter (input, timer, low space) :
 *             it is done before the next bytecode.
 */
void INTAsynchronousSignal(uint16_t semaphore) {
    if (semaphoreIndex < MAX_SEMAPHORES) semaphoreList[semaphoreIndex++] = semaphore;
}

/**
 * @brief      Between bytecodes : the waiting signals, then a process switch if one is due.
 */
static void checkProcessSwitch(void) {
    while (semaphoreIndex > 0) synchronousSignal(semaphoreList[--semaphoreIndex]);
    if (newProcessWaiting) {
        newProcessWaiting = false;
        OOP active = OMFetchPointer(schedulerPointer(),ACTIVE_PROCESS_INDEX);
        exposeContext(activeContext);
        OMStorePointer(active,SUSPENDED_CONTEXT_INDEX,activeContext);
        OMStorePointer(schedulerPointer(),ACTIVE_PROCESS_INDEX,newProcess);
        newActiveContext(OMFetchPointer(newProcess,SUSPENDED_CONTEXT_INDEX));
    }
}

// *******************************************************************************************
//
//                                     Returns
//
// *******************************************************************************************

/**
 * @brief      Return a value to a context : the sender (method returns) or the caller
 *             (block returns).
 */
static void returnValue(OOP result,OOP context,bool fromBlock) {
    if (context == OOP_NIL || OMFetchPointer(context,INSTRUCTION_POINTER_INDEX) == OOP_NIL) {
        exposeContext(activeContext);
        push(activeContext);                                                        // Gone : cannotReturn:
        push(result);
        sendSelector(OOP_SELECTOR_CANNOTRETURN,1);
        return;
    }
    if (traceCycles != 0) TRCReturn(fromBlock,result);
    OMStorePointer(activeContext,SENDER_INDEX,OOP_NIL);                             // nilContextFields
    OMStorePointer(activeContext,INSTRUCTION_POINTER_INDEX,OOP_NIL);
    if (!fromBlock && !OMIsExposed(activeContext) && activeContext == homeContext) { // A method's own : use it again
        int large = OMWordLength(activeContext) > 12 + TEMP_FRAME_START ? 1 : 0;
        if (freeContextCount[large] < FREE_CONTEXTS) freeContexts[large][freeContextCount[large]++] = activeContext;
    }
    activeContext = context;
    fetchContextRegisters();
    push(result);
}

// *******************************************************************************************
//
//                                    The bytecodes
//
// *******************************************************************************************

static inline int fetchByte(void) { return OMFetchByte(method,instructionPointer++); }
static inline OOP literal(int i) { return literalOfMethod(i,method); }

static inline void jump(int offset) { instructionPointer += offset; }

static void sendMustBeBoolean(void) {
    sendSelector(OOP_SELECTOR_MUSTBEBOOLEAN,0);
}

/**
 * @brief      Pop, and jump if it is the condition ; if it is neither true nor false,
 *             push it back and send mustBeBoolean.
 */
static void jumpIf(OOP condition,int offset) {
    OOP boolean = popStack();
    if (boolean == condition) jump(offset);
    else if (boolean != OOP_TRUE && boolean != OOP_FALSE) { unPop(1);sendMustBeBoolean(); }
}

static bool arithmeticSelectorPrimitive(void);
static bool commonSelectorPrimitive(void);

/**
 * @brief      Run one bytecode.
 */
static void cycle(void) {
    checkProcessSwitch();
    cycleCount++;
    currentBytecode = fetchByte();
    int b = currentBytecode;
    if (traceBytecodes) TRCBytecode(b);
    if (b < 16) { push(OMFetchPointer(receiver,b & 15));return; }                   // Push receiver variable
    if (b < 32) { push(OMFetchPointer(homeContext,TEMP_FRAME_START + (b & 15)));return; } // Push temporary
    if (b < 64) { push(literal(b & 31));return; }                                   // Push literal constant
    if (b < 96) { push(OMFetchPointer(literal(b & 31),VALUE_INDEX));return; }       // Push literal variable
    if (b < 104) { OMStorePointer(receiver,b & 7,popStack());return; }               // Pop into receiver variable
    if (b < 112) { OMStorePointer(homeContext,TEMP_FRAME_START + (b & 7),popStack());return; } // Pop into temp
    if (b < 120) {                                                                  // Push self, constants
        static const OOP constants[8] = { 0,OOP_TRUE,OOP_FALSE,OOP_NIL,0xFFFF,1,3,5 };
        push(b == 112 ? receiver : constants[b - 112]);
        return;
    }
    switch (b) {
        case 120: returnValue(receiver,OMFetchPointer(homeContext,SENDER_INDEX),false);return;
        case 121: returnValue(OOP_TRUE,OMFetchPointer(homeContext,SENDER_INDEX),false);return;
        case 122: returnValue(OOP_FALSE,OMFetchPointer(homeContext,SENDER_INDEX),false);return;
        case 123: returnValue(OOP_NIL,OMFetchPointer(homeContext,SENDER_INDEX),false);return;
        case 124: returnValue(popStack(),OMFetchPointer(homeContext,SENDER_INDEX),false);return;
        case 125: returnValue(popStack(),OMFetchPointer(activeContext,CALLER_INDEX),true);return;
        case 128: case 129: case 130: {                                             // Extended push, store, pop and store
            int d = fetchByte(),type = d >> 6,index = d & 63;
            if (b == 128) {
                switch (type) {
                    case 0: push(OMFetchPointer(receiver,index));break;
                    case 1: push(OMFetchPointer(homeContext,TEMP_FRAME_START + index));break;
                    case 2: push(literal(index));break;
                    case 3: push(OMFetchPointer(literal(index),VALUE_INDEX));break;
                }
                return;
            }
            OOP value = (b == 130) ? popStack() : stackTop();
            switch (type) {
                case 0: OMStorePointer(receiver,index,value);break;
                case 1: OMStorePointer(homeContext,TEMP_FRAME_START + index,value);break;
                case 2: VMError("illegal store");break;
                case 3: OMStorePointer(literal(index),VALUE_INDEX,value);break;
            }
            return;
        }
        case 131: { int d = fetchByte();sendSelector(literal(d & 31),d >> 5);return; }
        case 132: { int n = fetchByte();int s = fetchByte();sendSelector(literal(s),n);return; }
        case 133: { int d = fetchByte();sendSuper(literal(d & 31),d >> 5);return; }
        case 134: { int n = fetchByte();int s = fetchByte();sendSuper(literal(s),n);return; }
        case 135: pop(1);return;
        case 136: { OOP t = stackTop();push(t);return; }
        case 137: exposeContext(activeContext);push(activeContext);return;
    }
    if (b >= 144 && b < 152) { jump((b & 7) + 1);return; }                          // Short jump
    if (b >= 152 && b < 160) { jumpIf(OOP_FALSE,(b & 7) + 1);return; }              // Short pop and jump on false
    if (b >= 160 && b < 168) { int j = fetchByte();jump(((b & 7) - 4) * 256 + j);return; } // Long jump
    if (b >= 168 && b < 176) {                                                      // Long pop and jump on true/false
        int j = fetchByte();
        jumpIf(b < 172 ? OOP_TRUE : OOP_FALSE,(b & 3) * 256 + j);
        return;
    }
    if (b >= 176 && b < 208) {                                                      // Special selectors
        success = true;
        bool done = (b < 192) ? arithmeticSelectorPrimitive() : commonSelectorPrimitive();
        if (!done) {
            int i = (b - 176) * 2;
            sendSelector(OMFetchPointer(OOP_SPECIAL_SELECTORS,i),
                         OMIntegerValue(OMFetchPointer(OOP_SPECIAL_SELECTORS,i + 1)));
        }
        return;
    }
    if (b >= 208) { sendSelector(literal(b & 15),(b - 208) >> 4);return; }          // Send literal selector
    VMError("unused bytecode");
}

// *******************************************************************************************
//
//                     Special selectors run without a send (Blue Book p. 618-619)
//
// *******************************************************************************************

/**
 * @brief      176-191 with SmallInteger receiver and argument : the primitive, straight
 *             from the bytecode.
 *
 * @return     true if it was done (else the message is sent).
 */
static bool arithmeticSelectorPrimitive(void) {
    OOP a = stackValue(0),r = stackValue(1);
    if (!OMIsInteger(a) || !OMIsInteger(r)) return false;
    int x = OMIntegerValue(r),y = OMIntegerValue(a),v;
    OOP result;
    switch (currentBytecode) {
        case 176: v = x + y;goto integer;
        case 177: v = x - y;goto integer;
        case 178: result = (x < y) ? OOP_TRUE : OOP_FALSE;break;
        case 179: result = (x > y) ? OOP_TRUE : OOP_FALSE;break;
        case 180: result = (x <= y) ? OOP_TRUE : OOP_FALSE;break;
        case 181: result = (x >= y) ? OOP_TRUE : OOP_FALSE;break;
        case 182: result = (x == y) ? OOP_TRUE : OOP_FALSE;break;
        case 183: result = (x != y) ? OOP_TRUE : OOP_FALSE;break;
        case 184: v = x * y;goto integer;
        case 185: if (y == 0 || x % y != 0) return false;v = x / y;goto integer;
        case 186: if (y == 0) return false;v = x % y;if (v != 0 && ((v < 0) != (y < 0))) v += y;goto integer;
        case 187: {                                                                 // @ (see makePointAllowed)
            if (!makePointAllowed(r,a)) return false;
            OOP p = instantiateClass(OOP_CLASS_POINT,2,OM_FLAG_POINTERS);
            OMStorePointer(p,X_INDEX,r);OMStorePointer(p,Y_INDEX,a);
            result = p;break;
        }
        case 188: {                                                                 // bitShift:
            if (y >= 0) { if (y > 15) return false;v = x << y;if ((v >> y) != x) return false; }
            else v = (y < -15) ? (x < 0 ? -1 : 0) : (x >> -y);
            goto integer;
        }
        case 189: if (y == 0) return false;v = x / y;if ((x % y != 0) && ((x < 0) != (y < 0))) v--;goto integer;
        case 190: v = x & y;goto integer;
        case 191: v = x | y;goto integer;
        default: return false;
    }
    pop(2);push(result);
    return true;
integer:
    if (!OMIsIntegerValue(v)) return false;
    pop(2);push(OMIntegerObject(v));
    return true;
}

/**
 * @brief      198 ==, 199 class, 200 blockCopy: and 201-202 value / value: (the last two
 *             only with a BlockContext receiver) : straight from the bytecode.
 *
 * @return     true if it was done.
 */
static bool commonSelectorPrimitive(void) {
    switch (currentBytecode) {
        case 198: { OOP a = popStack(),r = popStack();push(r == a ? OOP_TRUE : OOP_FALSE);return true; }
        case 199: { OOP r = popStack();push(OMClassOf(r));return true; }
        case 200: {
            OOP r = stackValue(1);
            OOP c = OMClassOf(r);
            if (c != OOP_CLASS_METHODCONTEXT && c != OOP_CLASS_BLOCKCONTEXT) return false;
            argumentCount = 1;primitiveIndex = 80;
            dispatchPrimitives();
            return success;
        }
        case 201: case 202: {
            argumentCount = currentBytecode - 201;
            if (OMClassOf(stackValue(argumentCount)) != OOP_CLASS_BLOCKCONTEXT) return false;
            primitiveIndex = 81;
            dispatchPrimitives();
            return success;
        }
    }
    return false;
}

// *******************************************************************************************
//
//                                 Garbage collection
//
// *******************************************************************************************

#define GC_FREE_WORDS   (128 * 1024)                                                // Collect when less space than this,
#define GC_FREE_OOPS    (2048)                                                      // or fewer free OOPs.

int addPrimitiveRoots(OOP *roots,int n);
static uint32_t collections = 0;
bool intCheckAfterCollect = false;                                                  // Integrity check after each (debug)

/**
 * @brief      Collect the garbage, between bytecodes. Everything the interpreter holds is
 *             a root ; the active context's IP and SP are stored first, so the collector
 *             sees its stack.
 */
uint64_t intCollectMicros = 0;                                                      // Time collecting (profile)

static void collect(bool compact) {
    OOP roots[16 + MAX_SEMAPHORES];
    int n = 0;
    storeContextRegisters();
    roots[n++] = activeContext;roots[n++] = homeContext;roots[n++] = method;roots[n++] = receiver;
    roots[n++] = messageSelector;roots[n++] = newMethod;
    if (newProcessWaiting) roots[n++] = newProcess;
    for (int i = 0;i < semaphoreIndex;i++) roots[n++] = semaphoreList[i];
    n = addPrimitiveRoots(roots,n);
    freeContextCount[0] = freeContextCount[1] = 0;                                  // (They are garbage now)
    uint64_t start = COMClockMicroseconds();
    OMCollectGarbage(roots,n,compact);
    intCollectMicros += COMClockMicroseconds() - start;
    collections++;
    flushMethodCache();                                                             // Freed OOPs may be reused
    fetchContextRegisters();
    if (intCheckAfterCollect) {
        int errors = OMCheck(true);
        if (errors != 0) { LOG("Collection %u : %d errors",(unsigned)collections,errors);stopReason = INT_STOP_ERROR; }
    }
    INTCheckLowSpace();
}

/**
 * @brief      Collect the garbage and compact (before a snapshot, and when asked).
 */
void INTCollectGarbage(void) {
    collect(true);
}

uint32_t INTCollections(void) {
    return collections;
}

static inline bool needCollection(void) {
    return omMemorySize - omMemoryUsed < GC_FREE_WORDS || OM_MAX_OBJECTS - omObjectCount < GC_FREE_OOPS;
}

// *******************************************************************************************
//
//                                    Running
//
// *******************************************************************************************

/**
 * @brief      Start from the image as it was saved : the active process's context.
 */
void resetPrimitives(void);

void INTInitialise(void) {
    resetPrimitives();
    flushMethodCache();
    freeContextCount[0] = freeContextCount[1] = 0;
    OMExposeAll(OOP_CLASS_METHODCONTEXT);                                           // The image's own contexts
    OMExposeAll(OOP_CLASS_BLOCKCONTEXT);
    newProcessWaiting = false;semaphoreIndex = 0;
    stopReason = INT_STOP_NONE;cycleCount = 0;
    activeContext = OMFetchPointer(activeProcess(),SUSPENDED_CONTEXT_INDEX);
    fetchContextRegisters();
}

/**
 * @brief      Run some bytecodes.
 *
 * @return     INT_STOP_NONE, or why it stopped.
 */
__attribute__((noinline,noclone)) int INTRun(uint32_t bytecodes) {                  // (Only once, or what it calls isn't inlined)
    while (bytecodes-- > 0 && stopReason == INT_STOP_NONE) {
        if (needCollection()) collect(omMemorySize - omMemoryUsed < 2 * GC_FREE_WORDS);  // Compact only if space is short
        cycle();
    }
    return stopReason;
}

/**
 * @brief      Run some bytecodes, asking before each one if it is to stop there (the debugger's breaks). It
 *             is slower, so it is only used when there are some.
 *
 * @param[in]  bytecodes  How many
 * @param[in]  isStop     Is given the context, its home's method, and the bytecode's offset
 * @param[out] hit        true if that stopped it
 */
int INTRunUntil(uint32_t bytecodes,bool (*isStop)(uint16_t,uint16_t,int),bool *hit) {
    *hit = false;
    while (bytecodes-- > 0 && stopReason == INT_STOP_NONE) {
        if (isStop(activeContext,method,instructionPointer)) { *hit = true;break; }
        INTRun(1);                                                                  // (cycle() here too would stop it being inlined there)
    }
    return stopReason;
}

/**
 * @brief      Is what was loaded an image that can be started : has it a scheduler, whose active process
 *             has a context, with a method ?
 */
bool INTIsStartable(void) {
    OOP path[] = { OOP_SCHEDULER_ASSOCIATION,0,0,0,0 };
    static const uint8_t field[] = { VALUE_INDEX,ACTIVE_PROCESS_INDEX,SUSPENDED_CONTEXT_INDEX };
    for (int i = 0;i < 3;i++) {
        if (OMIsInteger(path[i]) || !OMIsValid(path[i]) || path[i] == OOP_NIL || !OMHasPointers(path[i]) || OMWordLength(path[i]) <= field[i]) return false;
        path[i+1] = OMFetchPointer(path[i],field[i]);
    }
    OOP c = path[3];
    if (OMIsInteger(c) || !OMIsValid(c)) return false;
    if (OMClassOf(c) == OOP_CLASS_BLOCKCONTEXT && OMWordLength(c) > HOME_INDEX) c = OMFetchPointer(c,HOME_INDEX);
    if (OMIsInteger(c) || !OMIsValid(c) || OMClassOf(c) != OOP_CLASS_METHODCONTEXT || OMWordLength(c) < TEMP_FRAME_START) return false;
    return OMClassOf(OMFetchPointer(c,METHOD_INDEX)) == OOP_CLASS_COMPILEDMETHOD;
}

uint32_t INTCycles(void) {
    return cycleCount;
}

/**
 * @return     The active process's priority.
 */
int INTActivePriority(void) {
    return OMIntegerValue(OMFetchPointer(activeProcess(),PRIORITY_INDEX));
}
