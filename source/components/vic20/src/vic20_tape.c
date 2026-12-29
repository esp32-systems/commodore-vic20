// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_tape.c
//      Purpose :   The Datasette : playing .tap files, and recording on them.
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
//      What is saved comes out of VIA 2's port B, bit 3, which is one of the keyboard's lines too. It is recorded when enough of its
//      changes in a row are as far apart as a tape's are. It goes on the end of the tape, wherever that was, so nothing is lost.
//

#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "vic20_module.h"
#include "cbmtape.h"

#define HEADER          (20)
#define BUFFER          (1024)
#define NO_LENGTH       (20000)                                                     // Version 0's 0
#define SHORTEST        (150)                                                       // The cycles in a wave that could be a tape's
#define LONGEST         (3000)
#define ENOUGH          (64)                                                        // Of those in a row, to start recording
#define GAP             (50000)                                                     // Before each recording
#define NEVER           (INT64_MAX)

static int32_t file = -1;
static char where[FS_MAXFILENAMESIZE+1] = "";
static uint8_t buffer[BUFFER];
static int bufferAt = 0,bufferSize = 0;
static int32_t size = 0,position = 0;                                               // Of the lengths, and the next
static int version = 0;
static int tapeClock = 0;                                                           // What the lengths are of. 0 is the VIC-20's
static bool isPlaying = false,motor = false;
static int64_t upUntil = 0;                                                         // Its button is up until then
static bool level = true;
static int64_t flipAt = NEVER,stoppedWith = 0;
static int32_t secondHalf = 0;
static bool canRecord = false,recording = false;
static int waves = 0;                                                               // That have come one after another

const char *TAPWhere(void) { return where; }
bool TAPIsPlaying(void) { return isPlaying && MCHNow() >= upUntil; }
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

// *******************************************************************************************
//
//                                         Recording
//
// *******************************************************************************************

static void _Flush(void) {
    if (bufferSize > 0 && FSWrite(file,buffer,bufferSize) != bufferSize) { LOG("Can't write to %s",where);canRecord = false; }
    size += bufferSize;bufferSize = 0;
}

static void _Put(uint8_t d) {
    if (bufferSize == BUFFER) _Flush();
    buffer[bufferSize++] = d;
}

static void _PutPulse(int64_t n) {
    if (tapeClock != 0) n = n * tapeClock / MCH_CLOCK;
    const int c = (int)((n + 4) / 8);
    if (c < 256 && c > 0) { _Put(c);return; }
    _Put(0);
    if (version > 0) { _Put(n);_Put(n >> 8);_Put(n >> 16); }
}

static void _PutWave(int64_t n) {
    if (version == 2) { _PutPulse(n / 2);_PutPulse(n - n / 2); } else _PutPulse(n);
}

static void _StartRecording(void) {
    recording = true;flipAt = NEVER;stoppedWith = 0;secondHalf = 0;
    FSSeek(file,HEADER + size);
    bufferAt = bufferSize = 0;
    _PutWave(GAP);
}

static void _StopRecording(void) {
    waves = 0;
    if (!recording) return;
    recording = false;
    _Flush();
    const uint8_t length[4] = { size,size >> 8,size >> 16,size >> 24 };
    if (FSSeek(file,HEADER - 4) >= 0) FSWrite(file,(uint8_t *)length,4);
    FSClose(file);                                                                  // So that it is all there, whatever comes next.
    file = FSOpenMode(where,FSMODE_READ | FSMODE_WRITE);
    if (file >= 0) FSSeek(file,HEADER + size); else canRecord = false;
    bufferAt = bufferSize = 0;position = size;
}

/**
 * @brief      VIA 2's port B may have changed. A wave is from one rise of its line to the next.
 */
void KEEPINRAM(TAPWrite)(bool isHigh,int64_t now) {
    static uint16_t kept[ENOUGH];                                                   // Until there are enough
    static bool wasHigh = true;
    static int64_t risen = 0;
    if (isHigh == wasHigh) return;
    wasHigh = isHigh;
    if (!isHigh) return;
    const int64_t n = now - risen;
    risen = now;
    if (!canRecord || !isPlaying || !motor) return;
    if (recording) { _PutWave(n);return; }
    if (n < SHORTEST || n > LONGEST) { waves = 0;return; }
    kept[waves++] = n;
    if (waves < ENOUGH) return;
    _StartRecording();
    for (int i = 0;i < ENOUGH;i++) _PutWave(kept[i]);
}

