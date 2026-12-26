// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_sound.c
//      Purpose :   The VIC's sound.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each of the four is a ring of 8 bits, which is shifted each time its count of 128 - n runs out : 16 cycles are one of the first's
//      counts, 8 of the second's, 4 of the third's and 2 of the noise's. The highest bit goes back in upside down, so it is a square
//      wave of 16 shifts. When a channel is turned on or off the ring has what it had, which is how programs make other waves.
//
//      The noise is a ring of 16 bits, whose lowest shifts one of 8 when it rises.
//
//      Core 0 queues each write, and core 1 makes the sound, a little behind.
//
//      (How the rings work is from VICE's vic20sound.c, which isn't used. How loud it is is a curve like what they measured, and its filters are as theirs.)
//

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "common_module.h"
#include "vic20_module.h"

#define EVENTS          (2048)                                                      // Waiting. A power of 2
#define RESET_EVENT     (0xFF)
#define BEHIND          (0.040f)                                                    // Seconds that core 1 is behind
#define MOST_BEHIND     (0.200f)
#define LOUDEST         (29000.0f)
#define LEVELS          ((4 * 7 + 1) * 15 + 1)
#define SMOOTH          (1e-4f)                                                     // Seconds : nothing much above 1.6KHz,
#define STEADY          (1e-3f)                                                     // or below 160Hz

typedef struct { uint32_t time;uint8_t reg,data; } EVENT;
static EVENT events[EVENTS];
static uint32_t in = 0,out = 0;                                                     // Ever
static uint32_t machineTime = 0;
static int sampleRate = 48000;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

static struct {
    uint8_t reg[4],shift[4],out[4];
    int32_t left[4];                                                                // Cycles, until the next shift
    uint16_t noise;
    bool wasNoise;
    int volume;
} s;                                                                                // Core 1's
static float levels[LEVELS];
static float smoothBy,steadyBy;

static void KEEPINRAM(_Put)(int reg,uint8_t d,int64_t now) {
    static uint8_t last[16];
    if (reg == RESET_EVENT) memset(last,0,sizeof(last));
    else { if (last[reg & 15] == d) return; last[reg & 15] = d; }
    while (in - GET(out) >= EVENTS) {
        if (MCHGetSpeed() != 1) { last[reg & 15] = ~d;return; }                     // (Lost, so the next counts whatever it is.)
        SET(machineTime,(uint32_t)now);                                             // Core 1 plays only as far as this, so without it they would wait for ever.
    }
    events[in % EVENTS] = (EVENT){ (uint32_t)now,reg,d };
    SET(in,in + 1);
}

void AUDReset(void) { _Put(RESET_EVENT,0,MCHNow()); }
void KEEPINRAM(AUDWrite)(int reg,uint8_t d,int64_t now) { _Put(reg,d,now); }
void AUDAdvance(int64_t now) { SET(machineTime,(uint32_t)now); }

/**
 * @brief      More of them, or louder, isn't louder by as much.
 */
bool AUDInitialise(int rate) {
    sampleRate = rate;
    smoothBy = 1 / (1 + SMOOTH * rate);steadyBy = 1 / (1 + STEADY * rate);
    for (int i = 0;i < LEVELS;i++) levels[i] = LOUDEST * tanhf(i / 150.0f);
    return true;
}

// *******************************************************************************************
//
//                                      Core 1 : the sound
//
// *******************************************************************************************

static void _Apply(const EVENT *e) {
    if (e->reg == RESET_EVENT) { memset(&s,0,sizeof(s));return; }
    if (e->reg == 14) s.volume = e->data & 15; else if (e->reg >= 10 && e->reg < 14) s.reg[e->reg - 10] = e->data;
}

/**
 * @brief      A channel's time is up : shift it.
 */
static inline void _Shift(int c) {
    const int n = ~s.reg[c] & 127,on = s.reg[c] >> 7;
    s.left[c] += ((n == 0) ? 128 : n) << (4 - c);
    if (c == 3) {
        const uint16_t r = s.noise;
        const bool bit = r & 1,rises = bit && !s.wasNoise;
        s.wasNoise = bit;
        const int next = ~((r >> 3) ^ (r >> 12) ^ (r >> 14) ^ (r >> 15)) & 1;
        s.noise = (r << 1) | !(next & on);
        if (!rises) { s.out[3] = s.shift[3] & on;return; }
    }
    s.shift[c] = (s.shift[c] << 1) | (~(s.shift[c] >> 7) & on);
    s.out[c] = s.shift[c] & ((c == 3) ? on : 1);
}

/**
 * @return     The average over some cycles
 */
static float _Sound(int cycles) {
    int total = 0;
    for (int c = 0;c < 4;c++) {
        int from = 0;
        while (s.left[c] <= cycles - from) {
            if (s.left[c] > 0) { total += s.out[c] * s.left[c];from += s.left[c]; }
            s.left[c] = 0;
            _Shift(c);
        }
        total += s.out[c] * (cycles - from);s.left[c] -= cycles - from;
    }
    return levels[(total * 7 / cycles + 1) * s.volume];                             // (The volume can be heard by itself : it is how samples are played.)
}

static void _Writes(uint32_t until) {
    while (out != GET(in) && (int32_t)(events[out % EVENTS].time - until) <= 0) { _Apply(&events[out % EVENTS]);SET(out,out + 1); }
}

void AUDFill(int16_t *stereo,int frames) {
    static uint32_t playTime = 0;
    static float average = 0.0f,part = 0.0f,steady = 0.0f,smooth = 0.0f;
    static bool isWaiting = true;
    const uint32_t now = GET(machineTime);
    const float ideal = BEHIND * MCH_CLOCK;
    int32_t behind = (int32_t)(now - playTime);
    if (isWaiting || behind > (int32_t)(MOST_BEHIND * MCH_CLOCK) || behind < 0) {   // Faster than real, or restarted
        playTime = now - (uint32_t)ideal;behind = (int32_t)ideal;average = ideal;isWaiting = false;
        _Writes(playTime);
    }
    average += ((float)behind - average) * 0.02f;
    float change = (average - ideal) * (0.005f / (ideal / 2));
    change = (change > 0.005f) ? 0.005f : (change < -0.005f) ? -0.005f : change;
    const float each = (float)MCH_CLOCK / sampleRate * (1.0f + change);
    for (;frames > 0;frames--) {
        part += each;
        const int cycles = (int)part;
        part -= cycles;
        if ((int32_t)(now - playTime) > cycles) playTime += cycles;                 // (Stopped : the same sound goes on.)
        _Writes(playTime);
        const int n = (int)(smooth - steady);
        steady += (smooth - steady) * steadyBy;
        smooth += (_Sound(cycles) - smooth) * smoothBy;
        *stereo++ = (n > 32767) ? 32767 : (n < -32768) ? -32768 : n;
        *stereo++ = (n > 32767) ? 32767 : (n < -32768) ? -32768 : n;
    }
}
