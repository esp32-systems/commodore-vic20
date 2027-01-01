// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_module.h
//      Purpose :   The VIC-20 : its memory, chips and time.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "roms_module.h"
#include "cpu6502.h"
#include "6522.h"

typedef struct {
    int clock,line,lines;                                                           // Cycles a second, and in a line. Lines
    int most;                                                                       // Columns that it can fetch
    int left,width,top,height;                                                      // What of its picture is shown, in its own pixels and lines
} MCHTIMING;
extern MCHTIMING mchTiming;                                                         // The 6561's (PAL), or the 6560's (NTSC)

#define MCH_CLOCK       (mchTiming.clock)
#define MCH_LINE        (mchTiming.line)
#define MCH_LINES       (mchTiming.lines)
#define MCH_FRAME       (MCH_LINE * MCH_LINES)
#define MCH_MAX_SPEED   (16)

typedef enum { ROM_BASIC,ROM_KERNAL_PAL,ROM_KERNAL_NTSC,ROM_CHARACTERS,ROM_1541,MCH_ROMS } MCHROM;

//      More memory : a bit for each block
#define BLOCK_3K        (1)                                                         // $0400
#define BLOCK_1         (2)                                                         // $2000, 8K
#define BLOCK_2         (4)                                                         // $4000
#define BLOCK_3         (8)                                                         // $6000
#define BLOCK_5         (16)                                                        // $A000

