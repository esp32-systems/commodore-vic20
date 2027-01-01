// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      settings.c
//      Purpose :   The settings, and keeping them in a file on the storage.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file is vic20.cfg : a line for each, its name and value. A line that isn't known, or a value that
//      can't be, is ignored. It is written when the menu closes, if something was changed. The command
//      line's options are used after it is read. (From the Spectrum Next emulator's next_settings.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "input.h"
#include "vic20_module.h"
#include "drives_module.h"
#include "sound_module.h"
#include "display_module.h"
#include "storage_module.h"

#ifdef RUNTIME
#define FILE_NAME       "/vic20.cfg"
#else
#define FILE_NAME       "/software/commodore-vic20/vic20.cfg"                       // The rest of the card is for other things.
#endif
#define FILE_SIZE       (2048)                                                      // The most that is read
#define USUAL_VOLUME    (70)

static int volume = USUAL_VOLUME;

int SETGetVolume(void) { return volume; }
void SETSetVolume(int percent) { volume = percent;SNDSetVolume(percent); }

static int _GetTurbo(void) { return MCHGetTurbo(); }
static void _SetTurbo(int n) { MCHSetTurbo(n != 0); }
static int _GetReal(void) { return MCHGetReal1541(); }
static void _SetReal(int n) { MCHSetReal1541(n != 0); }

//
//      The board's display, 50Hz or 60Hz. It is needed before the rest, and a monitor may not show 50Hz. So that is
//      tried : the file says 60 again as soon as it has started, until someone who can see it says to keep it.
//
static int display = 60;
static bool trying = false,tryNext = false;

int SETGetDisplay(void) { return display; }
void SETSetDisplay(int hertz) { display = hertz; }
bool SETIsTrying(void) { return trying; }
void SETKeepDisplay(void) { trying = false;display = DSPGetRefresh(); }
bool SETTryDisplay(void) {                                                          // From the next start
    display = 110 - DSPGetRefresh();tryNext = display == 50;
    const bool ok = SETSave();
    tryNext = false;
    return ok;
}

static const struct {
    const char *name;
    int low,high;                                                                   // What it can be
    int (*get)(void);
    void (*set)(int value);
} settings[] = {
    { "hertz",50,60,MCHGetChosenHertz,MCHSetHertz },
    { "memory",0,31,MCHGetChosenBlocks,MCHSetBlocks },                              // BLOCK_..., added
    { "display",50,60,SETGetDisplay,SETSetDisplay },
    { "turbo",0,1,_GetTurbo,_SetTurbo },
    { "tapesfast",0,1,MCHGetTapesFast,MCHSetTapesFast },
    { "loading1541",0,2,MCHGet1541Loading,MCHSet1541Loading },                      // As a real one, quick LOAD, and flat out too
    { "real1541",0,1,_GetReal,_SetReal },
    { "volume",0,100,SETGetVolume,SETSetVolume },
    { "mouse",0,1,INPGetMouse,INPSetMouse }                                         // It turns the paddles
};

#define SETTINGS        ((int)(sizeof(settings) / sizeof(settings[0])))

/**
 * @brief      Read only what the display is to be, before it is started.
 */
void SETReadDisplay(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    const int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    DSPSetRefresh((strstr(data,"display 50") != NULL) ? 50 : 60);
    trying = strstr(data,"trydisplay 1") != NULL && DSPGetRefresh() == 50;
}

/**
 * @brief      Read the settings, if there are any. The storage must have been started.
 */
void SETLoad(void) {
    char data[FILE_SIZE+1];
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_READ) : -1;
    if (h < 0) return;
    int32_t size = FSRead(h,data,FILE_SIZE);
    FSClose(h);
    data[size < 0 ? 0 : size] = '\0';
    for (char *line = strtok(data,"\r\n");line != NULL;line = strtok(NULL,"\r\n")) {
        char *value = strchr(line,' ');
        if (value == NULL) continue;
        *value++ = '\0';
        const int number = atoi(value);
        if (strncmp(line,"drive",5) == 0 && atoi(line + 5) >= 8 && !DRVInsert(atoi(line + 5) - 8,value)) LOG("There is no %s",value);
        if (strcmp(line,"cartridge") == 0 && !CARInsert(value)) LOG("There is no %s",value);
        if (strcmp(line,"tape") == 0 && !TAPInsert(value)) LOG("There is no %s",value);
        if (strcmp(line,"cartridgehertz") == 0 && CARWhere(0)[0] != '\0') MCHUseHertz((number == 60) ? 60 : 50);
        if (strcmp(line,"cartridgememory") == 0 && CARWhere(0)[0] != '\0') MCHUseBlocks(number);
        for (int i = 0;i < SETTINGS;i++)
            if (strcmp(line,settings[i].name) == 0 && number >= settings[i].low && number <= settings[i].high) settings[i].set(number);
    }
    if (trying) { display = 60;SETSave(); }
}

/**
 * @brief      Write the settings.
 *
 * @return     false if they can't be.
 */
bool SETSave(void) {
    char data[FILE_SIZE];
    int size = 0;
    for (int i = 0;i < SETTINGS;i++) size += snprintf(data + size,sizeof(data) - size,"%s %d\n",settings[i].name,settings[i].get());
    for (int i = 0;i < DRV_UNITS;i++) size += snprintf(data + size,sizeof(data) - size,"drive%d %s\n",i + 8,DRVWhere(i));
    for (int i = 0;CARWhere(i)[0] != '\0' && size < (int)sizeof(data);i++) size += snprintf(data + size,sizeof(data) - size,"cartridge %s\n",CARWhere(i));
    if (CARWhere(0)[0] != '\0' && size < (int)sizeof(data))                         // It is still in next time, so needs what it has now.
        size += snprintf(data + size,sizeof(data) - size,"cartridgehertz %d\ncartridgememory %d\n",MCHGetHertz(),MCHGetBlocks());
    if (TAPWhere()[0] != '\0' && size < (int)sizeof(data)) size += snprintf(data + size,sizeof(data) - size,"tape %s\n",TAPWhere());
    if (tryNext && size < (int)sizeof(data)) size += snprintf(data + size,sizeof(data) - size,"trydisplay 1\n");
    if (size >= (int)sizeof(data)) return false;
    int32_t h = STGIsAvailable() ? FSOpenMode(FILE_NAME,FSMODE_WRITE | FSMODE_CREATE) : -1;
    if (h < 0) return false;
    bool ok = FSWrite(h,data,size) == size;
    return FSClose(h) >= 0 && ok;
}
