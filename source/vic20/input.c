// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys that aren't the VIC-20's, the joystick, and the paddles.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Print Screen    The menu
//      Ctrl-Escape     Restart
//      Ctrl-F12        Turbo, on or off
//

#include <string.h>
#include "vic20.h"
#include "vic20_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

static volatile bool resetWanted = false,turboWanted = false;
static int useMouse = 1;

#define MOUSE_SLOWER    (4)                                                         // A paddle has 256 places.

int INPGetMouse(void) { return useMouse; }
void INPSetMouse(int n) { useMouse = n; }

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    if (DBGIsStopped()) return;                                                     // They are the debugger's.
    #endif
    const bool ctrl = (modifiers & 0x11) != 0;
    if (code == KEY_ESC && ctrl) resetWanted = true;
    if (code == KEY_F12 && ctrl) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

static uint8_t _Pad(int n) {
    const HIDGAMEPAD *p = HIDReadGamepad(n);
    if (p == NULL || !p->connected) return 0;
    return (p->dy < 0 ? JOY_UP : 0) | (p->dy > 0 ? JOY_DOWN : 0) | (p->dx < 0 ? JOY_LEFT : 0) | (p->dx > 0 ? JOY_RIGHT : 0) | ((p->a || p->b || p->x || p->y) ? JOY_FIRE : 0);
}

/**
 * @brief      The mouse turns the paddles : one across, the other up and down. Theirs go down as they are turned right.
 */
static void _Paddles(void) {
    static int at[2] = { 128 * MOUSE_SLOWER,128 * MOUSE_SLOWER };
    int32_t x,y,buttons;
    if (!HIDGetMouseMovement(&x,&y) || !useMouse) return;
    HIDGetMouseStatus(NULL,NULL,&buttons);
    buttons = (buttons & 1) | ((buttons & 4) >> 1) | ((buttons & 2) << 1);      // Here 2 is the right one, and 4 the middle one.
    at[0] -= x;at[1] -= y;
    for (int i = 0;i < 2;i++) at[i] = (at[i] < 0) ? 0 : (at[i] > 256 * MOUSE_SLOWER - 1) ? 256 * MOUSE_SLOWER - 1 : at[i];
    KEYSetPaddles(at[0] / MOUSE_SLOWER,at[1] / MOUSE_SLOWER,((buttons & 1) ? JOY_LEFT : 0) | ((buttons & 2) ? JOY_RIGHT : 0));
}

void INPUpdate(void) {
    KEYSetJoystick(_Pad(0) | _Pad(1));
    _Paddles();
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;PRGCancel();MCHReset(); }
}
