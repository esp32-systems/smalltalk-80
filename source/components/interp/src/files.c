// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      files.c
//      Purpose :   Files on the host's storage (primitives 150-159, our own : primitives.md,
//                  Files) and the snapshot (97).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
//      The image has no file system of its own (its only one drives an Alto disk), so
//      source/image/HostFiles.st adds HostFile, HostFilePage and HostFileDirectory,
//      subclasses of the image's File, FilePage and FileDirectory, on these primitives.
//      A file is a host file, by name, in the image's own directory ; it is read and
//      written in 512 byte pages, page n at byte (n - 1) * 512.
//
//      150 HostFileDirectory>>primNameAt: n             the n'th file's name, or nil
//      151 HostFile>>primSize: name                     its size in bytes, or nil
//      152 HostFile>>primRead: name page: n into: bytes     bytes read (0-512)
//      153 HostFile>>primWrite: name page: n from: bytes size: count
//      154 HostFile>>primTruncate: name size: bytes
//      155 HostFileDirectory>>primCreate: name          a new empty file (replacing any)
//      156 HostFileDirectory>>primDelete: name
//      157 HostFileDirectory>>primRename: old to: new
//      158 String class>>fromHostFile: name             the whole file as a String, LF as CR (bootstrap)
//      159 HostFile>>primSnapshotName: name             the snapshot is written to this file
//
// *******************************************************************************************
// *******************************************************************************************

#include <string.h>
#include <strings.h>
#include "interp_local.h"

#define PAGE_SIZE   (512)
#define ORIGINAL    "VirtualImage"                                                  // Xerox's image. It is never written over :
#define INSTEAD     "snapshot.im"                                                   // it is saved as this

OOP positive32BitIntegerFor(uint32_t value);

static char directory[FS_MAXFILENAMESIZE + 1] = "/";                                // The image's : all the files are in it
static char imageFile[FS_MAXFILENAMESIZE + 1] = ORIGINAL;                           // Where snapshots go, in it
static char savedName[FS_MAXFILENAMESIZE + 1] = "";                                 // INTSavedName()
static char cachedName[FS_MAXFILENAMESIZE + 1] = "";                               // The file left open
static int32_t cachedHandle = -1;
static void _Close(void);

/**
 * @brief      The image that was loaded. Its directory is where all the files are, and a snapshot is written over it
 *             (unless it is Xerox's), or as the name that the image gives.
 *
 * @param[in]  name  With its directory
 */
void INTSetImageName(const char *name) {
    const char *slash = strrchr(name,'/');
    const int n = (slash == NULL) ? 0 : slash - name;
    _Close();
    snprintf(directory,sizeof(directory),"%.*s",(n == 0) ? 1 : n,(n == 0) ? "/" : name);
    snprintf(imageFile,sizeof(imageFile),"%s",(slash == NULL) ? name : slash + 1);
}

// *******************************************************************************************
//
//                                         Helpers
//
// *******************************************************************************************

/**
 * @brief      A name in the image's directory, as the storage has it.
 */
static bool _Path(const char *name,char *path) {
    const char *join = (directory[1] == '\0') ? "" : "/";
    if (strlen(directory) + strlen(name) + 6 > FS_MAXFILENAMESIZE) return false;    // (5 for ".new" and "/")
    strcpy(path,directory);strcat(path,join);strcat(path,name);
    return true;
}

/**
 * @brief      A String or Symbol as a file name, with the directory : false if it is not one, or too long.
 */
static bool _Name(OOP s,char *path) {
    char name[FS_MAXFILENAMESIZE + 1];
    if (OMIsInteger(s) || (OMClassOf(s) != OOP_CLASS_STRING && OMClassOf(s) != OOP_CLASS_SYMBOL)) return false;
    int n = OMByteLength(s);
    if (n < 1 || n > FS_MAXFILENAMESIZE - 5) return false;
    for (int i = 0;i < n;i++) {
        name[i] = OMFetchByte(s,i);
        if (name[i] == '\0' || name[i] == '/' || name[i] == '\\') return false;    // No directories
    }
    name[n] = '\0';
    return _Path(name,path);
}

