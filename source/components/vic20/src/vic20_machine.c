// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_machine.c
//      Purpose :   The VIC-20 : its memory, what the chips are joined to, and a frame of it.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      clock is in cycles of the computer's clock, which the 6502, the VIC and both VIAs all have. The CPU does one in each, or more
//      in turbo. It runs up to the next time something else could happen, and a chip it then uses is told the time to the cycle.
//
//      All of memory is in one 64K. What isn't there has its address's high half in it, and can't be written, so nothing need be
//      looked up to read it. $9000 to $93FF are the chips.
//
//      VIA 1's interrupt is the NMI : RESTORE (CA1) and the user port. VIA 2's is the IRQ : its timer 1 is BASIC's clock, and CA1 the
//      tape. CA2 is the serial bus's clock and CB2 its data.
//

#include <stdlib.h>
#include <string.h>
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif
#include "common_module.h"
#include "vic20_module.h"
#include "drives_module.h"
#include "drive1541_module.h"
#include "sound_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define TURBO_LEAST     (2)                                                         // CPU cycles in each of the clock's
#define TURBO_MOST      (64)

uint8_t mchMemory[0x10000];
M65STATE cpu;
VIA via1,via2;

static bool canWrite[64];                                                           // Each 1K
static uint8_t kernals[2][0x2000];                                                  // PAL's and NTSC's
static const uint8_t *rom1541;
static int blocks = 0,nextBlocks = 0;

static int64_t clock = 0,lineStart = 0,frameStart = 0;                              // Cycles
static int rate = 1,over = 0;                                                       // over : CPU cycles done past clock
static int turboRate = TURBO_LEAST;
static bool turbo = false,running = false;
static int budget = 0;                                                              // Of this run of the CPU
static int line = 0,lines = 0;                                                      // Of the picture, and how many this one has
static bool isFrameOver = false;                                                    // It has gone on to the next one

int64_t MCHNow(void) { return clock; }
int MCHFrameCycle(void) { return (int)(clock - frameStart); }

void MCHSetTurbo(bool on) { turbo = on; }
bool MCHGetTurbo(void) { return turbo; }
static inline bool _IsTurbo(void) { return turbo && !D41IsBusy() && !TAPIsTurning(); }

/**
 * @brief      After a frame : change turbo's speed for what is left of the time.
 *
 * @param[in]  taken  Microseconds the frame took, and
 * @param[in]  most   what it can take
 */
void MCHAdjustTurbo(int taken,int most) {
    if (!_IsTurbo() || taken <= 0) return;
    int better = turboRate * most / taken;
    if (better > turboRate + 1) better = turboRate + 1;                             // Slowly up, but straight down.
    turboRate = (better < TURBO_LEAST) ? TURBO_LEAST : (better > TURBO_MOST) ? TURBO_MOST : better;
}

/**
 * @return     The time, when an instruction uses a chip.
 */
static inline __attribute__((always_inline)) int64_t _Now(int left) {
    if (!running) return clock;
    const int done = over + budget - left - 1;
    return clock + ((rate == 1) ? done : done / rate);
}

// *******************************************************************************************
//
//                                  What the VIAs are joined to
//
// *******************************************************************************************

/**
 * @return     What the computer pulls low on the serial bus, by its own line being high
 */
static uint8_t KEEPINRAM(_Pulled)(int64_t now) {
    return (((via1.orA | ~via1.ddrA) & 0x80) ? D41_ATN : 0) | (VIAGetControlLine(&via2,VIA_CA2,now) ? D41_CLOCK : 0) |
           (VIAGetControlLine(&via2,VIA_CB2,now) ? D41_DATA : 0);
}

/**
 * @brief      VIA 1's port A : the serial bus, the joystick but for right, and whether the tape's buttons are down.
 */
static void KEEPINRAM(_InputsA)(int64_t now) {
    const uint8_t joystick = KEYGetJoystick();
    const uint8_t low = D41Exists() ? D41GetBus(now) : _Pulled(now);
    uint8_t in = 0xFF;
    if (low & D41_CLOCK) in &= ~0x01;
    if (low & D41_DATA) in &= ~0x02;
    if (joystick & JOY_UP) in &= ~0x04;
    if (joystick & JOY_DOWN) in &= ~0x08;
    if (joystick & JOY_LEFT) in &= ~0x10;
    if (joystick & JOY_FIRE) in &= ~0x20;
    if (TAPIsPlaying()) in &= ~0x40;
    VIASetPortInputs(&via1,VIA_PORT_A,in,now);
}

