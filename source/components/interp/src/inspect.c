// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      inspect.c
//      Purpose :   Looking inside a stopped machine : contexts, processes, bytecodes and objects, as text. For the
//                  debugger, and control.py.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <string.h>
#include "interp_local.h"
#include "smalltalk_module.h"

#define METACLASS_THIS_CLASS    (6)                                                 // Metaclass's thisClass
#define CLASS_NAME              (6)                                                 // Class's name
#define SOURCE_BYTES            (3)                                                 // At a method's end : where its source is

/**
 * @brief      A class's name ("Integer", "Integer class").
 */
static void _ClassName(OOP c,char *name,int size) {
    char text[64];
    if (OMIsInteger(c) || !OMHasPointers(c)) { snprintf(name,size,"?");return; }
    if (OMClassOf(c) == OOP_CLASS_METACLASS && OMWordLength(c) > METACLASS_THIS_CLASS) {   // A metaclass
        OOP thisClass = OMFetchPointer(c,METACLASS_THIS_CLASS);
        if (!OMIsInteger(thisClass) && OMWordLength(thisClass) > CLASS_NAME && OMSymbolText(OMFetchPointer(thisClass,CLASS_NAME),text,sizeof(text))) {
            snprintf(name,size,"%.50s class",text);return;
        }
    }
    if (OMWordLength(c) > CLASS_NAME && OMSymbolText(OMFetchPointer(c,CLASS_NAME),text,sizeof(text))) {
        snprintf(name,size,"%.50s",text);return;
    }
    snprintf(name,size,"?%04X",c);
}

/**
 * @brief      Describe a value : as the traces, but classes by name.
 */
static void _Value(OOP p,char *text,int size) {
    if (!OMIsInteger(p) && p != OOP_NIL && OMHasPointers(p) && OMClassOf(p) != OOP_NIL) {
        OOP c = OMClassOf(p);
        if (c == OOP_CLASS_METACLASS || (!OMIsInteger(c) && OMClassOf(c) == OOP_CLASS_METACLASS)) {
            _ClassName(p,text,size);return;
        }
    }
    describe(p,text,size);
}

/**
 * @brief      Where a method is : "Class>>selector", found by searching the receiver's
 *             class and its superclasses.
 */
static void _MethodName(OOP methodOop,OOP rcvr,char *name,int size) {
    char cls[80],sel[64];
    for (OOP c = OMClassOf(rcvr);c != OOP_NIL && !OMIsInteger(c);c = superclassOf(c)) {
        OOP dictionary = OMFetchPointer(c,MESSAGE_DICTIONARY_INDEX);
        if (OMIsInteger(dictionary) || dictionary == OOP_NIL) continue;
        OOP methods = OMFetchPointer(dictionary,METHOD_ARRAY_INDEX);
        for (uint32_t i = 2;i < OMWordLength(dictionary);i++) {
            OOP s = OMFetchPointer(dictionary,i);
            if (s == OOP_NIL || OMFetchPointer(methods,i - 2) != methodOop) continue;
            _ClassName(c,cls,sizeof(cls));
            if (OMSymbolText(s,sel,sizeof(sel)) == NULL) strcpy(sel,"?");
            snprintf(name,size,"%s>>%s",cls,sel);
            return;
        }
    }
    snprintf(name,size,"(method %04X)",methodOop);
}

// *******************************************************************************************
//
//                                  Contexts and processes
//
// *******************************************************************************************

static bool _IsContext(OOP c) {
    return !OMIsInteger(c) && OMIsValid(c) && (OMClassOf(c) == OOP_CLASS_METHODCONTEXT || OMClassOf(c) == OOP_CLASS_BLOCKCONTEXT);
}
static bool _IsBlock(OOP c) { return OMClassOf(c) == OOP_CLASS_BLOCKCONTEXT; }
static OOP _Home(OOP c) { return _IsBlock(c) ? OMFetchPointer(c,HOME_INDEX) : c; }
static int _Integer(OOP v) { return OMIsInteger(v) ? OMIntegerValue(v) : 0; }

int STGetFrames(uint32_t *contexts,int max) {
    int n = 0;
    storeContextRegisters();                                                        // (IP and SP up to date)
    for (OOP c = activeContext;n < max && _IsContext(c) && _IsContext(_Home(c));c = OMFetchPointer(c,SENDER_INDEX)) contexts[n++] = c;
    return n;
}

uint32_t STContextMethod(uint32_t c) { return OMFetchPointer(_Home(c),METHOD_INDEX); }
uint32_t STContextReceiver(uint32_t c) { return OMFetchPointer(_Home(c),RECEIVER_INDEX); }
int STContextPC(uint32_t c) { return _Integer(OMFetchPointer(c,INSTRUCTION_POINTER_INDEX)) - 1; }   // (Kept from 1)

