// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      objmem_module.h
//      Purpose :   Smalltalk-80 object memory : the object table, object space, the image.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      documents/development/image-format.md describes the file and the object table ; vm.md
//      the objects. Object space is held as 16-bit words in the host's order (both the PC
//      and the ESP32-P4 are little-endian). Byte objects keep their bytes in the file's
//      order (high byte of each word first), so byte n of an object is host byte (n ^ 1) of
//      its fields : nothing needs converting when the image is loaded, other than the words.
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef uint16_t OOP;                                                               // An object pointer or SmallInteger

#define OM_MAX_OBJECTS      (32768)                                                 // OOPs are even 16-bit : 32768 entries.
#define OM_MAX_WORDS        (1024*1024)                                             // 20-bit word addresses.

#define OM_FLAG_ODD         (0x80)                                                  // Object table bits (word 0, low byte) :
#define OM_FLAG_POINTERS    (0x40)                                                  // odd length, pointer fields, free entry.
#define OM_FLAG_FREE        (0x20)
#define OM_FLAG_EXPOSED     (0x08)                                                  // (VM only, not saved) a context
                                                                                    // something else may refer to

//
//      Fixed OOPs (image-format.md)
//
#define OOP_NIL                         (0x0002)
#define OOP_FALSE                       (0x0004)
#define OOP_TRUE                        (0x0006)
#define OOP_SCHEDULER_ASSOCIATION       (0x0008)
#define OOP_CLASS_METACLASS             (0x003C)
#define OOP_CLASS_SMALLINTEGER          (0x000C)
#define OOP_CLASS_STRING                (0x000E)
#define OOP_CLASS_ARRAY                 (0x0010)
#define OOP_SMALLTALK_ASSOCIATION       (0x0012)
#define OOP_CLASS_FLOAT                 (0x0014)
#define OOP_CLASS_METHODCONTEXT         (0x0016)
#define OOP_CLASS_BLOCKCONTEXT          (0x0018)
#define OOP_CLASS_POINT                 (0x001A)
#define OOP_CLASS_LARGEPOSITIVEINTEGER  (0x001C)
#define OOP_CLASS_DISPLAYBITMAP         (0x001E)
#define OOP_CLASS_MESSAGE               (0x0020)
#define OOP_CLASS_COMPILEDMETHOD        (0x0022)
#define OOP_CLASS_SEMAPHORE             (0x0026)
#define OOP_CLASS_CHARACTER             (0x0028)
#define OOP_SELECTOR_DOESNOTUNDERSTAND  (0x002A)
#define OOP_SELECTOR_CANNOTRETURN       (0x002C)
#define OOP_SPECIAL_SELECTORS           (0x0030)
#define OOP_CHARACTER_TABLE             (0x0032)
#define OOP_SELECTOR_MUSTBEBOOLEAN      (0x0034)
#define OOP_CLASS_SYMBOL                (0x0038)

//
//      The object memory's state. omLocation and omFlags are indexed by OOP / 2.
//
extern uint16_t *omMemory;                                                          // Object space, words, host order
extern uint32_t omMemoryUsed;                                                       // Words in use (the next free word)
extern uint32_t omMemorySize;                                                       // Words allocated
extern uint32_t *omLocation;                                                        // Word address of each object
extern uint8_t *omFlags;                                                            // Its object table flags
extern uint8_t *omCounts;                                                           // Its reference count (kept for the file)
extern uint32_t omTableEntries;                                                     // Object table entries in use (OOP / 2 < this)

//
//      Integers
//
static inline bool OMIsInteger(OOP p)          { return (p & 1) != 0; }
static inline int OMIntegerValue(OOP p)        { return ((int16_t)p) >> 1; }
static inline OOP OMIntegerObject(int v)       { return (OOP)((v << 1) | 1); }
static inline bool OMIsIntegerValue(int v)     { return v >= -16384 && v <= 16383; }

//
//      Object table and fields. The header is two words : size (with the header) and class.
//
static inline uint16_t *OMObject(OOP p)        { return omMemory + omLocation[p >> 1]; }
static inline bool OMIsFree(OOP p)             { return (omFlags[p >> 1] & OM_FLAG_FREE) != 0; }
static inline bool OMHasPointers(OOP p)        { return (omFlags[p >> 1] & OM_FLAG_POINTERS) != 0; }
static inline bool OMIsExposed(OOP p)          { return (omFlags[p >> 1] & OM_FLAG_EXPOSED) != 0; }
static inline void OMSetExposed(OOP p)         { omFlags[p >> 1] |= OM_FLAG_EXPOSED; }
static inline bool OMIsOdd(OOP p)              { return (omFlags[p >> 1] & OM_FLAG_ODD) != 0; }
static inline uint32_t OMSize(OOP p)           { return OMObject(p)[0]; }
static inline uint32_t OMWordLength(OOP p)     { return OMObject(p)[0] - 2; }
static inline uint32_t OMByteLength(OOP p)     { return (OMObject(p)[0] - 2) * 2 - (OMIsOdd(p) ? 1 : 0); }
static inline OOP OMClassOf(OOP p)             { return OMIsInteger(p) ? OOP_CLASS_SMALLINTEGER : OMObject(p)[1]; }
static inline OOP OMFetchPointer(OOP p,int i)  { return OMObject(p)[2 + i]; }
static inline void OMStorePointer(OOP p,int i,OOP v) { OMObject(p)[2 + i] = v; }
static inline uint16_t OMFetchWord(OOP p,int i)      { return OMObject(p)[2 + i]; }
static inline void OMStoreWord(OOP p,int i,uint16_t v) { OMObject(p)[2 + i] = v; }
static inline uint8_t OMFetchByte(OOP p,int i)       { return ((uint8_t *)(OMObject(p) + 2))[i ^ 1]; }
static inline void OMStoreByte(OOP p,int i,uint8_t v) { ((uint8_t *)(OMObject(p) + 2))[i ^ 1] = v; }

bool OMLoadImage(char *fileName);                                                   // Load an image file : false on error
bool OMClear(void);                                                                 // Nothing in it, for tests
const char *OMError(void);                                                          // and why
int OMCheck(bool verbose);                                                          // Integrity check : the number of errors
uint32_t OMCountObjects(void);                                                      // Objects in use
uint32_t OMChecksum(void);                                                          // Checksum of the objects, as stimage.py's
char *OMSymbolText(OOP p,char *buffer,int size);                                    // A Symbol's (or String's) text, or NULL
OOP OMAllocate(OOP classOop,uint32_t fieldWords,uint8_t flags);                      // New object (nil or 0 filled) : 0 if no room
void OMFree(OOP p);                                                                 // Free its object table entry
OOP OMInstanceAfter(OOP p,OOP classOop);                                            // Next instance after p (0 : first), or nil
void OMSwapPointers(OOP a,OOP b);                                                   // become:
bool OMIsValid(OOP p);                                                              // SmallInteger or an object in use
bool OMSaveImage(char *fileName);                                                   // Write an image (compact first)
OOP OMGlobalValue(const char *name);                                               // Smalltalk at: name (0 if none)
OOP OMDictionaryAt(OOP dictionary,const char *name);
void OMExposeAll(OOP classOop);
extern void (*omBeforeMove)(void);                                                  // Called before objects move (compaction, loading)
uint32_t OMCollectGarbage(OOP *roots,int count,bool compact);                    // Collect : the number freed
extern uint32_t omObjectCount;                                                      // Objects in use