typedef struct {
    uint64_t cycles,busy;                                                           // CPU cycles, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} MCHSTATISTICS;

//      vic20_machine.c
extern uint8_t mchMemory[0x10000];                                                  // All that the CPU sees, but for the chips
extern M65STATE cpu;
extern VIA via1,via2;
void MCHSetROMs(const ROMFILE *roms);                                               // In MCHROM's order. The 1541's has to stay. Before MCHReset()
void MCHReset(void);
void MCHSetHertz(int hertz);                                                        // 50 or 60, from the next reset
int MCHGetHertz(void);
void MCHUseHertz(int hertz);                                                        // The same for one game, or 0 for what was set
int MCHGetChosenHertz(void);                                                        // What was set
void MCHSetBlocks(int blocks);                                                      // BLOCK_..., from the next reset
int MCHGetBlocks(void);
void MCHUseBlocks(int blocks);                                                      // The same for one game
int MCHGetChosenBlocks(void);                                                       // What was set
void MCHRunFrame(bool draw);
int64_t MCHNow(void);                                                               // Cycles since the start
int MCHFrameCycle(void);                                                            // Since the frame began
void MCHPressNMI(void);                                                             // RESTORE
void MCHSetTurbo(bool on);
bool MCHGetTurbo(void);
void MCHAdjustTurbo(int taken,int most);
void MCHSetReal1541(bool on);                                                       // Have one, for a disk image
bool MCHGetReal1541(void);
enum { MCH_LOAD_REAL,MCH_LOAD_QUICK,MCH_LOAD_FLAT_OUT };                            // Its speed : a real one's, or LOAD is quick, or
void MCHSet1541Loading(int how);                                                    // also everything is flat out while it is used
int MCHGet1541Loading(void);
void MCHSetTapesFast(int on);                                                       // Flat out while a tape turns, or as slow as a real one
int MCHGetTapesFast(void);
bool MCHTapeIsWanted(void);                                                         // It is turning, and a program is reading it
void MCHDiskChanged(void);                                                          // What is in drive 8 is something else
uint8_t MCHPeek(uint16_t a);                                                        // As the CPU sees it, but not the chips
void MCHPoke(uint16_t a,uint8_t d);
uint8_t MCHReadIO(uint16_t a);                                                      // For the debugger and control.py
void MCHWriteIO(uint16_t a,uint8_t d);
int CPUExecute(int cycles);

//      vic20_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time. true if it did
void MCHSetSpeed(int times);                                                        // Times real speed, 0 for flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Run some, then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);

//      vic20_program.c
bool PRGRun(const char *name,const uint8_t *data,int size);                         // Whatever it is : reset, and start it. name says what kind
bool PRGRunFile(const char *path);                                                  // The same, from the storage
bool PRGRunTape(void);                                                              // The one that is in
void PRGFrame(void);                                                                // Once a frame
void PRGCancel(void);                                                               // It is reset, so don't start it after all
void PRGForget(void);                                                               // What it needed : back to what was set
bool CARInsert(const char *path);                                                   // Add a cartridge's file. "" takes them all out. Then reset
const char *CARWhere(int n);                                                        // The nth file, or ""
int CARLoad(uint8_t *memory);                                                       // Put them there. Which blocks they fill

//      vic20_keyboard.c
#define JOY_UP          (1)
#define JOY_DOWN        (2)
#define JOY_LEFT        (4)
#define JOY_RIGHT       (8)
#define JOY_FIRE        (16)
void KEYUpdate(void);                                                               // Once a frame
uint8_t KEYReadA(uint8_t b);                                                        // VIA 2's ports, from what the other puts out
uint8_t KEYReadB(uint8_t a);
bool KEYRestore(void);
void KEYType(const char *text);
bool KEYIsTyping(void);
bool KEYIsWaiting(void);
void KEYWaitForRelease(void);                                                       // What is down now isn't for the VIC-20
void KEYSetJoystick(uint8_t bits);                                                  // JOY_...
void KEYHoldJoystick(uint8_t bits);                                                 // As well as those
uint8_t KEYGetJoystick(void);
void KEYSetPaddles(int x,int y,uint8_t bits);                                       // 0 to 255. Their buttons are JOY_LEFT and JOY_RIGHT
int KEYGetPaddle(int n);

//      vic20_vic.c : the 6560 or 6561
typedef struct {
    uint8_t reg[16];
    int raster,cycle;                                                               // Where it is
} VIC;
extern VIC vic;
void VICReset(void);
void VICStartFrame(void);
void VICStartLine(int line);
void VICRunTo(int cycle);                                                           // In this line
void VICEndLine(void);
uint8_t VICRead(int reg,int cycle);
void VICWrite(int reg,uint8_t d,int cycle);
void VICLightPen(int cycle);
extern uint8_t vicPixels[];                                                         // This line's, as colours

//      vic20_sound.c
bool AUDInitialise(int sampleRate);
void AUDReset(void);
void AUDWrite(int reg,uint8_t d,int64_t now);
void AUDAdvance(int64_t now);                                                       // The machine has got to here
void AUDFill(int16_t *stereo,int frames);                                           // On core 1, for more samples

//      vic20_tape.c
bool TAPInsert(const char *path);                                                   // "" for none
const char *TAPWhere(void);
bool TAPCreate(const char *path);                                                   // Make an empty one, and put it in
void TAPWrite(bool isHigh,int64_t now);                                             // What the computer sends to it
bool TAPIsRecording(void);
void TAPPlay(bool on);
bool TAPIsPlaying(void);
void TAPRewind(void);
int TAPPosition(void);                                                              // Percent
void TAPMotor(bool on,int64_t now);
bool TAPIsTurning(void);
int TAPReadBlock(uint8_t *to,int most,int wanted,bool exactly);                     // The KERNAL's next, at once
int64_t TAPNext(void);                                                              // When its line next changes
bool TAPRun(int64_t now);                                                           // Up to now. What the line is

//      vic20_video.c
bool VIDInitialise(void);
bool VIDReady(void);                                                                // All that was queued is drawn
void VIDFrame(void);                                                                // One has ended
void VIDFlush(void);                                                                // Wait for that
void VIDRedraw(void);                                                               // Draw lines that haven't changed too
void VIDStartFrame(bool draw);
void VIDEndLine(int line);
void VIDEndFrame(void);