int STContextStack(uint32_t c,uint32_t *values,int max) {
    int n = _Integer(OMFetchPointer(c,STACK_POINTER_INDEX));
    if (n > (int)OMWordLength(c) - TEMP_FRAME_START) n = OMWordLength(c) - TEMP_FRAME_START;
    if (n > max) n = max;
    for (int i = 0;i < n;i++) values[i] = OMFetchPointer(c,TEMP_FRAME_START + i);
    return (n < 0) ? 0 : n;
}

void STDescribeContext(uint32_t c,char *text,int size) {
    char name[160];
    _MethodName(STContextMethod(c),STContextReceiver(c),name,sizeof(name));
    snprintf(text,size,"%s%s",_IsBlock(c) ? "[] in " : "",name);
}

int STGetProcesses(uint32_t *processes,int max) {
    int n = 0;
    storeContextRegisters();
    const OOP lists = OMFetchPointer(OMFetchPointer(OOP_SCHEDULER_ASSOCIATION,VALUE_INDEX),PROCESS_LISTS_INDEX);
    if (n < max) processes[n++] = activeProcess();
    for (int priority = OMWordLength(lists);priority >= 1;priority--) {
        OOP p = OMFetchPointer(OMFetchPointer(lists,priority - 1),FIRST_LINK_INDEX);
        for (;p != OOP_NIL && !OMIsInteger(p) && n < max;p = OMFetchPointer(p,NEXT_LINK_INDEX)) processes[n++] = p;
    }
    return n;
}

void STDescribeProcess(uint32_t p,char *text,int size) {
    char name[180] = "-";
    const OOP c = (p == activeProcess()) ? activeContext : OMFetchPointer(p,SUSPENDED_CONTEXT_INDEX);
    if (_IsContext(c) && _IsContext(_Home(c))) STDescribeContext(c,name,sizeof(name));
    snprintf(text,size,"priority %d, in %s",_Integer(OMFetchPointer(p,PRIORITY_INDEX)),name);
}

// *******************************************************************************************
//
//                                          Objects
//
// *******************************************************************************************

bool STIsObject(uint32_t oop) { return oop < 0x10000 && !OMIsInteger(oop) && oop != 0 && OMIsValid(oop); }
void STDescribe(uint32_t oop,char *text,int size) {
    if (oop == OOP_TRUE) snprintf(text,size,"true");
    else if (OMIsInteger(oop) || STIsObject(oop)) {
        char value[100];
        _Value(oop,value,sizeof(value));                                            // The traces have "aArray"
        if (value[0] != 'a' || value[1] < 'A' || value[1] > 'Z') snprintf(text,size,"%s",value);
        else snprintf(text,size,"%s %s",strchr("AEIOU",value[1]) ? "an" : "a",value + 1);
    }
    else snprintf(text,size,"?");
}

int STFieldCount(uint32_t oop) {
    if (!STIsObject(oop)) return 0;
    if (OMClassOf(oop) == OOP_CLASS_COMPILEDMETHOD) return literalCountOf(oop) + 1; // Its header, and literals
    return OMHasPointers(oop) ? OMWordLength(oop) : 0;
}
uint32_t STField(uint32_t oop,int n) { return (n < 0 || n >= STFieldCount(oop)) ? OOP_NIL : OMFetchPointer(oop,n); }
uint32_t STAddress(uint32_t oop) { return STIsObject(oop) ? omLocation[oop >> 1] * 2 : 0; }

uint8_t STPeek(uint32_t a) { return (omMemory != NULL && a < omMemorySize * 2) ? ((uint8_t *)omMemory)[a ^ 1] : 0xFF; }
void STPoke(uint32_t a,uint8_t d) { if (omMemory != NULL && a < omMemorySize * 2) ((uint8_t *)omMemory)[a ^ 1] = d; }

// *******************************************************************************************
//
//                                 Bytecodes (Blue Book p. 596)
//
// *******************************************************************************************

static int disassembled = 0;
int STDisassembleAt(void) { return disassembled; }

static void _Selector(OOP m,int n,char *text,int size) {
    char name[64];
    if (n >= literalCountOf(m) || OMSymbolText(literalOfMethod(n,m),name,sizeof(name)) == NULL) strcpy(name,"?");
    snprintf(text,size,"%s",name);
}

static void _LiteralText(OOP m,int n,char *text,int size) {                         // A constant
    if (n >= literalCountOf(m)) snprintf(text,size,"?"); else STDescribe(literalOfMethod(n,m),text,size);
}

