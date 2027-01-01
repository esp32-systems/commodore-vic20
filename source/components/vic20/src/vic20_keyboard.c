// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vic20_keyboard.c
//      Purpose :   The keyboard, joystick, paddles, and typing by itself.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      PC key          VIC-20 key              PC key          VIC-20 key
//      Backspace       INST/DEL                Left Alt        Commodore
//      Home            CLR/HOME                Escape, End     RUN/STOP
//      Insert          Pound                   Page Down       RESTORE
//      Delete          Up arrow                `               Left arrow
//      [  ]            @  *                    '  =            :  =
//      \               + (and the two keys that only ISO keyboards have, as one of them is \ on a British one)
//
//      The numeric keypad is the joystick.
//

#include <string.h>
#include "common_module.h"
#include "vic20_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "hid_module.h"

#define SHIFTED         (8)
#define RIGHT_SHIFT     (0x64)
#define NOTHING         (0xFF)

static const uint8_t keyMap[][2] = {
    { KEY_BACKSPACE,0x00 },{ KEY_ENTER,0x01 },{ KEY_RIGHT,0x02 },{ KEY_LEFT,0x02|SHIFTED },
    { KEY_F7,0x03 },{ KEY_F8,0x03|SHIFTED },{ KEY_F1,0x04 },{ KEY_F2,0x04|SHIFTED },
    { KEY_F3,0x05 },{ KEY_F4,0x05|SHIFTED },{ KEY_F5,0x06 },{ KEY_F6,0x06|SHIFTED },
    { KEY_DOWN,0x07 },{ KEY_UP,0x07|SHIFTED },
    { KEY_3,0x10 },{ KEY_W,0x11 },{ KEY_A,0x12 },{ KEY_4,0x13 },{ KEY_Z,0x14 },{ KEY_S,0x15 },{ KEY_E,0x16 },{ KEY_LEFTSHIFT,0x17 },
    { KEY_5,0x20 },{ KEY_R,0x21 },{ KEY_D,0x22 },{ KEY_6,0x23 },{ KEY_C,0x24 },{ KEY_F,0x25 },{ KEY_T,0x26 },{ KEY_X,0x27 },
    { KEY_7,0x30 },{ KEY_Y,0x31 },{ KEY_G,0x32 },{ KEY_8,0x33 },{ KEY_B,0x34 },{ KEY_H,0x35 },{ KEY_U,0x36 },{ KEY_V,0x37 },
    { KEY_9,0x40 },{ KEY_I,0x41 },{ KEY_J,0x42 },{ KEY_0,0x43 },{ KEY_M,0x44 },{ KEY_K,0x45 },{ KEY_O,0x46 },{ KEY_N,0x47 },
    { KEY_BACKSLASH,0x50 },{ KEY_HASHTILDE,0x50 },{ KEY_102ND,0x50 },{ KEY_P,0x51 },{ KEY_L,0x52 },{ KEY_MINUS,0x53 },{ KEY_DOT,0x54 },{ KEY_APOSTROPHE,0x55 },
    { KEY_LEFTBRACE,0x56 },{ KEY_COMMA,0x57 },
    { KEY_INSERT,0x60 },{ KEY_RIGHTBRACE,0x61 },{ KEY_SEMICOLON,0x62 },{ KEY_HOME,0x63 },{ KEY_RIGHTSHIFT,0x64 },
    { KEY_EQUAL,0x65 },{ KEY_DELETE,0x66 },{ KEY_SLASH,0x67 },
    { KEY_1,0x70 },{ KEY_GRAVE,0x71 },{ KEY_LEFTCTRL,0x72 },{ KEY_RIGHTCTRL,0x72 },
    { KEY_2,0x73 },{ KEY_SPACE,0x74 },{ KEY_LEFTALT,0x75 },{ KEY_Q,0x76 },{ KEY_END,0x77 },
    { KEY_ESC,0x77 },
};
static const uint8_t keypad[][2] = {                                                // A joystick
    { KEY_KP8,JOY_UP },{ KEY_KP2,JOY_DOWN },{ KEY_KP4,JOY_LEFT },{ KEY_KP6,JOY_RIGHT },{ KEY_KP7,JOY_UP | JOY_LEFT },
    { KEY_KP9,JOY_UP | JOY_RIGHT },{ KEY_KP1,JOY_DOWN | JOY_LEFT },{ KEY_KP3,JOY_DOWN | JOY_RIGHT },{ KEY_KP0,JOY_FIRE },
    { KEY_KP5,JOY_FIRE },{ KEY_KPENTER,JOY_FIRE },
};

static uint8_t matrix[8];                                                           // For each of VIA 2's port B's lines, its port A. Clear is pressed
static bool restore = false;
static uint8_t pads = 0,held = 0,joystick = 0,paddleBits = 0;
static int paddles[2] = { 255,255 };

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

