// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_tape.c
//      Purpose :   The Datasette, playing .tap files.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .tap has 20 bytes ("C64-TAPE-RAW", the version at 12, the machine at 13 and PAL or NTSC at 14), then a byte for each pulse :
//      its length in eights of the machine's clock. A 0 is a long one : in version 0 nobody knows how long, and after that the next
//      three bytes are its length in clocks. In versions 0 and 1 a pulse is a whole wave, and in 2 half of one.
//
//      The tape's line is VIA 2's CA1, so the machine asks when it next changes (TAPNext()), and stops there.
//

#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "vic20_module.h"

#define HEADER          (20)
#define BUFFER          (1024)
#define NO_LENGTH       (20000)                                                     // Version 0's 0
#define NEVER           (INT64_MAX)

static int32_t file = -1;
static char where[FS_MAXFILENAMESIZE+1] = "";
static uint8_t buffer[BUFFER];
static int bufferAt = 0,bufferSize = 0;
static int32_t size = 0,position = 0;                                               // Of the lengths, and the next
static int version = 0;
static int tapeClock = 0;                                                           // What the lengths are of. 0 is the VIC-20's
static bool isPlaying = false,motor = false;
static bool level = true;
static int64_t flipAt = NEVER,stoppedWith = 0;
static int32_t secondHalf = 0;

const char *TAPWhere(void) { return where; }
bool TAPIsPlaying(void) { return isPlaying; }
int64_t TAPNext(void) { return flipAt; }
bool TAPIsTurning(void) { return isPlaying && motor; }
int TAPPosition(void) { return (size == 0) ? 0 : (int)((int64_t)position * 100 / size); }

static int _Byte(void) {
    if (bufferAt == bufferSize) {
        bufferSize = FSRead(file,buffer,BUFFER);bufferAt = 0;
        if (bufferSize <= 0) { bufferSize = 0;return -1; }
    }
    position++;
    return buffer[bufferAt++];
}

/**
 * @return     How long the next half of a wave is, in cycles. 0 at the end
 */
static int32_t _NextHalf(void) {
    if (secondHalf != 0) { const int32_t n = secondHalf;secondHalf = 0;return n; }
    const int c = _Byte();
    if (c < 0) return 0;
    int32_t n = c * 8;
    if (c == 0) {
        n = NO_LENGTH;
        if (version > 0) { const int a = _Byte(),b = _Byte(),d = _Byte(); if (d < 0) return 0; n = a | (b << 8) | (d << 16); }
    }
    if (tapeClock != 0) n = (int32_t)((int64_t)n * MCH_CLOCK / tapeClock);
    if (n < 8) n = 8;
    if (version == 2) return n;
    secondHalf = n - n / 2;
    return n / 2;
}

static void _Moving(int64_t now) {
    const bool isTurning = TAPIsTurning() && file >= 0;
    if (isTurning == (flipAt != NEVER)) return;
    if (isTurning) { flipAt = now + stoppedWith + MCH_CLOCK / 30;return; }          // (The motor takes a while.)
    stoppedWith = (flipAt > now) ? flipAt - now : 0;
    flipAt = NEVER;
}

bool KEEPINRAM(TAPRun)(int64_t now) {
    while (flipAt <= now) {
        const int32_t n = _NextHalf();
        if (n == 0) { flipAt = NEVER;isPlaying = false;stoppedWith = 0;LOG("The tape has ended");return true; }
        level = !level;flipAt += n;
    }
    return level;
}

void KEEPINRAM(TAPMotor)(bool on,int64_t now) {
    if (on == motor) return;
    motor = on;_Moving(now);
}

void TAPPlay(bool on) { isPlaying = on && file >= 0;_Moving(MCHNow()); }

void TAPRewind(void) {
    TAPPlay(false);
    if (file >= 0) FSSeek(file,HEADER);
    bufferAt = bufferSize = 0;position = 0;secondHalf = 0;stoppedWith = 0;level = true;
}

bool TAPInsert(const char *path) {
    static const int clocks[2][4] = { { 985248,1022730,1022730,1023440 },{ 1108405,1022727,1022727,1108405 } };// The C64's, and VIC-20's
    uint8_t header[HEADER];
    TAPPlay(false);
    if (file >= 0) FSClose(file);
    file = -1;where[0] = '\0';size = 0;
    if (path[0] == '\0') return true;
    file = STGIsAvailable() ? FSOpenMode((char *)path,FSMODE_READ) : -1;
    if (file < 0) return false;
    if (FSRead(file,header,HEADER) != HEADER || memcmp(header + 4,"TAPE-RAW",8) != 0 || header[12] > 2) { FSClose(file);file = -1;return false; }
    version = header[12];
    tapeClock = (header[13] <= 1) ? clocks[header[13]][header[14] & 3] : 0;
    size = FSSize(file) - HEADER;                                                   // (The one in the header is often wrong.)
    snprintf(where,sizeof(where),"%s",path);
    TAPRewind();
    return true;
}