/**
 * @brief      VIA 2's ports : the keyboard, which can be read either way round, and right on the joystick.
 */
static void KEEPINRAM(_InputsKeys)(int64_t now) {
    const uint8_t outB = (via2.orB | ~via2.ddrB) & ((KEYGetJoystick() & JOY_RIGHT) ? 0x7F : 0xFF),outA = via2.orA | ~via2.ddrA;
    VIASetPortInputs(&via2,VIA_PORT_A,KEYReadA(outB),now);
    VIASetPortInputs(&via2,VIA_PORT_B,KEYReadB(outA) & ((KEYGetJoystick() & JOY_RIGHT) ? 0x7F : 0xFF),now);
}

/**
 * @brief      After a VIA is written : the serial bus, and the tape's motor, which is on when its line is low.
 */
static void KEEPINRAM(_Outputs)(int64_t now) {
    static uint8_t bus = 0xFF;
    const uint8_t lines = _Pulled(now);
    if (lines != bus || !running) { bus = lines;D41SetBus(lines,now); }
    TAPMotor(!VIAGetControlLine(&via1,VIA_CA2,now),now);
}

static void KEEPINRAM(_Interrupts)(int64_t now) {
    static bool was1 = false;
    const bool is1 = VIAInterrupt(&via1,now);
    if (is1 && !was1) M65NMI(&cpu);                                                 // (The NMI is only an edge.)
    was1 = is1;
    M65SetIRQ(&cpu,VIAInterrupt(&via2,now));
}

void MCHPressNMI(void) { VIASetControlLine(&via1,VIA_CA1,false,clock);VIASetControlLine(&via1,VIA_CA1,true,clock);_Interrupts(clock); }

// *******************************************************************************************
//
//                                          The 1541
//
// *******************************************************************************************

static bool real1541 = true;

//
//      LOAD from the 1541. The drive has found the file and opened it, and sent its address, all as a real one does.
//      Then the rest is copied from the image, and the KERNAL closes the file. So the drive is left as it would be, for a
//      loader that comes next. It isn't for a directory, VERIFY, or a G64.
//
#define MOST_SECTORS    (802)
#define MCH_K_LOAD_LOOP   (0xF58A)                                                    // In the KERNAL : LOAD's, once it has the address,
#define MCH_K_LOAD_DONE   (MCH_K_LOAD_LOOP + 0x35)                                      // and after it
#define MCH_K_JAM         (0x02)

static void _Store(uint16_t a,uint8_t d);                                          // As an instruction would
static int loading1541 = MCH_LOAD_QUICK;
void MCHSet1541Loading(int how) { loading1541 = how; }
int MCHGet1541Loading(void) { return loading1541; }

static bool _QuickLoad(void) {
    uint8_t data[256];
    int track,sector;
    if (MCHPeek(0x93) != 0 || (MCHPeek(0xBA) & 0x1F) != 8 || MCHPeek(MCHPeek(0xBB) | (MCHPeek(0xBC) << 8)) == '$') return false;
    if (!D41FileStart(&track,&sector) || !D41ReadSector(track,sector,data)) return false;
    const bool own = MCHPeek(0xAE) == data[2] && MCHPeek(0xAF) == data[3];                // Its own address, or the one asked for
    if (!own && (MCHPeek(0xAE) != MCHPeek(0xC3) || MCHPeek(0xAF) != MCHPeek(0xC4))) return false;
    if (data[0] == 0 && data[1] < 4) return false;
    uint8_t next[256];                                                              // Is all of it there ? Nothing is changed if not
    int t = data[0],s = data[1],count = 1;
    while (t != 0) {
        if (++count > MOST_SECTORS || !D41ReadSector(t,s,next)) return false;
        t = next[0];s = next[1];
    }
    for (int from = 4;;from = 2) {
        const int last = (data[0] == 0) ? data[1] : 255;
        for (int i = from;i <= last;i++) {
            _Store(MCHPeek(0xAE) | (MCHPeek(0xAF) << 8),data[i]);                       // (As the KERNAL does : it can load over these)
            const uint8_t low = MCHPeek(0xAE) + 1;
            MCHPoke(0xAE,low);
            if (low == 0) MCHPoke(0xAF,MCHPeek(0xAF) + 1);
        }
        if (data[0] == 0) break;
        D41ReadSector(data[0],data[1],data);
    }
    MCHPoke(0x90,MCHPeek(0x90) | 0x40);                                                        // The end of the file
    return true;
}

