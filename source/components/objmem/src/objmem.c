// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      objmem.c
//      Purpose :   Smalltalk-80 object memory : loading the image, the integrity check.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "stpc.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

uint16_t *omMemory = NULL;
uint32_t omMemoryUsed = 0,omMemorySize = 0;
void (*omBeforeMove)(void) = NULL;
uint32_t *omLocation = NULL;
uint8_t *omFlags = NULL;
uint8_t *omCounts = NULL;
uint32_t omTableEntries = 0;
uint32_t omObjectCount = 0;

#define READ_CHUNK  (16384)                                                         // Bytes read at a time

/**
 * @brief      Allocate memory the VM uses all the time. On the board it is asked for from
 *             the on-chip SRAM first (faster than the PSRAM), then from anywhere.
 *
 * @param[in]  bytes  The size
 *
 * @return     The memory, zeroed, or NULL.
 */
static void *_AllocateFast(uint32_t bytes) {
    #ifndef RUNTIME
    void *p = heap_caps_calloc(1,bytes,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (p != NULL) return p;
    #endif
    return calloc(1,bytes);
}

/**
 * @brief      Allocate the object memory, at its largest, once.
 *
 * @return     false if there is not enough memory.
 */
static bool _Allocate(void) {
    if (omMemory != NULL) return true;
    omMemorySize = OM_MAX_WORDS;
    omMemory = calloc(omMemorySize,sizeof(uint16_t));                               // 2MB : PSRAM on the board.
    omLocation = _AllocateFast(OM_MAX_OBJECTS * sizeof(uint32_t));                   // Indexed by OOP / 2.
    omFlags = _AllocateFast(OM_MAX_OBJECTS);
    omCounts = calloc(OM_MAX_OBJECTS,1);
    if (omMemory == NULL || omLocation == NULL || omFlags == NULL || omCounts == NULL) {
        LOG("Not enough memory for the object memory");
        return false;
    }
    return true;
}

/**
 * @brief      Read bytes from a file, as many as asked for, in pieces.
 *
 * @return     true if all were read.
 */
static bool _ReadAll(int32_t handle,void *data,uint32_t size) {
    uint8_t *p = data;
    while (size > 0) {
        uint32_t n = size > READ_CHUNK ? READ_CHUNK : size;
        if (FSRead(handle,p,n) != (int32_t)n) return false;
        p += n;size -= n;
    }
    return true;
}

static char omError[128] = "";
const char *OMError(void) { return omError; }

static bool _Fail(const char *format,...) {                                         // Why it can't be loaded : false
    va_list args;
    va_start(args,format);
    vsnprintf(omError,sizeof(omError),format,args);
    va_end(args);
    LOG("%s",omError);
    return false;
}

/**
 * @brief      Load an image file (image-format.md) from the storage.
 *
 * @param      fileName  The file
 *
 * @return     true if it loaded and its object table is consistent with its object space.
 */
bool OMLoadImage(char *fileName) {
    if (omBeforeMove != NULL) omBeforeMove();
    if (!_Allocate()) return _Fail("There isn't enough memory");
    int32_t h = FSOpen(fileName);
    if (h < 0) return _Fail("%s isn't there",fileName);
    uint8_t header[8];
    if (!_ReadAll(h,header,8)) { FSClose(h);return _Fail("%s is too short to be an image",fileName); }
    uint32_t spaceWords = (header[0] << 24) | (header[1] << 16) | (header[2] << 8) | header[3];
    uint32_t tableWords = (header[4] << 24) | (header[5] << 16) | (header[6] << 8) | header[7];
    if (spaceWords == 0 || tableWords == 0 || spaceWords > omMemorySize || tableWords > OM_MAX_OBJECTS * 2 || (tableWords & 1) != 0) {
        FSClose(h);
        return _Fail("%s isn't a Smalltalk-80 image",fileName);
    }
    //
    //      Object space, from byte 512 : words, swapped into the host's order.
    //
    FSSeek(h,512);
    if (!_ReadAll(h,omMemory,spaceWords * 2)) { FSClose(h);return _Fail("%s isn't all there",fileName); }
    for (uint32_t i = 0;i < spaceWords;i++) omMemory[i] = (uint16_t)((omMemory[i] << 8) | (omMemory[i] >> 8));
    omMemoryUsed = spaceWords;
    //
    //      The object table, from the next 512 byte boundary : two words an entry.
    //
    FSSeek(h,(512 + spaceWords * 2 + 511) / 512 * 512);
    uint8_t *table = malloc(tableWords * 2);
    if (table == NULL || !_ReadAll(h,table,tableWords * 2)) {
        FSClose(h);free(table);return _Fail("%s isn't all there",fileName);
    }
    FSClose(h);
    omTableEntries = tableWords / 2;
    for (uint32_t i = 0;i < OM_MAX_OBJECTS;i++) {                                   // Entries beyond the table : free
        omFlags[i] = OM_FLAG_FREE;omLocation[i] = 0;omCounts[i] = 0;
    }
    bool ok = true;
    for (uint32_t i = 0;i < omTableEntries;i++) {
        uint8_t *e = table + i * 4;
        omCounts[i] = e[0];                                                         // Bits 0-7 : the count
        omFlags[i] = e[1] & (OM_FLAG_ODD | OM_FLAG_POINTERS | OM_FLAG_FREE);        // O, P, F
        omLocation[i] = ((e[1] & 0x0F) << 16) | (e[2] << 8) | e[3];                 // Segment, location : 20 bits
        if (!(omFlags[i] & OM_FLAG_FREE) &&
                (omLocation[i] + 2 > spaceWords || omLocation[i] + omMemory[omLocation[i]] > spaceWords)) {
            if (ok) LOG("OOP %04X : outside object space",(unsigned)(i * 2));
            ok = false;
        }
    }
    omFlags[0] = OM_FLAG_FREE;                                                      // OOP 0 is never an object.
    free(table);
    omObjectCount = OMCountObjects();
    return ok || _Fail("%s is damaged",fileName);
}

/**
 * @brief      Have an object memory with nothing in it, for tests with no image.
 */
bool OMClear(void) {
    if (!_Allocate()) return false;
    memset(omFlags,OM_FLAG_FREE,OM_MAX_OBJECTS);
    omMemoryUsed = omObjectCount = 0;
    omTableEntries = 256;                                                           // (Past those that the interpreter knows)
    for (int i = 0;i < 256;i++) omFlags[i] = 0;
    return true;
}

/**
 * @brief      Is p a reference to a live object, or a SmallInteger ?
 */
static bool _IsValid(OOP p) {
    return OMIsInteger(p) || (p != 0 && (p >> 1) < omTableEntries && !OMIsFree(p));
}

/**
 * @brief      Integrity check : every object inside object space with a valid class, and
 *             every pointer field (and every CompiledMethod's header and literals) a
 *             SmallInteger or a live object.
 *
 * @param[in]  verbose  Log each error (the first 20)
 *
 * @return     The number of errors.
 */
int OMCheck(bool verbose) {
    int errors = 0;
    for (uint32_t i = 1;i < omTableEntries;i++) {
        OOP p = i * 2;
        if (OMIsFree(p)) continue;
        if (omLocation[i] + 2 > omMemoryUsed || OMSize(p) < 2 || omLocation[i] + OMSize(p) > omMemoryUsed) {
            if (verbose && errors < 20) LOG("%04X : bad location or size",p);
            errors++;continue;
        }
        OOP c = OMClassOf(p);
        if (OMIsInteger(c) || !_IsValid(c)) {
            if (verbose && errors < 20) LOG("%04X : bad class %04X",p,c);
            errors++;continue;
        }
        uint32_t n = 0;
        if (OMHasPointers(p)) {
            n = OMWordLength(p);
        } else if (c == OOP_CLASS_COMPILEDMETHOD) {
            n = 1 + ((OMFetchWord(p,0) >> 1) & 63);                                  // Header and literals (vm.md)
        }
        for (uint32_t f = 0;f < n;f++) {
            if (!_IsValid(OMFetchPointer(p,f))) {
                if (verbose && errors < 20) LOG("%04X : field %u is %04X",p,(unsigned)f,OMFetchPointer(p,f));
                errors++;
            }
        }
    }
    return errors;
}

/**
 * @return     The number of objects in use.
 */
uint32_t OMCountObjects(void) {
    uint32_t n = 0;
    for (uint32_t i = 1;i < omTableEntries;i++) if (!(omFlags[i] & OM_FLAG_FREE)) n++;
    return n;
}

/**
 * @brief      A checksum of every object (its OOP, class, size and fields, as the 16-bit
 *             values in the file), the same as stimage.py's : so the loader can be compared
 *             with the inspector.
 *
 * @return     The checksum.
 */
uint32_t OMChecksum(void) {
    uint32_t h = 0;
    for (uint32_t i = 1;i < omTableEntries;i++) {
        if (omFlags[i] & OM_FLAG_FREE) continue;
        uint16_t *o = omMemory + omLocation[i];
        h = h * 31 + i * 2;
        for (uint32_t w = 0;w < o[0];w++) h = h * 31 + o[w];                        // Size, class, fields
    }
    return h;
}

/**
 * @brief      The text of a Symbol or String, for logging.
 *
 * @return     buffer, or NULL if p is neither.
 */
char *OMSymbolText(OOP p,char *buffer,int size) {
    if (OMIsInteger(p) || !_IsValid(p)) return NULL;
    OOP c = OMClassOf(p);
    if (c != OOP_CLASS_SYMBOL && c != OOP_CLASS_STRING) return NULL;
    int n = OMByteLength(p);
    if (n > size - 1) n = size - 1;
    for (int i = 0;i < n;i++) buffer[i] = OMFetchByte(p,i);
    buffer[n] = '\0';
    return buffer;
}

// *******************************************************************************************
//
//                                      Allocation
//
// *******************************************************************************************

static uint32_t freeHint = 1;                                                       // Where to look for a free entry

/**
 * @brief      Make a new object : the next free object table entry, and its words at the
 *             end of object space. (Garbage collection : stage 5.)
 *
 * @param[in]  classOop    Its class
 * @param[in]  fieldWords  Its length in words, without the header
 * @param[in]  flags       OM_FLAG_POINTERS and/or OM_FLAG_ODD
 *
 * @return     The OOP, or 0 if there is no room.
 */
OOP OMAllocate(OOP classOop,uint32_t fieldWords,uint8_t flags) {
    if (fieldWords + 2 > 0xFFFF) return 0;                                          // The size word is 16 bits.
    if (omMemoryUsed + fieldWords + 2 > omMemorySize) return 0;
    uint32_t i = freeHint;
    while (i < omTableEntries && !(omFlags[i] & OM_FLAG_FREE)) i++;
    if (i >= omTableEntries) {                                                      // None free : grow the table.
        if (omTableEntries >= OM_MAX_OBJECTS) {
            for (i = 1;i < omTableEntries && !(omFlags[i] & OM_FLAG_FREE);i++) {}
            if (i >= omTableEntries) return 0;
        } else {
            i = omTableEntries++;
        }
    }
    freeHint = i + 1;
    omObjectCount++;
    omFlags[i] = flags;
    omCounts[i] = 1;
    omLocation[i] = omMemoryUsed;
    uint16_t *o = omMemory + omMemoryUsed;
    omMemoryUsed += fieldWords + 2;
    o[0] = fieldWords + 2;o[1] = classOop;
    uint16_t fill = (flags & OM_FLAG_POINTERS) ? OOP_NIL : 0;
    for (uint32_t w = 0;w < fieldWords;w++) o[2 + w] = fill;
    return (OOP)(i * 2);
}

/**
 * @brief      Free an object table entry (the collector, and failed allocations).
 */
void OMFree(OOP p) {
    if (!(omFlags[p >> 1] & OM_FLAG_FREE)) omObjectCount--;
    omFlags[p >> 1] = OM_FLAG_FREE;
    omLocation[p >> 1] = 0;omCounts[p >> 1] = 0;
    if ((uint32_t)(p >> 1) < freeHint) freeHint = p >> 1;
}

/**
 * @brief      The first instance of a class after p (in OOP order), for someInstance (p = 0)
 *             and nextInstance.
 *
 * @return     The instance, or OOP_NIL if there are no more.
 */
OOP OMInstanceAfter(OOP p,OOP classOop) {
    for (uint32_t i = (p >> 1) + 1;i < omTableEntries;i++) {
        if (!(omFlags[i] & OM_FLAG_FREE) && omMemory[omLocation[i] + 1] == classOop) return (OOP)(i * 2);
    }
    return OOP_NIL;
}

/**
 * @brief      become: : the two objects exchange their object table entries, so every
 *             reference to one is now a reference to the other.
 */
void OMSwapPointers(OOP a,OOP b) {
    uint32_t l = omLocation[a >> 1];omLocation[a >> 1] = omLocation[b >> 1];omLocation[b >> 1] = l;
    uint8_t f = omFlags[a >> 1];omFlags[a >> 1] = omFlags[b >> 1];omFlags[b >> 1] = f;
    uint8_t c = omCounts[a >> 1];omCounts[a >> 1] = omCounts[b >> 1];omCounts[b >> 1] = c;
}

/**
 * @brief      Is p a SmallInteger, or the OOP of an object in use ?
 */
bool OMIsValid(OOP p) {
    return _IsValid(p);
}

/**
 * @brief      Smalltalk at: name : the value of a global, by searching the system
 *             dictionary's associations (slow : for start-up and the like).
 *
 * @return     Its value, 0 if there is no such global.
 */
OOP OMGlobalValue(const char *name) {
    return OMDictionaryAt(OMFetchPointer(OOP_SMALLTALK_ASSOCIATION,1),name);
}

/**
 * @brief      The value for a Symbol key in a dictionary of Associations (Smalltalk, or a
 *             pool such as TextConstants), by name.
 *
 * @return     The value, or 0 if it is not there.
 */
OOP OMDictionaryAt(OOP dictionary,const char *name) {
    if (OMIsInteger(dictionary) || dictionary == OOP_NIL || !OMHasPointers(dictionary)) return 0;
    uint32_t n = OMWordLength(dictionary);
    char text[64];
    for (uint32_t i = 0;i < n;i++) {
        OOP a = OMFetchPointer(dictionary,i);
        if (OMIsInteger(a) || a == OOP_NIL || !OMHasPointers(a) || OMWordLength(a) < 2) continue;
        char *s = OMSymbolText(OMFetchPointer(a,0),text,sizeof(text));
        if (s != NULL && strcmp(s,name) == 0) return OMFetchPointer(a,1);
    }
    return 0;
}

/**
 * @brief      Write the object memory as an image file, in the format OMLoadImage reads
 *             (image-format.md) : to a temporary file first, which then replaces the old.
 *             The object space should be compact (a collection first) : it is written
 *             from word 0 to omMemoryUsed.
 *
 * @return     true if it was written.
 */
bool OMSaveImage(char *fileName) {
    char temporary[FS_MAXFILENAMESIZE + 8];
    if (strlen(fileName) + 4 > FS_MAXFILENAMESIZE) return false;
    snprintf(temporary,sizeof(temporary),"%s.new",fileName);
    if (omMemoryUsed > 0xFFFFF) { LOG("Object space too large for 20 bit addresses");return false; }
    int32_t e = FSCreate(temporary);
    int32_t h = (e < 0) ? e : FSOpen(temporary);
    if (h < 0) { LOG("Can't create %s (%d)",temporary,(int)h);return false; }
    static uint8_t buffer[1024];
    bool ok = true;
    uint32_t spaceWords = omMemoryUsed,tableWords = omTableEntries * 2;
    memset(buffer,0,512);                                                           // The header : two sizes
    buffer[0] = spaceWords >> 24;buffer[1] = spaceWords >> 16;buffer[2] = spaceWords >> 8;buffer[3] = spaceWords;
    buffer[4] = tableWords >> 24;buffer[5] = tableWords >> 16;buffer[6] = tableWords >> 8;buffer[7] = tableWords;
    ok = FSWrite(h,buffer,512) == 512;
    for (uint32_t i = 0;i < spaceWords && ok;i += 512) {                            // Object space, big-endian
        uint32_t n = (spaceWords - i < 512) ? spaceWords - i : 512;
        for (uint32_t j = 0;j < n;j++) { buffer[j * 2] = omMemory[i + j] >> 8;buffer[j * 2 + 1] = omMemory[i + j] & 0xFF; }
        ok = FSWrite(h,buffer,n * 2) == (int32_t)(n * 2);
    }
    uint32_t pad = (512 - (spaceWords * 2) % 512) % 512;                            // To the next 512 bytes
    memset(buffer,0,512);
    if (ok && pad > 0) ok = FSWrite(h,buffer,pad) == (int32_t)pad;
    for (uint32_t i = 0;i < omTableEntries && ok;i += 256) {                        // The object table
        uint32_t n = (omTableEntries - i < 256) ? omTableEntries - i : 256;
        for (uint32_t j = 0;j < n;j++) {
            uint32_t k = i + j;
            uint8_t *b = buffer + j * 4;
            if (omFlags[k] & OM_FLAG_FREE) { b[0] = 0;b[1] = OM_FLAG_FREE;b[2] = b[3] = 0;continue; }
            uint32_t a = omLocation[k];
            b[0] = omCounts[k];
            b[1] = (omFlags[k] & (OM_FLAG_ODD | OM_FLAG_POINTERS)) | ((a >> 16) & 0x0F);
            b[2] = (a >> 8) & 0xFF;b[3] = a & 0xFF;
        }
        ok = FSWrite(h,buffer,n * 4) == (int32_t)(n * 4);
    }
    if (FSClose(h) < 0) ok = false;
    if (!ok) { LOG("Can't write %s",temporary);FSDelete(temporary);return false; }
    FSDelete(fileName);                                                             // Replace the old one
    if (FSRename(temporary,fileName) < 0) { LOG("Can't rename %s",temporary);return false; }
    return true;
}

/**
 * @brief      Mark every instance of a class exposed (the contexts an image is loaded
 *             with : something in it may refer to any of them).
 */
void OMExposeAll(OOP classOop) {
    for (uint32_t i = 1;i < omTableEntries;i++) {
        if (!(omFlags[i] & OM_FLAG_FREE) && omMemory[omLocation[i] + 1] == classOop) omFlags[i] |= OM_FLAG_EXPOSED;
    }
}