static const char typeChars[] = "abcdefghijklmnopqrstuvwxyz0123456789 \n\":;,.=+-*/()!$<>?#%&'@[]^";
static const uint8_t typeKeys[] = {
    0x12,0x34,0x24,0x22,0x16,0x25,0x32,0x35,0x41,0x42,0x45,0x52,0x44,               // a-m
    0x47,0x46,0x51,0x76,0x21,0x15,0x26,0x36,0x37,0x11,0x27,0x31,0x14,               // n-z
    0x43,0x70,0x73,0x10,0x13,0x20,0x23,0x30,0x33,0x40,                              // 0-9
    0x74,0x01,0x73|SHIFTED,0x55,0x62,0x57,0x54,0x65,0x50,0x53,0x61,0x67,            // space ... /
    0x33|SHIFTED,0x40|SHIFTED,0x70|SHIFTED,0x13|SHIFTED,0x57|SHIFTED,0x54|SHIFTED,0x67|SHIFTED,
    0x10|SHIFTED,0x20|SHIFTED,0x23|SHIFTED,0x30|SHIFTED,0x56,0x55|SHIFTED,0x62|SHIFTED,0x66
};
static const uint8_t typeSpecial[][2] = {                                           // The C64's control codes
    { 0x03,0x77 },{ 0x13,0x63 },{ 0x93,0x63|SHIFTED },{ 0x14,0x00 },{ 0x11,0x07 },{ 0x91,0x07|SHIFTED },
    { 0x1D,0x02 },{ 0x9D,0x02|SHIFTED },{ 0x85,0x04 },{ 0x86,0x05 },{ 0x87,0x06 },{ 0x88,0x03 },
};

#define TYPE_FRAMES     (3)                                                         // A key is down, then up for 2
#define TYPE_WAIT       (10)                                                        // Frames the cursor must have been there

static char typing[512];
static int typeAt = -1,typeFrame = 0,typeWait = 0;                                  // -1 : not typing
static bool waitForUp = false;                                                      // The menu's RETURN or Escape may still be down

/**
 * @brief      Type some text : a key every 5 frames.
 */
void KEYType(const char *text) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = 0;typeFrame = typeWait = 0;waitForUp = true;
}

/**
 * @brief      The VIC-20 doesn't see the keys that are down now, until all have been let go : they were for the menu.
 */
void KEYWaitForRelease(void) { waitForUp = true; }
bool KEYIsTyping(void) { return typeAt >= 0; }
bool KEYIsWaiting(void) { return waitForUp; }                                       // For the keys to be let go

/**
 * @brief      The keys' numbers are a C64's : its rows 0 and 7 are the other way round here, and so are its columns 3 and 7.
 */
static void _Press(int at) {
    const int row = at >> 4,column = at & 7;
    matrix[(column == 3) ? 7 : (column == 7) ? 3 : column] &= ~(1 << ((row == 0) ? 7 : (row == 7) ? 0 : row));
    if (at & SHIFTED) _Press(RIGHT_SHIFT);
}

static void _PressTyped(void) {
    if (typeAt < 0) return;
    uint8_t c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return; }
    if (typeFrame == 0 && (typeAt == 0 || typing[typeAt - 1] == '\n') && typeWait < TYPE_WAIT) {
        const bool ready = mchMemory[0xCC] == 0 && mchMemory[0xC6] == 0 && mchMemory[0x2C] != 0;            // A new line : BASIC must want it.
        typeWait = ready ? typeWait + 1 : 0;
        return;
    }
    typeWait = 0;
    if (typeFrame < TYPE_FRAMES) {
        const bool upper = c >= 'A' && c <= 'Z';
        const char *p = strchr(typeChars,upper ? c + 32 : c);
        int at = (p != NULL) ? typeKeys[p - typeChars] | (upper ? SHIFTED : 0) : NOTHING;
        for (unsigned i = 0;i < sizeof(typeSpecial) / 2;i++) if (typeSpecial[i][0] == c) at = typeSpecial[i][1];
        if (at != NOTHING) _Press(at);
    }
    if (++typeFrame == TYPE_FRAMES + 2) { typeFrame = 0;typeAt++; }
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

void KEYSetJoystick(uint8_t bits) { pads = bits; }
void KEYHoldJoystick(uint8_t bits) { held = bits; }
uint8_t KEEPINRAM(KEYGetJoystick)(void) { return joystick; }
void KEYSetPaddles(int x,int y,uint8_t bits) { paddles[0] = x;paddles[1] = y;paddleBits = bits; }
int KEYGetPaddle(int n) { return paddles[n & 1]; }
bool KEYRestore(void) { return restore; }

void KEYUpdate(void) {
    memset(matrix,0xFF,sizeof(matrix));
    if (waitForUp) {                                                                // Before typing, or BASIC sees it again and again. Escape is RUN/STOP
        waitForUp = false;
        for (unsigned i = 0;i < sizeof(keyMap) / 2;i++) waitForUp |= KBDIsUSBKeyDown(keyMap[i][0]);
        if (waitForUp) { joystick = pads | held | paddleBits;restore = false;return; }
    }
    for (unsigned i = 0;i < sizeof(keyMap) / 2;i++) if (KBDIsUSBKeyDown(keyMap[i][0])) _Press(keyMap[i][1]);
    uint8_t bits = pads | held | paddleBits;
    for (unsigned i = 0;i < sizeof(keypad) / 2;i++) if (KBDIsUSBKeyDown(keypad[i][0])) bits |= keypad[i][1];
    joystick = bits;
    _PressTyped();
    restore = KBDIsUSBKeyDown(KEY_PAGEDOWN);
}

/**
 * @brief      VIA 2's port A, for the lines that port B has low.
 */
uint8_t KEEPINRAM(KEYReadA)(uint8_t b) {
    uint8_t result = 0xFF;
    for (int i = 0;i < 8;i++) if (!(b & (1 << i))) result &= matrix[i];
    return result;
}

/**
 * @brief      The other way round.
 */
uint8_t KEEPINRAM(KEYReadB)(uint8_t a) {
    uint8_t result = 0xFF;
    for (int i = 0;i < 8;i++) if (~matrix[i] & ~a & 0xFF) result &= ~(1 << i);
    return result;
}
