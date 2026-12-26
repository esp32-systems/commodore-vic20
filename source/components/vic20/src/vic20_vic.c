// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_vic.c
//      Purpose :   The 6560 and 6561, the VIC : its picture.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Each cycle is four pixels. A character is fetched in two : its code and colour, and then its eight pixels. They are seen two
//      cycles later, and a colour's change one pixel later than that.
//
//      The display starts in a line when the cycle is register 0's, and in the frame when the line is twice register 1's. After it
//      has started in a line it goes on for register 2's columns, and in the frame for register 3's rows, or until the end.
//
//      Nothing is worked out until it has to be : when a register is written, and at the end of a line. So memory that is changed while
//      a line is being shown is seen as it is at the end of it.
//
//      (How it works is from VICE's vic-cycle.c, vic-mem.c and vic-draw.c. None of them are used.)
//

#include <string.h>
#include "common_module.h"
#include "vic20_module.h"

#define MOST_PIXELS     (512)

VIC vic;
uint8_t vicPixels[MOST_PIXELS] __attribute__((aligned(4)));

typedef enum { WAITING,STARTING,MATRIX,CHARACTER,FINISHED } FETCH;                  // In a line
typedef enum { ABOVE,OPEN,SHOWING,BELOW } AREA;                                     // In a frame

static FETCH fetch;
static AREA area;
static int delay,column,columns,nextColumns,rows,row,rowLine,pointer,step;
static bool isBlank;
static uint8_t code,colour;
static uint8_t bits[4],bitsColour[4];                                               // What was fetched, by when it is seen
static uint8_t paper,border,auxiliary,reversed,wasPaper,wasBorder,wasAuxiliary,wasReversed;
static bool isMoving;                                                               // A colour changed in the last cycle.
static uint8_t penX,penY;
static bool isPenSeen;

void VICReset(void) {
    memset(&vic,0,sizeof(vic));
    memset(bits,0,sizeof(bits));
    paper = border = auxiliary = 0;reversed = 0;isMoving = false;
}

void VICStartFrame(void) {
    area = ABOVE;row = rowLine = pointer = step = 0;
    isPenSeen = false;
}

/**
 * @brief      The VIC's 14 bits of address are the CPU's, but for the highest, which says the ROM when it is 0. It can't see
 *             memory that was added.
 */
static inline uint8_t _Fetch(int a) {
    const int at = (a & 0x1FFF) | ((a & 0x2000) ? 0 : 0x8000);
    colour = mchMemory[0x9400 | (a & 0x3FF)] & 15;
    return (at >= 0x400 && at < 0x1000) ? 0xFF : mchMemory[at];
}

static void _CloseRows(void) { area = BELOW; }

void KEEPINRAM(VICStartLine)(int line) {
    vic.raster = line;vic.cycle = 0;
    const bool wasBlank = isBlank;
    isBlank = true;
    if (area == SHOWING && line > 0) {                                              // The next line of the characters, and maybe the next row
        rowLine++;
        const int height = (vic.reg[3] & 1) ? 16 : 8;
        if (rowLine == height || rowLine == height * 2) {
            rowLine = 0;step = wasBlank ? 0 : columns;
            if (++row == rows) _CloseRows();
        }
        pointer += step;step = 0;
    }
    fetch = WAITING;
}

/**
 * @brief      Four pixels that are all the border.
 */
static inline void _Border(uint8_t *to) {
    to[0] = wasBorder;to[1] = to[2] = to[3] = border;
}

/**
 * @brief      Four pixels, half of a character. It is seen a colour late, and turned over three pixels late.
 */
