// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_video.c
//      Purpose :   Showing the VIC's picture, on core 1.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each line's pixels as it ends, and core 1 draws it. The PC draws it at once. A line the same as it was in the last
//      frame isn't drawn.
//
//      A PAL television's picture is 240 of the VIC's pixels wide and 288 lines, which are drawn 4 x 2.5, so that they are 960 x 720.
//      An NTSC one's is 216 and 240, which are 5 x 3.
//
//      (The colours are those of VICE's mike-pal.vpl.)
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "vic20_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define MOST_WIDTH      (240)
#define MOST_LINES      (288)
#define FIRST_PIXEL     (28)                                                        // In vicPixels, of what a television shows : they are 7 cycles late.

typedef struct { int16_t line;uint8_t wide,high;uint8_t pixels[MOST_WIDTH]; } JOB;  // high is of two lines

static const uint32_t colours[16] = {
    0x000000,0xFFFFFF,0xB61F21,0x4DF0FF,0xB43FFF,0x44E237,0x1A34FF,0xDCD71B,0xCA5400,0xE9B072,0xE79293,0x9AF7FD,0xE09FFF,0x8FE493,0x8290FF,0xE5DE85
};

static bool drawing = false;
static volatile bool redraw = true;                                                 // The next frame, all of it
static JOB *seen;                                                                   // The last frame's

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

/**
 * @brief      Draw a line, if it isn't what is there already.
 */
static void KEEPINRAM(_Do)(const JOB *l) {
    static bool all = false;
    const int y = l->line;
    if (y == 0) { all = redraw;redraw = false; }
    if (!all && memcmp(&seen[y],l,sizeof(JOB)) == 0) return;
    memcpy(&seen[y],l,sizeof(JOB));
    const int wide = l->wide,width = mchTiming.width * wide,left = (DSP_WIDTH - width) / 2 * DSP_BYTES_PER_PIXEL;
    uint8_t *buffer = DSPRowBuffer(),*to = buffer + left;
    for (int i = 0;i < mchTiming.width;i++) {
        const uint32_t c = colours[l->pixels[i] & 15];
        const uint8_t r = c >> 16,g = c >> 8,b = c;
        for (int n = 0;n < wide;n++) { *to++ = b;*to++ = g;*to++ = r; }
    }
    const int from = y * l->high / 2;
    DSPRowOutput(buffer,left,width * DSP_BYTES_PER_PIXEL,from,(y + 1) * l->high / 2 - from);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
static void _Queue(const JOB *l) { _Do(l); }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }

#else

#define JOBS            (64)                                                        // A power of 2
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static JOB *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

static void KEEPINRAM(_Queue)(const JOB *l) {
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    memcpy(&jobs[added % JOBS],l,sizeof(JOB));
    SET(added,added + 1);
    if (l->line == mchTiming.height - 1 || added - GET(taken) >= WAKE_AT) _Wake();
}

bool KEEPINRAM(VIDReady)(void) { return GET(taken) == GET(added); }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (!VIDReady()) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(JOB),true);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

// *******************************************************************************************
//
//                                      What the machine calls
//
// *******************************************************************************************

bool VIDInitialise(void) {
    seen = _Allocate(MOST_LINES * sizeof(JOB),false);
    return seen != NULL && _QueueInitialise();
}

/**
 * @brief      PAL and NTSC are different sizes, so clear the display too.
 */
void VIDRedraw(void) {
    static int wasWidth = 0;
    redraw = true;
    if (wasWidth == mchTiming.width || DSPGetFrameBuffer() == NULL) return;
    if (wasWidth != 0) { VIDFlush();DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0);DSPFlush(0,DSP_HEIGHT); }
    wasWidth = mchTiming.width;
}

void VIDStartFrame(bool draw) { drawing = draw; }

void KEEPINRAM(VIDEndLine)(int line) {
    static JOB l;
    line -= mchTiming.top;
    if (!drawing || line < 0 || line >= mchTiming.height) return;
    const bool isPAL = mchTiming.height > 240;
    l.line = line;l.wide = isPAL ? 4 : 5;l.high = isPAL ? 5 : 6;
    memcpy(l.pixels,vicPixels + FIRST_PIXEL + mchTiming.left,mchTiming.width);
    _Queue(&l);
}

void VIDEndFrame(void) { drawing = false; }