// *******************************************************************************************
//
//                                      Quick tapes
//
//      The KERNAL reads a header or a file's data with the same routine. Where it is about to start (PLAY is down, and $C1
//      to $AE is where it goes), the block is taken straight from the .tap, and it goes on from where it has finished with
//      the tape. Programs with loaders of their own don't come here.
//
// *******************************************************************************************

#define K_TAPE_READ     (0xF8CE)                                                    // SEI
#define K_TAPE_STOP     (0xFCCF)                                                    // Turns off the motor, and puts the VIAs back
#define K_TAPE_DONE     (0xF957)                                                    // Its end, for the return from that
#define TAPE_BUFFER     (192)
#define MOST_BLOCK      (0x10000)

static bool _QuickTape(void) {
    const int start = MCHPeek(0xC1) | (MCHPeek(0xC2) << 8),wanted = (MCHPeek(0xAE) | (MCHPeek(0xAF) << 8)) - start;
    const bool isBuffer = start == (MCHPeek(0xB2) | (MCHPeek(0xB3) << 8)) && wanted == TAPE_BUFFER;
    if (!MCHGetTapesFast() || wanted <= 0) return false;
    #ifdef RUNTIME
    uint8_t *data = malloc(MOST_BLOCK);
    #else
    uint8_t *data = heap_caps_malloc(MOST_BLOCK,MALLOC_CAP_SPIRAM);
    #endif
    if (data == NULL) return false;
    const bool ok = TAPReadBlock(data,MOST_BLOCK,wanted,isBuffer) > 0;
    if (ok) {
        uint8_t status = 0;
        VIASetControlLine(&via2,VIA_CA1,true,clock);                                // As TAPReadBlock() leaves it
        for (int i = 0;i < wanted;i++) if (MCHPeek(0x93) == 0) _Store(start + i,data[i]); else if (MCHPeek(start + i) != data[i]) status = 0x10;
        MCHPoke(0x90,MCHPeek(0x90) | status);
        MCHPoke(0xC0,1);                                                            // (The motor is the program's to turn on, not the button's.)
        MCHPoke(0x100 + cpu.s--,(K_TAPE_DONE - 1) >> 8);MCHPoke(0x100 + cpu.s--,(K_TAPE_DONE - 1) & 0xFF);
        cpu.p &= ~M65_P_C;
        cpu.pc = K_TAPE_STOP;
    }
    free(data);
    return ok;
}

static bool _TapeTrapped(void) {
    if (cpu.pc != K_TAPE_READ || MCHPeek(cpu.pc) != MCH_K_JAM) return false;
    cpu.jammed = false;
    if (!_QuickTape()) { cpu.pc++;cpu.p |= M65_P_I; }                               // SEI, which was there
    return true;
}

static void _CatchTape(void) {                                                      // If it is the KERNAL that this knows
    uint8_t *const p = &mchMemory[K_TAPE_READ];
    if (p[0] == 0x78 && p[1] == 0xA9 && p[3] == 0x85 && p[4] == 0xAA && mchMemory[K_TAPE_STOP] == 0x08) p[0] = MCH_K_JAM;
}

/**
 * @brief      The CPU has jammed at LOAD's loop.
 */
static bool _LoadTrapped(void) {
    if (cpu.pc != MCH_K_LOAD_LOOP || MCHPeek(cpu.pc) != MCH_K_JAM) return false;
    cpu.jammed = false;
    if (loading1541 != MCH_LOAD_REAL && _QuickLoad()) { cpu.pc = MCH_K_LOAD_DONE;return true; }
    cpu.a = 0xFD;cpu.pc += 2;                                                   // LDA #$FD, which was there
    cpu.p = (cpu.p & ~M65_P_Z) | M65_P_N;
    return true;
}

/**
 * @brief      Have it jam there, if there is a 1541, and it is the KERNAL that this knows.
 */
static void _CatchLoad(bool on) {
    uint8_t *const p = &mchMemory[MCH_K_LOAD_LOOP];
    if (p[1] == 0xFD && p[2] == 0x25 && p[3] == 0x90) p[0] = on ? MCH_K_JAM : 0xA9;
}