//
//      The same, for something that will change the file : Xerox's image can only be read.
//
static bool _NameToChange(OOP s,char *path) {
    char original[FS_MAXFILENAMESIZE + 1];
    return _Name(s,path) && _Path(ORIGINAL,original) && strcasecmp(path,original) != 0;
}

static bool _Unsigned(OOP p,uint32_t *v) {                                         // SmallInteger or LargePositiveInteger
    if (OMIsInteger(p)) { *v = OMIntegerValue(p);return OMIntegerValue(p) >= 0; }
    if (OMClassOf(p) != OOP_CLASS_LARGEPOSITIVEINTEGER || OMByteLength(p) > 4) return false;
    *v = 0;
    for (int i = OMByteLength(p) - 1;i >= 0;i--) *v = (*v << 8) | OMFetchByte(p,i);
    return true;
}

static bool _IsBytes(OOP p) {
    return !OMIsInteger(p) && !OMHasPointers(p) && OMClassOf(p) != OOP_CLASS_COMPILEDMETHOD;
}

static void _Close(void) {
    if (cachedHandle >= 0) FSClose(cachedHandle);
    cachedHandle = -1;cachedName[0] = '\0';
}

/**
 * @brief      A handle on a file, opened if it is not the one open now.
 */
static int32_t _Open(char *name) {
    if (cachedHandle >= 0 && strcmp(name,cachedName) == 0) return cachedHandle;
    _Close();
    int32_t h = FSOpen(name);
    if (h >= 0) { cachedHandle = h;strcpy(cachedName,name); }
    return h;
}

/**
 * @return     The size of a file, or -1 if there is none.
 */
static int32_t _Size(char *name) {
    _Close();                                                                       // (Written data is on the card)
    FSOBJECTINFO info;
    return (FSStatus(name,&info) < 0 || info.isDirectory) ? -1 : (int32_t)info.size;
}

/**
 * @brief      Cut a file to its first n bytes : by copying them to a new file.
 */
static bool _Truncate(char *name,uint32_t n) {
    char temporary[FS_MAXFILENAMESIZE + 8];                                         // (Names are shorter : _Name)
    static uint8_t buffer[PAGE_SIZE];
    _Close();
    snprintf(temporary,sizeof(temporary),"%s.cut",name);
    int32_t from = FSOpen(name);
    if (from < 0) return false;
    int32_t e = FSCreate(temporary);
    int32_t to = (e < 0) ? e : FSOpen(temporary);
    if (to < 0) { FSClose(from);return false; }
    bool ok = true;
    for (uint32_t done = 0;done < n && ok;) {
        uint32_t count = (n - done < PAGE_SIZE) ? n - done : PAGE_SIZE;
        int32_t got = FSRead(from,buffer,count);
        if (got <= 0) break;
        ok = FSWrite(to,buffer,got) == got;
        done += got;
    }
    FSClose(from);
    if (FSClose(to) < 0 || !ok) { FSDelete(temporary);return false; }
    return FSDelete(name) >= 0 && FSRename(temporary,name) >= 0;
}

// *******************************************************************************************
//
//                                       Primitives
//
// *******************************************************************************************

/**
 * @brief      The n'th file in the directory (files only), from 1.
 */
static OOP _NameAt(int n) {
    _Close();
    int32_t d = FSOpenDirectory(directory);
    if (d < 0) return OOP_NIL;
    FSOBJECTINFO info;
    OOP r = OOP_NIL;
    while (FSReadDirectory(d,&info) >= 0) {
        if (info.isDirectory || info.name[0] == '.') continue;
        if (--n == 0) {
            int len = strlen(info.name);
            r = instantiateBytes(OOP_CLASS_STRING,len);
            for (int i = 0;i < len;i++) OMStoreByte(r,i,info.name[i]);
            break;
        }
    }
    FSCloseDirectory(d);
    return r;
}

