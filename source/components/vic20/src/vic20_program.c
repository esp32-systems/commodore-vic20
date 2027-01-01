// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_program.c
//      Purpose :   Programs, cartridges, and starting whatever a file has.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A cartridge can be in up to four pieces : each file says where it goes, by its first two bytes or its name.
//
//      A program is put in memory once BASIC is ready, and RUN is typed. How much memory it wants is from its address : $1001 is BASIC's
//      with none added, $0401 with 3K, and $1201 with 8K or more, as is anything from $2000. A disk's first program's is looked at too.
//      The same file started again keeps the memory that there is, as that is what was worked out, or what the menu has been given since.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "drives_module.h"
#include "vic20_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define PIECES          (4)                                                         // Of a cartridge
#define MOST_SIZE       (0x8002)
#define READY_FRAMES    (10)                                                        // That BASIC has wanted a key for
#define ALL_BLOCKS      (BLOCK_1 | BLOCK_2 | BLOCK_3)

static struct { char where[FS_MAXFILENAMESIZE+1];uint8_t *data;int size;uint16_t address; } pieces[PIECES];

static uint8_t *program = NULL;                                                     // Waiting for BASIC
static int programSize = 0;
static bool playNext = false;                                                       // PLAY goes down when the typing starts
static const char *typing = NULL;                                                   // What to type then
static int startAt = 0;                                                             // What to SYS instead, or 0
static int readyFrames = 0;
static char last[FS_MAXFILENAMESIZE+1] = "";                                        // What the memory was chosen for

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM);
    #endif
}

// *******************************************************************************************
//
//                                         Cartridges
//
// *******************************************************************************************

const char *CARWhere(int n) { return (n >= 0 && n < PIECES) ? pieces[n].where : ""; }

/**
 * @brief      What the KERNAL looks for at $A000, to start a cartridge. (16K in one file can be 8K for somewhere lower, then that.)
 */
static bool _StartsItself(const uint8_t *data) { return memcmp(data + 4,"A0\xC3\xC2\xCD",5) == 0; }

static bool _IsPlace(int a) { return a == 0x2000 || a == 0x4000 || a == 0x6000 || a == 0x7000 || a == 0xA000 || a == 0xB000; }

/**
 * @brief      Where a cartridge's file goes : its first two bytes say, if there are two more than a whole number of K. If not,
 *             its name may.
 *
 * @param[out] skip  How many bytes to leave out
 */
static uint16_t _Place(const char *name,const uint8_t *data,int size,int *skip) {
    static const struct { const char *text;uint16_t address; } names[] = {
        { ".20",0x2000 },{ ".40",0x4000 },{ ".60",0x6000 },{ ".a0",0xA000 },{ ".b0",0xB000 },
        { "[2000]",0x2000 },{ "[4000]",0x4000 },{ "[6000]",0x6000 },{ "[A000]",0xA000 },{ "[B000]",0xB000 }
    };
    const int first = data[0] | (data[1] << 8);
    *skip = 0;
    if (_IsPlace(first) && (size & 0xFF) != 0) { *skip = 2;return first; }
    if (size >= 9 && _StartsItself(data)) return 0xA000;
    uint16_t found = 0;
    for (unsigned i = 0;i < sizeof(names) / sizeof(names[0]);i++) {
        const int length = strlen(names[i].text);
        for (const char *p = name;*p != '\0';p++) if (strncasecmp(p,names[i].text,length) == 0) found = names[i].address;
    }
    return (found != 0) ? found : 0xA000;
}

static bool _AddPiece(const char *name,const uint8_t *data,int size) {
    int n = 0,skip;
    if (size < 256 || size > MOST_SIZE) return false;
    const uint16_t address = _Place(name,data,size,&skip);
    while (n < PIECES && pieces[n].data != NULL && pieces[n].address != address) n++;// (One at the same place is replaced.)
    if (n == PIECES) return false;
    uint8_t *copy = _Allocate(size - skip);
    if (copy == NULL) return false;
    memcpy(copy,data + skip,size - skip);
    free(pieces[n].data);
    pieces[n].data = copy;pieces[n].size = size - skip;pieces[n].address = address;
    snprintf(pieces[n].where,sizeof(pieces[n].where),"%s",name);
    return true;
}

static void _Empty(void) {
    for (int i = 0;i < PIECES;i++) { free(pieces[i].data);pieces[i].data = NULL;pieces[i].where[0] = '\0'; }
}