/**
 * @brief      There is one if there is a disk image in drive 8. If not, the KERNAL's routines are caught, and drives 8 to 11
 *             are DRVTrap()'s.
 */
static void _Look1541(void) {
    const char *disk = DRVWhere(0);
    const bool wanted = real1541 && rom1541 != NULL && disk[0] != '\0' && disk[strlen(disk) - 1] != '/' && DRVIs1541Disk(0);
    if (wanted && !D41Exists()) { if (D41Insert(disk) && !D41Create(rom1541,clock)) LOG("There is no memory for a 1541"); }
    if (!wanted) D41Destroy();
    DRVPatch(!D41Exists());
    _CatchLoad(D41Exists());
    _CatchTape();
}

void MCHDiskChanged(void) {
    if (D41Exists() && DRVIs1541Disk(0)) { D41Insert(DRVWhere(0));return; }
    _Look1541();
}
void MCHSetReal1541(bool on) { real1541 = on;_Look1541(); }
bool MCHGetReal1541(void) { return real1541; }

// *******************************************************************************************
//
//                                      $9000 to $93FF
//
// *******************************************************************************************

/**
 * @brief      The VIC is at $9000, VIA 1 where bit 4 is set, and VIA 2 where bit 5 is.
 */
//
//      The KERNAL turns the motor on when PLAY is pressed, though nothing is loading. If it all went flat out then, the tape
//      would be over in seconds. So it only does if a program has the tape's interrupt on, or keeps looking for it.
//
#define TAPE_FLAG       (0x02)                                                      // VIA 2's CA1
#define ENOUGH_READS    (50)                                                        // Of its flags, in a frame. The KERNAL has a few
static int flagReads = 0;
static bool tapeWanted = false;
bool MCHTapeIsWanted(void) { return tapeWanted && TAPIsTurning() && TAPPosition() < 100; }
static void _LookAtTape(void) { tapeWanted = (via2.ier & TAPE_FLAG) != 0 || flagReads >= ENOUGH_READS;flagReads = 0; }

static __attribute__((noinline)) uint8_t KEEPINRAM(_ReadChip)(uint16_t a,int left) {
    const int64_t now = _Now(left);
    uint8_t d = 0xFF;
    if (!(a & 0x130)) return VICRead(a & 15,(int)(now - lineStart));
    if (a & 0x10) { if ((a & 15) == VIA_ORA || (a & 15) == VIA_ORA_NH) _InputsA(now);d &= VIARead(&via1,a & 15,now); }
    if (a & 0x20) { if ((a & 15) == VIA_IFR) flagReads++;if ((a & 15) <= VIA_ORA || (a & 15) == VIA_ORA_NH) _InputsKeys(now);d &= VIARead(&via2,a & 15,now); }
    if (running) {
        const uint8_t was = cpu.lines;
        _Interrupts(now);
        if (cpu.lines != was) M65Stop(&cpu);                                        // (If not, nothing can happen any sooner.)
    }
    return d;
}

/**
 * @brief      On to the next line. An instruction can write to the VIC in the first cycles of it, before the CPU stops.
 */
static void KEEPINRAM(_EndLine)(void) {
    VICEndLine();VIDEndLine(line);
    lineStart += MCH_LINE;
    if (++line == lines) {
        static bool isSecond = false;                                               // With interlace, an NTSC frame is half a line longer.
        lines = (MCH_LINES == 261 && (vic.reg[0] & 0x80)) ? 262 + isSecond : MCH_LINES;
        isSecond = !isSecond;
        line = 0;frameStart = lineStart;isFrameOver = true;
        VICStartFrame();
    }
    VICStartLine(line);
}

static __attribute__((noinline)) void KEEPINRAM(_WriteChip)(uint16_t a,uint8_t d,int left) {
    const int64_t now = _Now(left);
    if (!(a & 0x130)) {
        if (now - lineStart >= MCH_LINE) _EndLine();
        if ((a & 15) >= 10 && (a & 15) <= 14) AUDWrite(a & 15,d,now);
        VICWrite(a & 15,d,(int)(now - lineStart));
        return;
    }
    if (a & 0x10) VIAWrite(&via1,a & 15,d,now);
    if (a & 0x20) { VIAWrite(&via2,a & 15,d,now);TAPWrite(((via2.orB | ~via2.ddrB) & 0x08) != 0,now); }
    _Outputs(now);_Interrupts(now);
    if (running) M65Stop(&cpu);
}

