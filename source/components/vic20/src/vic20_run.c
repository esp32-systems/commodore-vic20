// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_run.c
//      Purpose :   Running the VIC-20 in real time, or faster.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "storage_module.h"
#include "common_module.h"
#include "drive1541_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "vic20_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often,
#define TURBO_PERCENT   (95)                                                        // Of a frame, for turbo. The rest is USB and so on
#define LATE_US         (40000)                                                     // and when late, this often

static int speed = 1;
static bool paused = false,drawNext = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t startTime = 0,framesSince = 0;                                      // The next is due at the start + these
static MCHSTATISTICS statistics;

/**
 * @brief      Keep in step with the display, if its frames are as long as the VIC-20's (or nearly) : each is begun a
 *             little before the display gets to it. Drawing is quicker than that is shown, and later than the one
 *             before, so a picture is never seen half drawn.
 */
#define BEFORE_US       (1800)                                                      // Before the display's sync
#define NEARLY_US       (100)                                                       // How different they can be
#define NUDGE_US        (100)                                                       // The most a frame is moved

static void _KeepInStep(uint64_t due,uint32_t frameTime) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (speed != 1 || !DSPGetSync(&sync,&period) || abs((int)period - (int)frameTime) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period) + BEFORE_US;              // How long after the ideal time
    late %= (int)period;
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    if (move > NUDGE_US) move = NUDGE_US;
    if (move < -NUDGE_US) move = -NUDGE_US;
    if (move == 0) move = -late;
    startTime += move;
}

static void _StartAgain(void) { startTime = COMClockMicroseconds();framesSince = 0; }

void MCHSetSpeed(int times) {
    speed = (times < 0) ? 0 : (times > MCH_MAX_SPEED) ? MCH_MAX_SPEED : times;
    _StartAgain();
}
int MCHGetSpeed(void) { return speed; }

void MCHPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool MCHIsPaused(void) { return paused; }
void MCHRunFrames(uint32_t frames) { MCHPause(true);framesLeft = frames; }
uint32_t MCHFramesLeft(void) { return framesLeft; }
void MCHDrawNextFrame(void) { drawNext = true;VIDRedraw(); }
MCHSTATISTICS *KEEPINRAM(MCHGetStatistics)(void) { return &statistics; }

static bool tapesFast = true;                                                       // Flat out while one turns
void MCHSetTapesFast(int on) { tapesFast = on != 0; }
int MCHGetTapesFast(void) { return tapesFast; }

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 */
bool MCHUpdate(void) {
    static uint64_t lastDrawn = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    bool draw = true;
    static bool wasDrive = false;                                                   // Flat out while the 1541 is used, if that is wanted
    const bool isDrive = (MCHGet1541Loading() == MCH_LOAD_FLAT_OUT && D41IsBusy()) || (tapesFast && MCHTapeIsWanted());
    if (wasDrive && !isDrive) _StartAgain();
    wasDrive = isDrive;
    const int times = isDrive ? 0 : speed;
    if (times != 0) {
        const uint64_t frameTime = MCH_FRAME * 1000000ULL / MCH_CLOCK;
        uint64_t due = startTime + framesSince * MCH_FRAME * 1000000ULL / MCH_CLOCK / times;
        if (now < due) return false;
        if (now - due > frameTime * 10) { _StartAgain();due = now; }                // Far too late : start again from here.
        _KeepInStep(due,frameTime);
        draw = now - due < frameTime || now - lastDrawn >= LATE_US;
    }
    if (times != 1) draw = now - lastDrawn >= SEEN_US;
    if (!VIDReady()) draw = false;                      // The machine never waits for the picture.
    if (drawNext) { drawNext = false;draw = true; }
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen.
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) VIDRedraw();
    wasShowing = isShowing;
    #endif
    if (draw) { lastDrawn = now;statistics.drawn++; }
    MCHRunFrame(draw);
    if (MCHTapeIsWanted() || D41IsBusy()) STGLoading();                             // Flash the LED
    VIDFrame();
    framesSince++;statistics.frames++;
    const int taken = COMClockMicroseconds() - now;
    statistics.busy += taken;
    if (times != 0) MCHAdjustTurbo(taken,MCH_FRAME * 1000000ULL / MCH_CLOCK / times * TURBO_PERCENT / 100);
    if (framesLeft != 0) framesLeft--;
    return true;
}