static inline void _Half(uint8_t *to,uint8_t b,uint8_t c) {
    if (c & 8) {
        const uint8_t first[4] = { wasPaper,wasBorder,c & 7,wasAuxiliary },rest[4] = { paper,border,c & 7,auxiliary };
        to[0] = first[b >> 6];to[1] = rest[b >> 6];to[2] = to[3] = rest[(b >> 4) & 3];
        return;
    }
    const uint8_t early = wasReversed ? ~b : b,late = reversed ? ~b : b;
    to[0] = (early & 0x80) ? c : wasPaper;to[1] = (early & 0x40) ? c : paper;
    to[2] = (early & 0x20) ? c : paper;to[3] = (late & 0x10) ? c : paper;
}

/**
 * @brief      Four pixels, all with the same colours. A byte is one, the first the lowest.
 */
static inline uint32_t _FourPixels(uint8_t b,uint8_t c) {
    static const uint32_t masks[16] = {
        0x00000000,0xFF000000,0x00FF0000,0xFFFF0000,0x0000FF00,0xFF00FF00,0x00FFFF00,0xFFFFFF00,
        0x000000FF,0xFF0000FF,0x00FF00FF,0xFFFF00FF,0x0000FFFF,0xFF00FFFF,0x00FFFFFF,0xFFFFFFFF
    };
    if (c == 0xFF) return border * 0x01010101u;
    if (c & 8) {
        const uint8_t four[4] = { paper,border,c & 7,auxiliary };
        return four[b >> 6] * 0x0101u | four[(b >> 4) & 3] * 0x01010000u;
    }
    const uint32_t mask = masks[(reversed ? ~b : b) >> 4 & 15];
    return ((c * 0x01010101u) & mask) | ((paper * 0x01010101u) & ~mask);
}

/**
 * @brief      Whole characters, two cycles each, while nothing is changing. It must be about to fetch a code.
 */
static void KEEPINRAM(_Characters)(int until) {
    const int height = (vic.reg[3] & 1) ? 16 : 8,line = rowLine & ((height >> 1) | 7);
    const int codes = ((vic.reg[5] & 0xF0) << 6) + ((vic.reg[2] & 0x80) << 2) + pointer,shapes = ((vic.reg[5] & 15) << 10) + line;
    uint32_t *to = (uint32_t *)(vicPixels + vic.cycle * 4);
    while (column < columns && until - vic.cycle >= 2) {
        *to++ = _FourPixels(bits[0],bitsColour[0]);*to++ = _FourPixels(bits[1],bitsColour[1]);
        code = _Fetch(codes + column);
        const uint8_t c = colour,b = _Fetch(shapes + code * height);
        bits[0] = bits[2];bitsColour[0] = bitsColour[2];
        bits[1] = b;bits[2] = b << 4;bitsColour[1] = bitsColour[2] = c;
        vic.cycle += 2;column++;
    }
    if (rowLine == height - 1) step = column;
    if (column >= columns) fetch = FINISHED;
}

/**
 * @brief      Do each cycle up to one, with the registers as they are.
 */
