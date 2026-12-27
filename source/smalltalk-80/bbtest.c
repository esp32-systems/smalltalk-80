// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bbtest.c
//      Purpose :   -bbtest <n> : n random BitBlt cases, made in the object memory, run by
//                  BBCopyBits and printed with their results, for scripts/bbcheck.py to
//                  check against its reference (plan, stage 6).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include "stpc.h"
#include "script.h"

static uint32_t seed = 1;

static int _Random(int n) {                                                         // 0..n-1
    seed = seed * 1103515245 + 12345;
    return (int)((seed >> 8) % (uint32_t)n);
}

static int _RandomIn(int lo,int hi) {
    return lo + _Random(hi - lo + 1);
}

static void _Print(const char *s) {                                                 // COMWrite takes a char *
    COMWrite((char *)s);
}

/**
 * @brief      A form of random bits (class Array : BBCopyBits only needs the fields).
 */
static OOP _MakeForm(int width,int height) {
    int raster = (width + 15) / 16;
    OOP bits = OMAllocate(OOP_CLASS_DISPLAYBITMAP,raster * height + 1,0);
    OOP form = OMAllocate(OOP_CLASS_ARRAY,4,OM_FLAG_POINTERS);
    if (bits == 0 || form == 0) {                                                   // (A test : should never happen)
        LOG("Allocation failed : %u words used, %u objects",(unsigned)omMemoryUsed,(unsigned)omObjectCount);
        return OOP_NIL;
    }
    for (int i = 0;i < raster * height + 1;i++) OMStoreWord(bits,i,(uint16_t)_Random(65536));
    OMStorePointer(form,0,bits);
    OMStorePointer(form,1,OMIntegerObject(width));
    OMStorePointer(form,2,OMIntegerObject(height));
    return form;
}

static void _FreeForm(OOP form) {
    OMFree(OMFetchPointer(form,0));
    OMFree(form);
}

static void _PrintBits(const char *name,OOP form) {
    OOP bits = OMFetchPointer(form,0);
    char text[16];
    _Print(name);
    for (uint32_t i = 0;i < OMWordLength(bits);i++) { snprintf(text,sizeof(text)," %04X",OMFetchWord(bits,i));_Print(text); }
    _Print("\n");
}

/**
 * @brief      Run n cases.
 */
void BBTest(int n) {
    char text[200];
    if (!OMClear()) return;
    for (int c = 0;c < n;c++) {
        uint32_t mark = omMemoryUsed;
        int dw = _RandomIn(1,80),dh = _RandomIn(1,12);
        OOP dest = _MakeForm(dw,dh);
        if (dest == OOP_NIL) return;
        int kind = _Random(4);                                                      // 0 none, 1 other, 2-3 the same form
        OOP source = (kind == 0) ? OOP_NIL : (kind == 1) ? _MakeForm(_RandomIn(1,80),_RandomIn(1,12)) : dest;
        OOP halftone = OOP_NIL;
        if (_Random(3) == 0) halftone = _MakeForm(16,16);
        OOP bb = OMAllocate(OOP_CLASS_ARRAY,14,OM_FLAG_POINTERS);
        int v[14] = { 0,0,0,_Random(16),_RandomIn(-20,90),_RandomIn(-6,14),_RandomIn(0,90),_RandomIn(0,14),
                      _RandomIn(-20,90),_RandomIn(-6,14),_RandomIn(-20,90),_RandomIn(-6,14),_RandomIn(0,110),_RandomIn(0,20) };
        OMStorePointer(bb,0,dest);OMStorePointer(bb,1,source);OMStorePointer(bb,2,halftone);
        for (int i = 3;i < 14;i++) OMStorePointer(bb,i,OMIntegerObject(v[i]));
        snprintf(text,sizeof(text),"case %d dest %d %d source %s",c,dw,dh,kind == 0 ? "none" : kind == 1 ? "other" : "same");
        _Print(text);
        if (kind == 1) {
            snprintf(text,sizeof(text)," %d %d",OMIntegerValue(OMFetchPointer(source,1)),OMIntegerValue(OMFetchPointer(source,2)));
            _Print(text);
        }
        _Print(" values");
        for (int i = 3;i < 14;i++) { snprintf(text,sizeof(text)," %d",v[i]);_Print(text); }
        _Print("\n");
        _PrintBits("before",dest);
        if (kind == 1) _PrintBits("source",source);
        if (halftone != OOP_NIL) _PrintBits("halftone",halftone);
        bool ok = BBCopyBits(bb);
        _Print(ok ? "" : "failed\n");
        _PrintBits("after",dest);
        omMemoryUsed = mark;                                                        // Forget them
        OMFree(bb);_FreeForm(dest);
        if (kind == 1) _FreeForm(source);
        if (halftone != OOP_NIL) _FreeForm(halftone);
    }
}
