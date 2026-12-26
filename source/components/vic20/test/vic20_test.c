// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_test.c
//      Purpose :   Tests of the sound and the tape, without the rest.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "vic20_module.h"
#include "storage_module.h"

#define RATE    (48000)

MCHTIMING mchTiming = { 1108405,71,312,32,16,240,24,288 };
static int wrong = 0;
static int64_t now = 0;
int64_t MCHNow(void) { return now; }
int MCHGetSpeed(void) { return 1; }

static void _Check(const char *name,double got,double want,double most) {
    const bool ok = fabs(got - want) <= most;
    printf("%-44s %10.2f, should be %10.2f   %s\n",name,got,want,ok ? "ok" : "WRONG");
    if (!ok) wrong++;
}

// *******************************************************************************************
//
//                                          The sound
//
// *******************************************************************************************

static int16_t sound[RATE * 2];

/**
 * @brief      Play a second, 10ms at a time, as core 1 would.
 */
static void _Play(void) {
    for (int i = 0;i < 100;i++) { now += MCH_CLOCK / 100;AUDAdvance(now);AUDFill(sound + i * RATE / 100 * 2,RATE / 100); }
}
static double _Frequency(void) {
    int count = 0,first = -1,last = 0;
    for (int i = RATE / 4;i < RATE;i++) if (sound[i * 2 - 2] <= 0 && sound[i * 2] > 0) { if (first < 0) first = i; else count++; last = i; }
    return (last > first) ? count * (double)RATE / (last - first) : 0;
}
static double _Loudness(void) {
    double total = 0;
    for (int i = RATE / 4;i < RATE;i++) total += (double)sound[i * 2] * sound[i * 2];
    return sqrt(total / (RATE * 3 / 4));
}

static void _Sound(void) {
    char name[64];
    static const int notes[] = { 0xC3,0xE1,0xF0 };
    AUDInitialise(RATE);AUDReset();_Play();
    _Check("Silence",_Loudness(),0,1);
    AUDWrite(14,15,now);
    for (int c = 0;c < 3;c++) {
        for (int n = 0;n < 3;n++) {
            AUDWrite(10 + c,notes[n],now);_Play();
            snprintf(name,sizeof(name),"Channel %d, %02X : Hz",c + 1,notes[n]);
            const double want = (double)MCH_CLOCK / ((~notes[n] & 127) << (4 - c)) / 16;
            _Check(name,_Frequency(),want,want * 0.006);                            // (It is played up to 0.5% off, to keep in step.)
        }
        AUDWrite(10 + c,0,now);_Play();_Play();
        _Check("and off",_Loudness(),0,1);
    }
    AUDWrite(13,0xF0,now);_Play();
    const double noise = _Loudness();
    _Check("Noise is loud",noise > 1000,1,0);
    AUDWrite(14,3,now);_Play();
    _Check("and quieter at volume 3",_Loudness() < noise / 3,1,0);
    AUDWrite(13,0,now);AUDWrite(14,0,now);_Play();
    for (int i = 0;i < 100;i++) {                                                   // 400Hz, by the volume alone
        for (int n = 0;n < 8;n++) AUDWrite(14,(n & 1) ? 15 : 0,now + MCH_CLOCK / 800 * n);
        now += MCH_CLOCK / 100;AUDAdvance(now);AUDFill(sound + i * RATE / 100 * 2,RATE / 100);
    }
    _Check("Volume alone : Hz",_Frequency(),400,4);
}

// *******************************************************************************************
//
//                                          The tape
//
// *******************************************************************************************

static uint8_t tape[4096];
static int tapeSize = 0,at = 0;
bool STGIsAvailable(void) { return true; }
void STGLoading(void) {}
int MCHGetHertz(void) { return 50; }
int32_t FSOpenMode(char *name,int32_t mode) { at = 0;if (mode & FSMODE_CREATE) tapeSize = 0;return 1; }
int32_t FSSize(int32_t h) { return tapeSize; }
int32_t FSSeek(int32_t h,uint32_t offset) { at = offset;return 0; }
int32_t FSClose(int32_t h) { return 0; }
int32_t FSRead(int32_t h,void *data,uint32_t size) {
    if ((int)size > tapeSize - at) size = tapeSize - at;
    memcpy(data,tape + at,size);at += size;
    return size;
}

int32_t FSWrite(int32_t h,void *data,uint32_t size) {
    memcpy(tape + at,data,size);at += size;
    if (at > tapeSize) tapeSize = at;
    return size;
}

static void _Tape(int version,int machine,const uint8_t *data,int size) {
    memset(tape,0,sizeof(tape));memcpy(tape,"C64-TAPE-RAW",12);
    tape[12] = version;tape[13] = machine;
    memcpy(tape + 20,data,size);tapeSize = 20 + size;
    TAPMotor(false,now);
    _Check("A tape goes in",TAPInsert("x.tap"),1,0);
}
static int64_t _Next(void) { const int64_t n = TAPNext(),was = now;now = n;TAPRun(n);return n - was; }

static void _Tapes(void) {
    static const uint8_t one[] = { 0x30,0x42,0,0x10,0x27,0 };
    _Tape(1,1,one,sizeof(one));
    _Check("It waits for the motor",TAPNext() == INT64_MAX,1,0);
    TAPPlay(true);TAPMotor(true,now);_Next();                                       // The motor starting
    const int want[] = { 192,192,264,264,5000,5000 };
    for (int i = 0;i < 6;i++) _Check("Half a wave, in cycles",_Next(),want[i],0);
    _Next();
    _Check("It stops at the end",TAPNext() == INT64_MAX,1,0);
    _Tape(1,0,one,1);TAPPlay(true);TAPMotor(true,now);_Next();                      // A C64's clock
    _Check("A C64's tape, in cycles",_Next(),192 * 1108405.0 / 985248,1);
    _Tape(2,1,one,2);TAPPlay(true);TAPMotor(true,now);_Next();
    _Check("Halves by themselves",_Next(),0x30 * 8,0);
}

static void _Send(int count,int cycles) { for (int i = 0;i < count;i++) { TAPWrite(false,now + cycles / 2);now += cycles;TAPWrite(true,now); } }

static void _Recording(void) {
    _Check("An empty tape",TAPCreate("new.tap"),1,0);
    TAPPlay(true);TAPMotor(true,now);
    _Send(8,50);now += 18000;_Send(8,50);now += 18000;                              // The keyboard being looked at
    _Check("Keys aren't recorded",TAPIsRecording(),0,0);
    _Send(1,20000);_Send(100,352);_Send(1,512);_Send(1,3000);
    _Check("It is recording",TAPIsRecording(),1,0);
    TAPMotor(false,now);
    _Check("It stops with the motor",TAPIsRecording(),0,0);
    _Check("What is on it",tapeSize,20 + 4 + 100 + 1 + 4,0);                        // A gap, and the last wave is a long one.
    _Check("The size in its header",tape[16],tapeSize - 20,0);
    _Check("A wave",tape[24],352 / 8,0);
    _Check("Another",tape[124],512 / 8,0);
    TAPMotor(true,now);_Send(70,352);TAPMotor(false,now);
    _Check("More goes on the end",tapeSize,129 + 4 + 70,0);
    TAPRewind();TAPPlay(true);TAPMotor(true,now);_Next();_Next();_Next();
    _Check("It plays again : half a wave",_Next(),176,0);
}

int main(void) {
    _Sound();
    tape[0] = 0;
    _Tapes();
    _Recording();
    printf("%d wrong\n",wrong);
    return wrong != 0;
}
