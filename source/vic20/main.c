// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   The Commodore VIC-20.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      In the runtime, these options can be given (help.txt has them too) :
//
//          -pal -ntsc          50Hz, or 60Hz
//          -memory <n>         memory added : 0, 3, 8, 16, 24 or 32 (24 and 3), in K
//          -start <file>       a program, cartridge, tape or disk, on the storage : started
//          -load <file>        the same, but from the PC (a program or a cartridge)
//          -cart <file>        a cartridge, on the storage. One in pieces has several of these
//          -tape <file>        a tape (.tap), on the storage. LOAD finds it playing
//          -8 -9 -10 -11 <what> what is in that drive : a D64, D71, D81 or G64, or a directory, on the storage
//          -fastdrive          drive 8 isn't a 1541, so is faster
//          -turbo              the CPU as fast as there is time for
//          -speed <n>          run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         run for n frames, then close
//          -screenshot <file>  save the display (a PPM file on the PC) when it closes
//          -dump <file>        save the 64K when it closes
//          -debug              start stopped, in the debugger (Scroll Lock)
//          -type <text>        type this once BASIC is ready. \n is RETURN
//

#include "vic20.h"
#include "vic20_module.h"
#include "control_module.h"
#include "drives_module.h"
#include "input.h"
#include "menu.h"
#include <string.h>
#include <stdlib.h>
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define FLAT_OUT_US     (14000)
static ROMFILE roms[MCH_ROMS + 1] = {                                               // In MCHROM's order
    { "basic-901486-01.bin",0x2000 },{ "kernal.901486-07.bin",0x2000 },{ "kernal.901486-06.bin",0x2000,true },
    { "chargen-901460-03.bin",0x1000 },{ "dos1541-325302-01+901229-05.bin",0x4000,true },{ NULL }
};

static int speed = -1;
static const char *disks[DRV_UNITS];
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL,*typeText = NULL,*loadFile = NULL,*startFile = NULL;
static int cartridges = 0;

static void _MoreMemory(int k) {
    MCHSetBlocks(((k % 8) ? BLOCK_3K : 0) | (k >= 8 ? BLOCK_1 : 0) | (k >= 16 ? BLOCK_2 : 0) | (k >= 24 ? BLOCK_3 : 0) | (k >= 32 ? BLOCK_3K : 0));
}

static bool isGiven = false;                                                        // The machine was, in the options

static void _Machine(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-pal") == 0) { MCHSetHertz(50);isGiven = true; }
        if (strcmp(option,"-ntsc") == 0) { MCHSetHertz(60);isGiven = true; }
        if (strcmp(option,"-memory") == 0 && value != NULL) { _MoreMemory(atoi(value));isGiven = true; }
    }
}

static void _Options(void) {
    _Machine();
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-slowdrive") == 0) MCHSet1541Loading(MCH_LOAD_REAL);
        if (strcmp(option,"-fastdrive") == 0) MCHSetReal1541(false);
        if (strcmp(option,"-turbo") == 0) MCHSetTurbo(true);
        if (value == NULL) continue;
        if (option[0] == '-' && atoi(option + 1) >= 8 && atoi(option + 1) < 8 + DRV_UNITS) disks[atoi(option + 1) - 8] = value;
        if (strcmp(option,"-cart") == 0) {
            if (cartridges++ == 0) CARInsert("");                                   // (Not with the settings' one)
            if (!CARInsert(value)) LOG("%s can't be used as a cartridge",value);
        }
        if (strcmp(option,"-tape") == 0) { if (TAPInsert(value)) TAPPlay(true); else LOG("%s can't be used as a tape",value); }
        if (strcmp(option,"-start") == 0) startFile = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
    }
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();MCHRunFrame(true);
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0;a < 0x10000;a++) fputc(MCHPeek(a),f);
    return fclose(f) == 0;
}

#ifdef CPU_DEBUGGER
static uint8_t _ReadPage(int page,uint16_t a) { return MCHPeek(a); }

/**
 * @brief      The machine's own part of the debugger's screen. Cycles are since the frame began.
 */