static void _ReadPage(void) {                                                       // name page: n into: bytes
    char name[FS_MAXFILENAMESIZE + 1];
    OOP bytes = stackValue(0),page = stackValue(1);
    if (!_Name(stackValue(2),name) || !OMIsInteger(page) || OMIntegerValue(page) < 1 || !_IsBytes(bytes)
                                                        || OMByteLength(bytes) < PAGE_SIZE) { primitiveFail();return; }
    int32_t h = _Open(name);
    if (h < 0 || FSSeek(h,(OMIntegerValue(page) - 1) * PAGE_SIZE) < 0) { primitiveFail();return; }
    static uint8_t buffer[PAGE_SIZE];
    int32_t got = FSRead(h,buffer,PAGE_SIZE);
    if (got < 0) got = 0;                                                           // (End of file)
    for (int i = 0;i < got;i++) OMStoreByte(bytes,i,buffer[i]);
    pop(4);push(OMIntegerObject(got));
}

static void _WritePage(void) {                                                      // name page: n from: bytes size: count
    char name[FS_MAXFILENAMESIZE + 1];
    OOP count = stackValue(0),bytes = stackValue(1),page = stackValue(2);
    if (!_NameToChange(stackValue(3),name) || !OMIsInteger(page) || OMIntegerValue(page) < 1 || !_IsBytes(bytes) ||
        !OMIsInteger(count) || OMIntegerValue(count) < 0 || OMIntegerValue(count) > PAGE_SIZE ||
        OMIntegerValue(count) > (int)OMByteLength(bytes)) { primitiveFail();return; }
    int32_t h = _Open(name);
    if (h < 0 || FSSeek(h,(OMIntegerValue(page) - 1) * PAGE_SIZE) < 0) { primitiveFail();return; }
    static uint8_t buffer[PAGE_SIZE];
    int n = OMIntegerValue(count);
    for (int i = 0;i < n;i++) buffer[i] = OMFetchByte(bytes,i);
    if (FSWrite(h,buffer,n) != n) { primitiveFail();return; }
    pop(4);                                                                         // Answer the receiver
}

/**
 * @brief      The whole of a file as a String (for the bootstrap : fileIn without files).
 */
static void _WholeFile(void) {
    char name[FS_MAXFILENAMESIZE + 1];
    if (!_Name(stackValue(0),name)) { primitiveFail();return; }
    int32_t size = _Size(name);
    if (size < 0 || size > 60000) { primitiveFail();return; }
    OOP s = instantiateBytes(OOP_CLASS_STRING,size);
    int32_t h = _Open(name);
    if (h < 0) { primitiveFail();return; }
    static uint8_t buffer[PAGE_SIZE];
    for (int32_t done = 0;done < size;) {
        int32_t got = FSRead(h,buffer,PAGE_SIZE);
        if (got <= 0) break;
        for (int i = 0;i < got && done + i < size;i++)                             // (LF to CR : Smalltalk's line end)
            OMStoreByte(s,done + i,buffer[i] == '\n' ? '\r' : buffer[i]);
        done += got;
    }
    _Close();
    pop(2);push(s);
}

/**
 * @brief      The snapshot (97) : collect, store the active context in its process, and
 *             write the image. The image written resumes with the receiver as the
 *             primitive's answer ; the running system gets nil (snapshotAs:thenQuit: tells
 *             them apart this way).
 */
static void _Snapshot(void) {
    if (!INTSnapshot(imageFile)) { primitiveFail();return; }                        // (Which won't be over Xerox's)
    pop(1);push(OOP_NIL);
}

//
//      Saving from the system menu : the image's own save, run by a process (HostFiles.st)
//      waiting on the global SaveRequests, which the VM signals. 160 answers the prefix.
//
static char savePrefix[FS_MAXFILENAMESIZE + 1] = "snapshot";

/**
 * @brief      Ask the image to save itself, as prefix.im (Smalltalk snapshotAs:thenQuit:).
 *
 * @return     false if it can't : HostFiles.st has not been filed in.
 */