void KEEPINRAM(VICRunTo)(int until) {
    const int lineLength = MCH_LINE;
    if (until > lineLength) until = lineLength;
    while (vic.cycle < until) {
        const int now = vic.cycle;
        uint8_t *const to = vicPixels + now * 4;
        if (area == ABOVE && vic.reg[1] == (vic.raster >> 1)) { area = (rows == 0) ? BELOW : OPEN; }
        const bool canOpen = fetch == WAITING && (area == OPEN || area == SHOWING);
        const bool isQuiet = (fetch == WAITING || fetch == FINISHED) && bitsColour[0] == 0xFF && bitsColour[1] == 0xFF && bitsColour[2] == 0xFF;
        if (isQuiet && !isMoving && now > 2) {                                      // Only border, for as long as nothing starts
            const int start = vic.reg[0] & 0x7F;
            const int end = (canOpen && start >= now && start < until) ? start : until;
            if (end > now) { memset(to,border,(end - now) * 4);vic.cycle = end;continue; }
        }
        if (fetch == MATRIX && !isMoving && until - now >= 2 && now > 2) { _Characters(until);continue; }
        if (now == 1) nextColumns = ((vic.reg[2] & 0x7F) > mchTiming.most) ? mchTiming.most : vic.reg[2] & 0x7F;
        if (now == 2 && vic.raster == 0) rows = (vic.reg[3] >> 1) & 0x3F;
        if (canOpen && (vic.reg[0] & 0x7F) == now) {
            fetch = STARTING;delay = 4;step = 0;columns = nextColumns;area = SHOWING;
        }
        // What was fetched two and three cycles ago is seen now.
        if (bitsColour[0] == 0xFF) _Border(to); else _Half(to,bits[0],bitsColour[0]);
        bits[0] = bits[1];bitsColour[0] = bitsColour[1];
        bits[1] = bits[2];bitsColour[1] = bitsColour[2];
        bitsColour[2] = 0xFF;
        switch (fetch) {
            case STARTING:
                if (--delay != 0) break;
                columns = nextColumns;column = 0;
                fetch = (columns > 0) ? MATRIX : FINISHED;
                if (columns > 0) isBlank = false;
                break;
            case MATRIX:
                code = _Fetch(((vic.reg[5] & 0xF0) << 6) + ((vic.reg[2] & 0x80) << 2) + pointer + column);
                fetch = CHARACTER;
                break;
            case CHARACTER: {
                const int height = (vic.reg[3] & 1) ? 16 : 8;
                const uint8_t c = colour;
                const uint8_t b = _Fetch(((vic.reg[5] & 15) << 10) + code * height + (rowLine & ((height >> 1) | 7)));
                bits[1] = b;bitsColour[1] = c;bits[2] = b << 4;bitsColour[2] = c;
                column++;
                if (rowLine == height - 1) step = column;
                fetch = (column >= columns) ? FINISHED : MATRIX;
                break;
            }
            default:
                break;
        }
        if (isMoving) { wasPaper = paper;wasBorder = border;wasAuxiliary = auxiliary;wasReversed = reversed;isMoving = false; }
        vic.cycle++;
    }
}

void KEEPINRAM(VICEndLine)(void) { VICRunTo(MCH_LINE); }

/**
 * @brief      The line that register 4 says. The 6560 counts it from 28 cycles into a line, and its first and last lines are each
 *             about half of one.
 */
static int KEEPINRAM(_CountedLine)(int cycle) {
    const bool isNTSC = MCH_LINE == 65;
    if (isNTSC) cycle += 37;
    int line = vic.raster;
    while (cycle >= MCH_LINE) { cycle -= MCH_LINE;line++; }                         // (An instruction can go past the end of a line too.)
    if (line >= MCH_LINES) line -= MCH_LINES;
    return (isNTSC && line == 0 && cycle < 33) ? 261 : line;
}

uint8_t KEEPINRAM(VICRead)(int reg,int cycle) {
    const int line = (reg == 3 || reg == 4) ? _CountedLine(cycle) : 0;
    switch (reg) {
        case 3:     return (vic.reg[3] & 0x7F) | ((line & 1) << 7);
        case 4:     return line >> 1;
        case 6:     return penX;
        case 7:     return penY;
        case 8:     return KEYGetPaddle(0);
        case 9:     return KEYGetPaddle(1);
    }
    return vic.reg[reg];
}

void VICLightPen(int cycle) {
    if (isPenSeen) return;
    isPenSeen = true;penX = cycle * 2;penY = vic.raster >> 1;
}

void KEEPINRAM(VICWrite)(int reg,uint8_t d,int cycle) {
    VICRunTo(cycle + 1);                                                            // The cycle that writes it still has the old one.
    vic.reg[reg] = d;
    if (reg < 14) return;
    if (!isMoving) { wasPaper = paper;wasBorder = border;wasAuxiliary = auxiliary;wasReversed = reversed; }
    isMoving = true;
    if (reg == 14) auxiliary = d >> 4; else { paper = d >> 4;border = d & 7;reversed = !(d & 8); }
}