uint8_t MCHReadIO(uint16_t a) { return _ReadChip(a,0); }
void MCHWriteIO(uint16_t a,uint8_t d) { _WriteChip(a,d,0); }
uint8_t MCHPeek(uint16_t a) { return mchMemory[a]; }
void MCHPoke(uint16_t a,uint8_t d) { mchMemory[a] = d; }

// *******************************************************************************************
//
//                                          The CPU
//
// *******************************************************************************************

#define ALWAYS static inline __attribute__((always_inline))
#define IS_CHIP(a)      (((a) & 0xFC00) == 0x9000)

ALWAYS uint8_t _Read(uint16_t a,int left) { return __builtin_expect(IS_CHIP(a),0) ? _ReadChip(a,left) : mchMemory[a]; }

static __attribute__((noinline)) void KEEPINRAM(_WriteOther)(uint16_t a,uint8_t d,int left) {
    if (IS_CHIP(a)) _WriteChip(a,d,left);
    else if ((a & 0xFC00) == 0x9400) mchMemory[a] = d | 0xF0;                       // The colours, of four bits
}
ALWAYS void _Write(uint16_t a,uint8_t d,int left) {
    if (__builtin_expect(canWrite[a >> 10],1)) mchMemory[a] = d; else _WriteOther(a,d,left);
}
static void _Store(uint16_t a,uint8_t d) { _Write(a,d,0); }
ALWAYS void _WriteBoth(uint16_t a,uint8_t old,uint8_t d,int left) {
    if (__builtin_expect(canWrite[a >> 10],1)) { mchMemory[a] = d;return; }
    if (IS_CHIP(a)) _WriteOther(a,old,left + 1);
    _WriteOther(a,d,left);
}

#define M65_CPU                     cpu
#define M65_NAME(n)                 CPU##n
#define M65_READ(a,left)            _Read(a,left)
#define M65_WRITE(a,d,left)         _Write(a,d,left)
#define M65_WRITE_RMW(a,o,d,left)   _WriteBoth(a,o,d,left)
#define M65_FETCH(a)                (mchMemory[a])
#include "m65_execute.h"

/**
 * @return     When something could happen next. It can be sooner than it does.
 */
static int64_t KEEPINRAM(_Next)(int64_t to) {
    int64_t next = to;
    const int64_t a = clock + VIACyclesToInterrupt(&via1,clock),b = clock + VIACyclesToInterrupt(&via2,clock),c = TAPNext();
    if (a < next) next = a;
    if (b < next) next = b;
    if (c < next) next = c;
    return (next <= clock) ? clock + 1 : next;
}

/**
 * @brief      Run the CPU up to a time. It can go a few cycles past it.
 */
static void KEEPINRAM(_RunTo)(int64_t to) {
    while (clock < to) {
        const int64_t next = _Next(to);
        budget = (int)(next - clock) * rate - over;
        running = true;
        #ifdef CPU_DEBUGGER
        const int used = DBGExecute(budget);
        #else
        const int used = CPUExecute(budget);
        #endif
        running = false;
        if (used == 0) { clock = to;break; }                                        // The debugger has it stopped, and it is being closed.
        if (__builtin_expect(cpu.jammed,0) && !_LoadTrapped() && !_TapeTrapped()) DRVTrap();                              // (The KERNAL wants a drive.)
        MCHGetStatistics()->cycles += used;
        const int total = over + used;
        if (rate == 1) { clock += total;over = 0; } else { clock += total / rate;over = total % rate; }
        if (clock >= TAPNext()) VIASetControlLine(&via2,VIA_CA1,TAPRun(clock),clock);
        _Interrupts(clock);
    }
}

// *******************************************************************************************
//
//                                          Running
//
// *******************************************************************************************

//
//      The 6561 and the 6560. A PAL television shows 288 lines of 52 microseconds, and an NTSC one 240 of 52.6.
//
static const MCHTIMING timings[2] = { { 1108405,71,312,32,16,240,24,288 },{ 1022727,65,261,31,0,216,21,240 } };
MCHTIMING mchTiming = { 1108405,71,312,32,16,240,24,288 };
static int hertz = 50;