bool TAPIsRecording(void) { return recording; }

/**
 * @brief      Make an empty tape's file, and put it in.
 */
bool TAPCreate(const char *path) {
    uint8_t header[HEADER] = "C64-TAPE-RAW\1\1";                                   // Version 1, a VIC-20's
    header[14] = (MCHGetHertz() == 60) ? 1 : 0;
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)path,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,header,HEADER) == HEADER;
    FSClose(h);
    return ok && TAPInsert(path);
}

// *******************************************************************************************
//
//                                         The player
//
// *******************************************************************************************

static void _Moving(int64_t now) {
    if (!TAPIsTurning()) _StopRecording();
    if (recording) return;
    const bool isTurning = TAPIsTurning() && file >= 0;
    if (isTurning == (flipAt != NEVER)) return;
    if (isTurning) { flipAt = now + stoppedWith + MCH_CLOCK / 30;return; }          // (The motor takes a while.)
    stoppedWith = (flipAt > now) ? flipAt - now : 0;
    flipAt = NEVER;
}

bool KEEPINRAM(TAPRun)(int64_t now) {
    while (flipAt <= now) {
        const int32_t n = _NextHalf();
        if (n == 0) {                                                               // Its button comes up, as Twister waits for. If it can be
            flipAt = NEVER;stoppedWith = 0;isPlaying = canRecord;
            upUntil = now + MCH_CLOCK;                                              // recorded on it goes down again.
            LOG("The tape has ended");
            return true;
        }
        level = !level;flipAt += n;
    }
    return level;
}

void KEEPINRAM(TAPMotor)(bool on,int64_t now) {
    if (on == motor) return;
    motor = on;_Moving(now);
}

void TAPPlay(bool on) { upUntil = 0;isPlaying = on && file >= 0;_Moving(MCHNow()); }

static int32_t _NextWave(void) {
    const int32_t a = _NextHalf(),b = (a == 0) ? 0 : _NextHalf();
    return (b == 0) ? 0 : a + b;
}
static long _Tell(void) { return position; }
static void _Seek(long at) {
    FSSeek(file,HEADER + at);
    bufferAt = bufferSize = 0;position = at;secondHalf = 0;
}

/**
 * @brief      Read the KERNAL's next block at once.
 *
 * @param[in]  wanted   How many bytes it must have
 * @param[in]  exactly  Pass over those that don't have just that many
 *
 * @return     How many bytes. 0 if there isn't one, and the tape is where it was
 */
int TAPReadBlock(uint8_t *to,int most,int wanted,bool exactly) {
    static const CBMTAPE tape = { _NextWave,_Tell,_Seek,122,168,260 };
    if (file < 0 || !isPlaying || recording) return 0;
    STGLoading();
    const long was = position;
    int count;
    secondHalf = 0;
    do count = CBTReadBlock(&tape,to,most); while (count != 0 && exactly && count != wanted);
    if (count >= wanted) {
        stoppedWith = 0;level = true;                                               // The next is a wave's first half, which goes down.
        if (flipAt != NEVER) flipAt = MCHNow() + MCH_CLOCK / 30;
        return count;
    }
    _Seek(was);
    return 0;
}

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
    file = -1;canRecord = false;where[0] = '\0';size = 0;
    if (path[0] == '\0') return true;
    file = STGIsAvailable() ? FSOpenMode((char *)path,FSMODE_READ | FSMODE_WRITE) : -1;
    canRecord = file >= 0;
    if (file < 0 && STGIsAvailable()) file = FSOpenMode((char *)path,FSMODE_READ);
    if (file < 0) return false;
    if (FSRead(file,header,HEADER) != HEADER || memcmp(header + 4,"TAPE-RAW",8) != 0 || header[12] > 2) { FSClose(file);file = -1;return false; }
    version = header[12];
    tapeClock = (header[13] <= 1) ? clocks[header[13]][header[14] & 3] : 0;
    size = FSSize(file) - HEADER;                                                   // (The one in the header is often wrong.)
    snprintf(where,sizeof(where),"%s",path);
    TAPRewind();
    return true;
}
