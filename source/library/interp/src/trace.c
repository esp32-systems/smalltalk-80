// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trace.c
//      Purpose :   Tracing sends, primitives and returns in the form of Xerox's trace 3
//                  (the manual, pp. 8-9), so a run can be compared with it line by line.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      Each line is indented by tabs, one for each context below the active one counted
//      from where tracing started. Objects are described as the traces do : SmallIntegers
//      as numbers, nil and false by name, Strings in quotes, a class as aMetaclass, and
//      anything else as "a" and its class's name (aTrue, aPoint, aOrderedCollection).
//
// *******************************************************************************************
// *******************************************************************************************

#include "interp_local.h"

uint32_t traceCycles = 0;                                                           // Trace while cycleCount <= this
bool traceBytecodes = false;                                                        // and each bytecode (as trace 2)
static int baseDepth = -1;

/**
 * @brief      Trace the first n bytecodes ; with bytecodes, each bytecode's number too, as
 *             "Bytecode <n>" (trace 2's lines, without its descriptions).
 */
void INTSetTrace(uint32_t cycles,bool bytecodes) {
    traceCycles = cycles;traceBytecodes = bytecodes;baseDepth = -1;
}

void TRCBytecode(int bytecode) {
    if (cycleCount > traceCycles) return;
    char text[32];
    snprintf(text,sizeof(text),"Bytecode <%d>\n",bytecode);
    COMWrite(text);
}

/**
 * @return     The number of contexts from the active one down to the bottom.
 */
static int depth(void) {
    int n = 0;
    for (OOP c = activeContext;c != OOP_NIL && n < 10000;c = OMFetchPointer(c,SENDER_INDEX)) n++;
    return n;
}

/**
 * @brief      Describe an object as the traces do.
 */
static void describe(OOP p,char *buffer,int size) {
    if (OMIsInteger(p)) { snprintf(buffer,size,"%d",OMIntegerValue(p));return; }
    if (p == OOP_NIL) { snprintf(buffer,size,"nil");return; }
    if (p == OOP_FALSE) { snprintf(buffer,size,"false");return; }
    OOP c = OMClassOf(p);
    char name[64];
    if (c == OOP_CLASS_STRING && OMSymbolText(p,name,sizeof(name))) { snprintf(buffer,size,"'%.40s'",name);return; }
    if (OMClassOf(c) == 0x3C) { snprintf(buffer,size,"aMetaclass");return; }        // The class of a class
    if (OMClassOf(OMClassOf(c)) == 0x3C && OMSymbolText(OMFetchPointer(c,6),name,sizeof(name))) {
        snprintf(buffer,size,"a%.40s",name);return;
    }
    snprintf(buffer,size,"a?%04X",c);
}

static bool tracing(void) {
    return cycleCount <= traceCycles;
}

static void line(int extra,char *text) {
    if (baseDepth < 0) baseDepth = depth();
    int d = depth() - baseDepth + extra;
    char buffer[300];
    int n = 0;
    for (int i = 0;i < d && n < 100;i++) buffer[n++] = '\t';
    snprintf(buffer + n,sizeof(buffer) - n,"%s\n",text);
    COMWrite(buffer);
}

void TRCSend(OOP rcvr,OOP selector,int count) {
    if (!tracing()) return;
    char text[256],r[64],s[64],a[64];
    describe(rcvr,r,sizeof(r));
    if (!OMSymbolText(selector,s,sizeof(s))) strcpy(s,"?");
    snprintf(text,sizeof(text),"[cycle=%u]  %s %s",(unsigned)cycleCount,r,s);
    for (int i = count - 1;i >= 0;i--) {
        describe(stackValue(i),a,sizeof(a));
        strncat(text," ",sizeof(text) - strlen(text) - 1);
        strncat(text,a,sizeof(text) - strlen(text) - 1);
    }
    line(0,text);
}

void TRCPrimitive(int index) {
    if (!tracing()) return;
    char text[32];
    snprintf(text,sizeof(text),"Primitive #%d",index);
    line(0,text);
}

void TRCReturn(bool fromBlock,OOP value) {
    if (!tracing()) return;
    char text[128],v[64];
    describe(value,v,sizeof(v));
    snprintf(text,sizeof(text),"^ (%s) of %s",fromBlock ? "block" : "method",v);
    line(0,text);
}