static void _Information(int item,const char **name,char *value) {
    static const char *names[] = { "LIN","CYC","COL","ROW","MEM","1PA","2PA","2PB","TAP" };
    *name = names[item];
    switch (item) {
        case 0:     sprintf(value,"%d",vic.raster);break;
        case 1:     sprintf(value,"%d",MCHFrameCycle());break;
        case 2:     sprintf(value,"%d",vic.reg[2] & 0x7F);break;
        case 3:     sprintf(value,"%d",(vic.reg[3] >> 1) & 0x3F);break;
        case 4:     sprintf(value,"%02X",vic.reg[5]);break;
        case 5:     sprintf(value,"%02X",VIAGetPortOutputs(&via1,VIA_PORT_A,MCHNow()));break;
        case 6:     sprintf(value,"%02X",VIAGetPortOutputs(&via2,VIA_PORT_A,MCHNow()));break;
        case 7:     sprintf(value,"%02X",VIAGetPortOutputs(&via2,VIA_PORT_B,MCHNow()));break;
        case 8:     sprintf(value,"%d%%",TAPPosition());break;
    }
}
#endif

static void _Type(void) {
    char *text = strdup(typeText),*to = text;
    for (const char *p = typeText;*p != '\0';p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    *to = '\0';
    KEYType(text);
    free(text);typeText = NULL;
}

/**
 * @brief      Start a file of the PC's.
 */
static bool _Load(void) {
    static uint8_t data[0x10000];
    FILE *f = fopen(loadFile,"rb");
    const int size = (f == NULL) ? 0 : (int)fread(data,1,sizeof(data),f);
    if (f != NULL) fclose(f);
    return PRGRun(loadFile,data,size);
}

int MAINPROGRAM(void) {
    STGInitialise();SETReadDisplay();                                               // (It says what the display is.)
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    if (!VIDInitialise()) { LOG("Not enough memory");return 1; }
    CTLSetWaiting(true);
    if (!ROMLoad("commodore-vic20",roms,CTLUpdate)) return 1;
    if (roms[ROM_KERNAL_NTSC].data == NULL) LOG("There is no %s, so NTSC has the PAL KERNAL",roms[ROM_KERNAL_NTSC].name);
    if (roms[ROM_1541].data == NULL) LOG("There is no %s, so drive 8 isn't a 1541",roms[ROM_1541].name);
    MCHSetROMs(roms);
    for (int i = 0;i < MCH_ROMS;i++) if (i != ROM_1541) ROMFree(&roms[i]);
    CTLSetWaiting(false);
    if (AUDInitialise(SNDGetSampleFrequency())) SNDSetSource(AUDFill);
    INPInitialise();
    DRVReset();
    SETSetVolume(SETGetVolume());
    SETLoad();
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MCHPeek,_Information,MCHReset);
    DBGSetPages(_ReadPage,1,0);
    DBGSetIdle(CTLUpdate);                                                          // Commands work in it too.
    #endif
    _Options();
    for (int i = 0;i < DRV_UNITS;i++) if (disks[i] != NULL) DRVInsert(i,disks[i]);
    MCHReset();
    if (startFile != NULL && !PRGRunFile(startFile)) LOG("%s can't be started",startFile);
    if (loadFile != NULL && !_Load()) LOG("%s can't be started",loadFile);
    if (isGiven && (startFile != NULL || loadFile != NULL)) { _Machine();MCHReset(); } // What the options say goes before what it chose.
    if (speed >= 0) MCHSetSpeed(speed);
    #ifndef RUNTIME
    LOG("Internal memory : %d free, %d of it for DMA",(int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
        (int)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    #endif
    LOG("VIC-20 started");
    MCHSTATISTICS *s = MCHGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (MCHUpdate()) {
            enough = framesWanted != 0 && s->frames >= framesWanted;
            PRGFrame();
            if (typeText != NULL && s->frames >= 10) _Type();                       // (It waits for BASIC.)
            if (s->frames % 500 == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of 500 drawn, %dus out of step",(int)((s->busy - last.busy) / (500 * 200)),(int)(s->drawn - last.drawn),s->outOfStep);
                last = *s;
            }
            if (enough || MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