int CARLoad(uint8_t *memory) {
    int filled = 0;
    for (int i = 0;i < PIECES;i++) {
        for (int at = 0;at < pieces[i].size && pieces[i].data != NULL;at += 256) {  // After $7FFF it is $A000.
            int a = pieces[i].address + at;
            if (a >= 0x8000 && pieces[i].address < 0x8000) a += 0x2000;
            if (at >= 0x2000 && pieces[i].size == 0x4000 && pieces[i].address < 0x6000 && _StartsItself(pieces[i].data + 0x2000)) a = 0xA000 + at - 0x2000;
            if (a >= 0xC000) break;
            memcpy(memory + a,pieces[i].data + at,(pieces[i].size - at < 256) ? pieces[i].size - at : 256);
            filled |= (a >= 0xA000) ? BLOCK_5 : (a >= 0x6000) ? BLOCK_3 : (a >= 0x4000) ? BLOCK_2 : BLOCK_1;
            if (a < 0xB000 && a >= 0xA000 && pieces[i].size <= 0x1000) memcpy(memory + a + 0x1000,memory + a,256);// A 4K one is there twice.
        }
    }
    return filled;
}

static uint8_t *_ReadAll(const char *path,int *size) {
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)path,FSMODE_READ) : -1;
    if (h < 0) return NULL;
    *size = FSSize(h);
    uint8_t *data = (*size > 2 && *size <= 0x10000) ? _Allocate(*size) : NULL;
    if (data != NULL && FSRead(h,data,*size) != *size) { free(data);data = NULL; }
    FSClose(h);
    return data;
}

bool CARInsert(const char *path) {
    int size;
    if (path[0] == '\0') { _Empty();return true; }
    uint8_t *data = _ReadAll(path,&size);
    const bool ok = data != NULL && _AddPiece(path,data,size);
    free(data);
    return ok;
}

// *******************************************************************************************
//
//                                      Starting a file
//
// *******************************************************************************************

void PRGCancel(void) { playNext = false;free(program);program = NULL;typing = NULL;readyFrames = startAt = 0; }

