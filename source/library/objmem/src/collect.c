// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      collect.c
//      Purpose :   Garbage collection : mark from the roots, free what is not marked, and
//                  slide the live objects down to the start of object space. OOPs do not
//                  change (everything goes through the object table), so only the object
//                  table's locations are updated. (Plan, stage 5 ; the Blue Book's marking
//                  collector, chapter 30, without its reference counts.)
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      It is only run between bytecodes, when nothing outside the object memory holds an
//      object that the roots do not reach.
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include <string.h>
#include "stpc.h"

#define OM_FLAG_MARK        (0x10)                                                  // Object table bit 11 : unused in the file

#define CONTEXT_SP_INDEX    (2)                                                     // MethodContext / BlockContext (vm.md)
#define CONTEXT_FIXED       (6)

static OOP *markStack = NULL;
static int markTop = 0;
static OOP *order = NULL;

/**
 * @brief      Mark an object, and push it to have its fields marked.
 */
static inline void _Mark(OOP p) {
    if (OMIsInteger(p) || p == 0 || (p >> 1) >= omTableEntries) return;
    uint8_t *f = &omFlags[p >> 1];
    if (*f & (OM_FLAG_FREE | OM_FLAG_MARK)) return;
    *f |= OM_FLAG_MARK;
    markStack[markTop++] = p;
}

/**
 * @return     The number of fields of p that hold OOPs : all of a pointer object's, but
 *             a context's only up to its stack pointer (the rest are set to nil), and a
 *             CompiledMethod's header and literals.
 */
static uint32_t _PointerFields(OOP p) {
    OOP c = OMClassOf(p);
    if (OMHasPointers(p)) {
        uint32_t n = OMWordLength(p);
        if ((c == OOP_CLASS_METHODCONTEXT || c == OOP_CLASS_BLOCKCONTEXT) && OMIsInteger(OMFetchPointer(p,CONTEXT_SP_INDEX))) {
            int sp = OMIntegerValue(OMFetchPointer(p,CONTEXT_SP_INDEX));
            uint32_t last = (sp < 0) ? CONTEXT_FIXED : CONTEXT_FIXED + sp;
            if (last < n) {
                for (uint32_t i = last;i < n;i++) OMStorePointer(p,i,OOP_NIL);     // Above the stack : forgotten
                n = last;
            }
        }
        return n;
    }
    if (c == OOP_CLASS_COMPILEDMETHOD) return 1 + ((OMFetchWord(p,0) >> 1) & 63);
    return 0;
}

static int _CompareLocation(const void *a,const void *b) {
    uint32_t la = omLocation[*(const OOP *)a >> 1],lb = omLocation[*(const OOP *)b >> 1];
    return (la > lb) - (la < lb);
}

/**
 * @brief      Collect the garbage.
 *
 * @param      roots  The objects the VM holds (registers, semaphores...)
 * @param[in]  count  How many
 *
 * @return     The number of objects freed.
 */
uint32_t OMCollectGarbage(OOP *roots,int count,bool compact) {
    if (markStack == NULL) {
        markStack = malloc(OM_MAX_OBJECTS * sizeof(OOP));
        order = malloc(OM_MAX_OBJECTS * sizeof(OOP));
        if (markStack == NULL || order == NULL) { LOG("No memory for the collector");return 0; }
    }
    //
    //      Mark : the fixed objects (OOPs below 0x40), and the roots.
    //
    markTop = 0;
    for (OOP p = 2;p < 0x40;p += 2) _Mark(p);
    for (int i = 0;i < count;i++) _Mark(roots[i]);
    while (markTop > 0) {
        OOP p = markStack[--markTop];
        _Mark(OMClassOf(p));
        uint32_t n = _PointerFields(p);
        for (uint32_t i = 0;i < n;i++) _Mark(OMFetchPointer(p,i));
    }
    //
    //      Sweep : free the unmarked ; list the marked, to slide down in address order.
    //
    uint32_t freed = 0;
    int live = 0;
    for (uint32_t i = 1;i < omTableEntries;i++) {
        if (omFlags[i] & OM_FLAG_FREE) continue;
        if (omFlags[i] & OM_FLAG_MARK) {
            omFlags[i] &= ~OM_FLAG_MARK;
            order[live++] = (OOP)(i * 2);
        } else {
            OMFree((OOP)(i * 2));
            freed++;
        }
    }
    //
    //      Compact : only when asked (space is short, or for a snapshot). Without it the
    //      OOPs are freed but not the words : objects are allocated past the end.
    //
    if (!compact) {
        while (omTableEntries > 1 && (omFlags[omTableEntries - 1] & OM_FLAG_FREE)) omTableEntries--;
        return freed;
    }
    if (omBeforeMove != NULL) omBeforeMove();                                       // (The screen may be reading)
    qsort(order,live,sizeof(OOP),_CompareLocation);
    uint32_t next = 0;
    for (int i = 0;i < live;i++) {
        uint32_t from = omLocation[order[i] >> 1];
        uint32_t size = omMemory[from];
        if (from != next) memmove(omMemory + next,omMemory + from,size * sizeof(uint16_t));
        omLocation[order[i] >> 1] = next;
        next += size;
    }
    omMemoryUsed = next;
    while (omTableEntries > 1 && (omFlags[omTableEntries - 1] & OM_FLAG_FREE)) omTableEntries--;  // Trim free entries at the end
    return freed;
}
