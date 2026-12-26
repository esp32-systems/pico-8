// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   The keyboard, gamepads and mouse, as a cartridge sees them
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // All the time
void INPType(const char *text);                                                     // \\n in it is RETURN
void INPHoldButtons(int player,uint8_t bits);                                       // As if a pad did (control.py)
void INPSetSwapped(int on);                                                         // Which of a pad's buttons is O
int INPGetSwapped(void);