static bool _IsType(const char *name,const char *types) {
    const char *type = strrchr(name,'.');
    char lower[8];
    if (type == NULL || strlen(type) > 5) return false;
    snprintf(lower,sizeof(lower),"%s ",type);
    for (char *p = lower;*p != '\0';p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
    return strstr(types,lower) != NULL;
}

static bool _Contains(const char *name,const char *text) {
    for (;*name != '\0';name++) if (strncasecmp(name,text,strlen(text)) == 0) return true;
    return false;
}

/**
 * @brief      How much memory something wants. A name can say so, as a collection's do : "[8k]". It can say "(NTSC)" or "(PAL)" too.
 *
 * @param[in]  address  Where it is loaded, or 0 if nobody knows
 */
static void _ChooseMemory(const char *name,int address) {
    if (strcmp(name,last) == 0) return;
    snprintf(last,sizeof(last),"%s",name);
    int blocks = (address == 0x1201 || address >= 0x2000) ? ALL_BLOCKS : (address == 0x0401) ? BLOCK_3K : 0;
    if (_Contains(name,"[24k") || _Contains(name,"[32k") || _Contains(name,"[35k")) blocks = ALL_BLOCKS;
    if (_Contains(name,"[16k")) blocks = BLOCK_1 | BLOCK_2;                         // (Strategic Advance won't start with more.)
    if (_Contains(name,"[8k")) blocks = BLOCK_1;
    if (_Contains(name,"[3k") && blocks == 0) blocks = BLOCK_3K;
    if (_Contains(name,"[32k") || _Contains(name,"[35k")) blocks |= BLOCK_3K | BLOCK_5;
    if (_Contains(name,"[use memory") && _Contains(name,"5]")) blocks |= BLOCK_5;   // "[use memory-settings block 1,5]"
    MCHUseBlocks(blocks);
    MCHUseHertz(_Contains(name,"(NTSC)") ? 60 : _Contains(name,"(PAL)") ? 50 : 0);
}

/**
 * @brief      It has been taken out, so the memory and PAL or NTSC are what the menu has again.
 */
void PRGForget(void) { last[0] = '\0';MCHUseBlocks(MCHGetChosenBlocks());MCHUseHertz(0); }

/**
 * @brief      The other files of a cartridge in pieces : the same name, but for where it says that the piece goes.
 */
static void _AddOthers(const char *path) {
    static const char *places[] = { "[2000]","[4000]","[6000]","[7000]","[A000]","[B000]" };
    char other[FS_MAXFILENAMESIZE+1];
    int at = -1;
    for (int i = 0;path[i] != '\0';i++) for (int n = 0;n < 6;n++) if (strncasecmp(path + i,places[n],6) == 0) at = i;
    if (at < 0) return;
    for (int n = 0;n < 6;n++) {
        if (strncasecmp(path + at,places[n],6) == 0) continue;
        snprintf(other,sizeof(other),"%s",path);
        memcpy(other + at,places[n],6);
        if (CARInsert(other)) LOG("and %s",other);
    }
}

/**
 * @brief      Start a program, or a cartridge. Where a program is to be loaded says how much memory it expects there to be.
 */
bool PRGRun(const char *name,const uint8_t *data,int size) {
    if (size < 3 || _IsType(name,".tap .d64 .g64 .d71 .d81 ")) return false;        // (Those have to be on the storage.)
    const int address = data[0] | (data[1] << 8);
    PRGCancel();
    if (_IsType(name,".crt .a0 .20 .40 .60 .b0 .bin .rom ") || (_IsPlace(address) && address >= 0x4000)) {
        _Empty();
        if (!_AddPiece(name,data,size)) return false;
        _AddOthers(name);_ChooseMemory(name,0);
        MCHReset();
        return true;
    }
    if (size > 0x8000) return false;
    program = _Allocate(size);
    if (program == NULL) return false;
    memcpy(program,data,size);programSize = size;
    typing = "run\n";
    for (const char *p = name;*p != '\0';p++) if (strncasecmp(p,"[sys ",5) == 0) startAt = atoi(p + 5);// A name can say.
    _Empty();
    _ChooseMemory(name,address);
    MCHReset();
    return true;
}

/**
 * @brief      Start the tape that is in. The memory is what was set, unless its name says.
 */
bool PRGRunTape(void) {
    char path[FS_MAXFILENAMESIZE+1];
    const int blocks = MCHGetChosenBlocks();
    snprintf(path,sizeof(path),"%s",TAPWhere());
    if (!PRGRunFile(path)) return false;
    if (MCHGetBlocks() == 0 && blocks != 0) { MCHUseBlocks(blocks);MCHReset(); }
    return true;
}

bool PRGRunFile(const char *path) {
    int size;
    if (_IsType(path,".tap ")) {
        if (!TAPInsert(path)) return false;
        PRGCancel();_Empty();_ChooseMemory(path,0);
        typing = "load\nrun\n";
        MCHReset();
        return true;
    }
    if (_IsType(path,".d64 .g64 .d71 .d81 ")) {
        if (!DRVInsert(0,path)) return false;
        PRGCancel();_Empty();_ChooseMemory(path,DRVFirstAddress(0));
        typing = "load\"*\",8,1\nrun\n";
        MCHReset();
        return true;
    }
    uint8_t *data = _ReadAll(path,&size);
    const char *slash = strrchr(path,'/');
    if (!DRVIsImage(0)) {
        char directory[FS_MAXFILENAMESIZE+1];
        snprintf(directory,sizeof(directory),"%.*s",(slash == NULL || slash == path) ? 1 : (int)(slash - path),(slash == NULL) ? "/" : path);// Drive 8 is where it is, for its other files.
        DRVInsert(0,directory);
    }
    const bool ok = data != NULL && PRGRun(path,data,size);
    free(data);
    return ok;
}

/**
 * @brief      Work out where each of a program's lines says that the next one is, as LOAD does. A file can have them wrong.
 */
static void _LinkLines(int at) {
    while (at < 0x7F00 && mchMemory[at + 1] != 0) {
        int next = at + 4;
        while (next < 0x7FFF && mchMemory[next] != 0) next++;
        next++;
        mchMemory[at] = next;mchMemory[at + 1] = next >> 8;
        at = next;
    }
}

/**
 * @brief      Once BASIC wants a key, put the program in memory, as LOAD would, and type what starts it.
 */
void PRGFrame(void) {
    if (playNext && !KEYIsWaiting()) { playNext = false;TAPPlay(true); }            // (It turns at once, so not before LOAD can be typed.)
    if (typing == NULL) return;
    readyFrames = (mchMemory[0xCC] == 0 && mchMemory[0xC6] == 0 && mchMemory[0x2C] != 0) ? readyFrames + 1 : 0;
    if (readyFrames < READY_FRAMES) return;
    if (program != NULL) {
        const int address = program[0] | (program[1] << 8),end = address + programSize - 2;
        const int start = mchMemory[0x2B] | (mchMemory[0x2C] << 8);
        const bool isBASIC = (address & 0xFF) == 1;                                 // (BASIC moves one that is for somewhere else.)
        const int at = isBASIC ? start : address;
        for (int i = 0;i < programSize - 2;i++) if (at + i < 0x8000) mchMemory[at + i] = program[i + 2];
        const int last = at + programSize - 2;
        for (int p = 0x2D;p <= 0x31 && isBASIC;p += 2) { mchMemory[p] = last;mchMemory[p + 1] = last >> 8; }
        mchMemory[0xAE] = last;mchMemory[0xAF] = last >> 8;
        mchMemory[0xBA] = 8;                                                        // (The drive it came from : some load their next part from it.)
        static char text[16];
        if (isBASIC) _LinkLines(start); else if (startAt == 0) startAt = address;
        snprintf(text,sizeof(text),"sys%d\n",startAt);
        KEYType((startAt != 0) ? text : typing);
        LOG("Loaded at $%04X, to $%04X",at,end);
    } else {
        KEYType(typing);
    }
    const bool isTape = program == NULL && TAPWhere()[0] != '\0' && strncmp(typing,"load\n",5) == 0;
    PRGCancel();
    playNext = isTape;
}