static void _Variable(OOP m,int n,char *text,int size) {                            // An Association's name
    const OOP a = (n < literalCountOf(m)) ? literalOfMethod(n,m) : OOP_NIL;
    char name[64];
    if (OMIsInteger(a) || !OMHasPointers(a) || OMWordLength(a) < 2 || OMIsInteger(OMFetchPointer(a,0)) ||
        OMSymbolText(OMFetchPointer(a,0),name,sizeof(name)) == NULL) snprintf(text,size,"literal %d",n);
    else snprintf(text,size,"%s",name);
}

/**
 * @brief      A bytecode of a context's method, in words.
 *
 * @param[in]  c     The context
 * @param[in]  from  Its offset in the method, as bytes. -1 for the first
 * @param      text  What it does
 * @param[in]  size  The size of that
 *
 * @return     Where the next one is, or 0 if there isn't one at from
 */
int STDisassemble(uint32_t c,int from,char *text,int size) {
    static const char *const kinds[4] = { "field","temp","constant","variable" };
    static const char *const constants[8] = { "self","true","false","nil","-1","0","1","2" };
    static const char *const returns[6] = { "self","true","false","nil","top","top, from the block" };
    const OOP m = STContextMethod(c);
    const int first = (literalCountOf(m) + 1) * 2,end = (int)OMByteLength(m) - SOURCE_BYTES;
    int at = (from < first) ? first : from;
    char name[80];
    if (size > 0) text[0] = '\0';
    if (at >= end) return 0;
    disassembled = at;
    const int b = OMFetchByte(m,at++);
    #define NEXT()  ((at < end) ? OMFetchByte(m,at++) : 0)
    if (b < 16) snprintf(text,size,"push field %d",b);
    else if (b < 32) snprintf(text,size,"push temp %d",b & 15);
    else if (b < 64) { _LiteralText(m,b & 31,name,sizeof(name));snprintf(text,size,"push %s",name); }
    else if (b < 96) { _Variable(m,b & 31,name,sizeof(name));snprintf(text,size,"push variable %s",name); }
    else if (b < 104) snprintf(text,size,"pop into field %d",b & 7);
    else if (b < 112) snprintf(text,size,"pop into temp %d",b & 7);
    else if (b < 120) snprintf(text,size,"push %s",constants[b - 112]);
    else if (b < 126) snprintf(text,size,"return %s",returns[b - 120]);
    else if (b >= 128 && b <= 130) {
        const int d = NEXT(),type = d >> 6,n = d & 63;
        if (type == 2) _LiteralText(m,n,name,sizeof(name));
        else if (type == 3) _Variable(m,n,name,sizeof(name));
        else snprintf(name,sizeof(name),"%d",n);
        snprintf(text,size,"%s %s %s",(b == 128) ? "push" : (b == 129) ? "store into" : "pop into",kinds[type],name);
    }
    else if (b == 131 || b == 133) {
        const int d = NEXT();
        _Selector(m,d & 31,name,sizeof(name));
        snprintf(text,size,"%s %s",(b == 131) ? "send" : "send to super",name);
    }
    else if (b == 132 || b == 134) {
        NEXT();
        const int s = NEXT();
        _Selector(m,s,name,sizeof(name));
        snprintf(text,size,"%s %s",(b == 132) ? "send" : "send to super",name);
    }
    else if (b == 135) snprintf(text,size,"pop");
    else if (b == 136) snprintf(text,size,"dup");
    else if (b == 137) snprintf(text,size,"push thisContext");
    else if (b >= 144 && b < 152) snprintf(text,size,"jump %d",at + (b & 7) + 1);
    else if (b >= 152 && b < 160) snprintf(text,size,"jump if false %d",at + (b & 7) + 1);
    else if (b >= 160 && b < 168) { const int j = NEXT();snprintf(text,size,"jump %d",at + ((b & 7) - 4) * 256 + j); }
    else if (b >= 168 && b < 176) { const int j = NEXT();snprintf(text,size,"jump if %s %d",(b < 172) ? "true" : "false",at + (b & 3) * 256 + j); }
    else if (b >= 176 && b < 208) {
        if (OMSymbolText(OMFetchPointer(OOP_SPECIAL_SELECTORS,(b - 176) * 2),name,sizeof(name)) == NULL) strcpy(name,"?");
        snprintf(text,size,"send %s",name);
    }
    else if (b >= 208) { _Selector(m,b & 15,name,sizeof(name));snprintf(text,size,"send %s",name); }
    else snprintf(text,size,"unused %d",b);
    return at;
}