bool INTRequestSave(const char *prefix) {
    if (!INTCanSave() || strlen(prefix) > FS_MAXFILENAMESIZE - 3) return false;
    strcpy(savePrefix,prefix);
    INTAsynchronousSignal(OMGlobalValue("SaveRequests"));
    return true;
}

bool INTCanSave(void) {
    OOP s = OMGlobalValue("SaveRequests");
    return s != 0 && !OMIsInteger(s) && s != OOP_NIL && OMClassOf(s) == OOP_CLASS_SEMAPHORE;
}

static OOP _SavePrefix(void) {
    int len = strlen(savePrefix);
    OOP r = instantiateBytes(OOP_CLASS_STRING,len);
    for (int i = 0;i < len;i++) OMStoreByte(r,i,savePrefix[i]);
    return r;
}

/**
 * @brief      Write the image as it is, between bytecodes or in primitive 97 (which then
 *             answers nil ; the saved image resumes with the receiver as the answer) : the
 *             garbage collected, the active context stored in its process. Xerox's own image is
 *             never written over : if that is its name, it is saved as snapshot.im.
 *
 * @return     true if it was written.
 */
bool INTSnapshot(const char *name) {
    char path[FS_MAXFILENAMESIZE + 1];
    if (strcasecmp(name,ORIGINAL) == 0) name = INSTEAD;                             // (The card doesn't know capitals from small letters)
    if (!_Path(name,path)) return false;
    _Close();
    INTCollectGarbage();
    storeContextRegisters();
    exposeContext(activeContext);
    OMStorePointer(activeProcess(),SUSPENDED_CONTEXT_INDEX,activeContext);
    bool ok = OMSaveImage(path);
    LOG("Snapshot to %s : %s",path,ok ? "written" : "failed");
    if (ok) strcpy(savedName,path);
    return ok;
}

const char *INTSavedName(void) {
    static char name[FS_MAXFILENAMESIZE + 1];
    if (savedName[0] == '\0') return NULL;
    strcpy(name,savedName);savedName[0] = '\0';
    return name;
}

/**
 * @brief      Primitives 150-159 and 97.
 *
 * @return     false if it is not one of them.
 */
bool filePrimitive(int index) {
    char name[FS_MAXFILENAMESIZE + 1],other[FS_MAXFILENAMESIZE + 1];
    uint32_t v;
    switch (index) {
        case 97: _Snapshot();return true;
        case 150:
            if (!OMIsInteger(stackTop()) || OMIntegerValue(stackTop()) < 1) { primitiveFail();return true; }
            { OOP r = _NameAt(OMIntegerValue(stackTop()));pop(2);push(r); }
            return true;
        case 151: {
            if (!_Name(stackTop(),name)) { primitiveFail();return true; }
            int32_t size = _Size(name);
            pop(2);push(size < 0 ? OOP_NIL : positive32BitIntegerFor(size));
            return true;
        }
        case 152: _ReadPage();return true;
        case 153: _WritePage();return true;
        case 154:
            if (!_NameToChange(stackValue(1),name) || !_Unsigned(stackValue(0),&v) || !_Truncate(name,v)) { primitiveFail();return true; }
            pop(2);return true;
        case 155:
            _Close();
            if (!_NameToChange(stackTop(),name) || FSCreate(name) < 0) { primitiveFail();return true; }
            pop(1);return true;
        case 156:
            _Close();
            if (!_NameToChange(stackTop(),name) || FSDelete(name) < 0) { primitiveFail();return true; }
            pop(1);return true;
        case 157:
            _Close();
            if (!_NameToChange(stackValue(1),name) || !_NameToChange(stackValue(0),other) || FSRename(name,other) < 0) { primitiveFail();return true; }
            pop(2);return true;
        case 158: _WholeFile();return true;
        case 160: { OOP r = _SavePrefix();pop(1);push(r);return true; }
        case 159:
            if (!_Name(stackTop(),name)) { primitiveFail();return true; }
            INTSetImageName(name);
            pop(1);return true;
    }
    return false;
}