static int chosen = 50;
void MCHSetHertz(int n) { hertz = chosen = (n == 60) ? 60 : 50; }
void MCHUseHertz(int n) { hertz = (n == 0) ? chosen : n; }
int MCHGetChosenHertz(void) { return chosen; }
int MCHGetHertz(void) { return hertz; }

static int chosenBlocks = 0;
void MCHSetBlocks(int n) { nextBlocks = chosenBlocks = n & 31; }
void MCHUseBlocks(int n) { nextBlocks = n & 31; }
int MCHGetChosenBlocks(void) { return chosenBlocks; }
int MCHGetBlocks(void) { return nextBlocks; }

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(MCHRunFrame)(bool draw) {
    _LookAtTape();
    static bool wasRestore = false;
    KEYUpdate();
    if (KEYRestore() != wasRestore) { wasRestore = !wasRestore;VIASetControlLine(&via1,VIA_CA1,!wasRestore,clock); }
    if (KEYGetJoystick() & JOY_FIRE) VICLightPen(0);                                // (The fire button is the light pen's line.)
    const int now = _IsTurbo() ? turboRate : 1;
    if (now != rate) { rate = now;over = 0; }
    VIDStartFrame(draw);
    isFrameOver = false;
    while (!isFrameOver) {
        const int64_t end = lineStart + MCH_LINE;
        _RunTo(end);
        if (lineStart < end) _EndLine();
        D41Advance(clock);
    }
    D41Update();
    AUDAdvance(clock);
    VIDEndFrame();
}

/**
 * @brief      Work out what is where. A read of nothing gives what was last on the bus, which is mostly the address's high half.
 */
static void _MakeMemory(void) {
    static const struct { uint16_t at,size; } where[5] = { { 0x0400,0x0C00 },{ 0x2000,0x2000 },{ 0x4000,0x2000 },{ 0x6000,0x2000 },{ 0xA000,0x2000 } };
    for (int a = 0;a < 0xC000;a++) if (a < 0x8000 || a >= 0x9000) mchMemory[a] = a >> 8;
    const int cartridge = CARLoad(mchMemory);
    memset(canWrite,0,sizeof(canWrite));
    canWrite[0] = canWrite[4] = canWrite[5] = canWrite[6] = canWrite[7] = true;
    memset(mchMemory,0,0x400);memset(mchMemory + 0x1000,0,0x1000);memset(mchMemory + 0x9400,0xF0,0x400);
    for (int i = 0;i < 5;i++) {
        if (!(blocks & (1 << i)) || (cartridge & (1 << i))) continue;
        memset(mchMemory + where[i].at,0,where[i].size);
        memset(canWrite + where[i].at / 0x400,true,where[i].size / 0x400);
    }
}

void MCHReset(void) {
    over = 0;rate = 1;blocks = nextBlocks;
    D41Destroy();                                                                   // (Before the clock it follows changes)
    if (MCH_LINES != timings[hertz == 60].lines) { mchTiming = timings[hertz == 60];VIDRedraw(); }
    D41SetClock(MCH_CLOCK);
    memcpy(mchMemory + 0xE000,kernals[hertz == 60],0x2000);
    _MakeMemory();
    AUDReset();VICReset();
    line = 0;lines = MCH_LINES;lineStart = frameStart = clock;VICStartFrame();VICStartLine(0);
    VIAReset(&via1,clock);VIAReset(&via2,clock);
    for (int line = VIA_CA1;line <= VIA_CB2;line++) { VIASetControlLine(&via1,line,true,clock);VIASetControlLine(&via2,line,true,clock); }
    DRVReset();_Look1541();_Outputs(clock);
    CPUReset();
    #ifdef CPU_DEBUGGER
    DBGAfterReset();
    #endif
}

void MCHSetROMs(const ROMFILE *roms) {
    memcpy(mchMemory + 0x8000,roms[ROM_CHARACTERS].data,0x1000);
    memcpy(mchMemory + 0xC000,roms[ROM_BASIC].data,0x2000);
    memcpy(kernals[0],roms[ROM_KERNAL_PAL].data,0x2000);
    memcpy(kernals[1],roms[(roms[ROM_KERNAL_NTSC].data != NULL) ? ROM_KERNAL_NTSC : ROM_KERNAL_PAL].data,0x2000);
    rom1541 = roms[ROM_1541].data;
}
