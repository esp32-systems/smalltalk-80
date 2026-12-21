// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debug.c
//      Purpose :   The VM debugger's views (control.py : context, processes ; with pause,
//                  resume and step) : text describing the active context chain and its
//                  stack, and the processes.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <string.h>
#include "interp_local.h"

#define METACLASS_THIS_CLASS    (5)                                                 // Metaclass's thisClass
#define CLASS_NAME              (6)                                                 // Class's name

static char *out;                                                                   // The text being built
static int outSize,outLength;

static void _Add(const char *text) {
    int n = strlen(text);
    if (outLength + n >= outSize) n = outSize - outLength - 1;
    if (n <= 0) return;
    memcpy(out + outLength,text,n);
    outLength += n;out[outLength] = '\0';
}

/**
 * @brief      A class's name ("Integer", "Integer class").
 */
static void _ClassName(OOP c,char *name,int size) {
    char text[64];
    if (OMIsInteger(c) || !OMHasPointers(c)) { snprintf(name,size,"?");return; }
    if (OMClassOf(c) == OOP_CLASS_METACLASS && OMWordLength(c) > METACLASS_THIS_CLASS) {   // A metaclass
        OOP thisClass = OMFetchPointer(c,METACLASS_THIS_CLASS);
        if (OMWordLength(thisClass) > CLASS_NAME && OMSymbolText(OMFetchPointer(thisClass,CLASS_NAME),text,sizeof(text))) {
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

/**
 * @brief      One line for a context : the method, the IP and SP, the receiver.
 */
static void _Context(OOP c,bool withStack) {
    char line[400],method[160],rcvr[64];
    bool block = OMClassOf(c) == OOP_CLASS_BLOCKCONTEXT;
    OOP home = block ? OMFetchPointer(c,HOME_INDEX) : c;
    OOP r = OMFetchPointer(home,RECEIVER_INDEX);
    _MethodName(OMFetchPointer(home,METHOD_INDEX),r,method,sizeof(method));
    _Value(r,rcvr,sizeof(rcvr));
    OOP ip = OMFetchPointer(c,INSTRUCTION_POINTER_INDEX),sp = OMFetchPointer(c,STACK_POINTER_INDEX);
    snprintf(line,sizeof(line),"%04X %s%s  ip %d sp %d  receiver %s\n",c,block ? "[] in " : "",method,
             OMIsInteger(ip) ? OMIntegerValue(ip) : -1,OMIsInteger(sp) ? OMIntegerValue(sp) : -1,rcvr);
    _Add(line);
    if (!withStack || !OMIsInteger(sp)) return;
    int base = 6;                                                                   // The temporaries and stack follow the 6 fields
    for (int i = OMIntegerValue(sp);i >= 1 && i > OMIntegerValue(sp) - 12;i--) {   // The top dozen
        char value[64];
        _Value(OMFetchPointer(c,base + i - 1),value,sizeof(value));
        snprintf(line,sizeof(line),"      [%d] %s\n",i,value);
        _Add(line);
    }
}

/**
 * @brief      The active context chain (the first, with its stack) : up to 20 contexts.
 */
int INTDebugContexts(char *buffer,int size) {
    out = buffer;outSize = size;outLength = 0;out[0] = '\0';
    storeContextRegisters();                                                        // (IP and SP up to date)
    int n = 0;
    for (OOP c = activeContext;c != OOP_NIL && !OMIsInteger(c) && n < 20;n++) {
        _Context(c,n == 0);
        c = OMFetchPointer(c,SENDER_INDEX);
    }
    char line[64];
    snprintf(line,sizeof(line),"%u bytecodes run\n",(unsigned)cycleCount);
    _Add(line);
    return outLength;
}

/**
 * @brief      The processes : the active one, then those waiting to run, by priority.
 */
int INTDebugProcesses(char *buffer,int size) {
    out = buffer;outSize = size;outLength = 0;out[0] = '\0';
    storeContextRegisters();
    char line[400],method[160];
    OOP active = activeProcess();
    OOP scheduler = OMFetchPointer(OOP_SCHEDULER_ASSOCIATION,VALUE_INDEX);
    OOP lists = OMFetchPointer(scheduler,PROCESS_LISTS_INDEX);
    for (int pass = 0;pass < 2;pass++) {
        for (int priority = OMWordLength(lists);priority >= 1;priority--) {
            OOP list = OMFetchPointer(lists,priority - 1);
            OOP p = (pass == 0) ? active : OMFetchPointer(list,FIRST_LINK_INDEX);
            if (pass == 0 && OMIntegerValue(OMFetchPointer(active,PRIORITY_INDEX)) != priority) continue;
            for (int n = 0;p != OOP_NIL && n < 50;n++) {
                OOP c = (pass == 0) ? activeContext : OMFetchPointer(p,SUSPENDED_CONTEXT_INDEX);
                OOP home = (!OMIsInteger(c) && c != OOP_NIL && OMClassOf(c) == OOP_CLASS_BLOCKCONTEXT) ? OMFetchPointer(c,HOME_INDEX) : c;
                if (OMIsInteger(home) || home == OOP_NIL) strcpy(method,"-");
                else _MethodName(OMFetchPointer(home,METHOD_INDEX),OMFetchPointer(home,RECEIVER_INDEX),method,sizeof(method));
                snprintf(line,sizeof(line),"%04X priority %d %s  in %s\n",p,priority,pass == 0 ? "ACTIVE" : "ready",method);
                _Add(line);
                if (pass == 0) break;
                p = OMFetchPointer(p,NEXT_LINK_INDEX);
            }
        }
    }
    return outLength;
}
