// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys that aren't the VIC-20's, the joystick, and the paddles.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // Call it all the time
int INPGetMouse(void);                                                              // Does it turn the paddles ?
void INPSetMouse(int n);
