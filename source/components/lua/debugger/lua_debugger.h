// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      lua_debugger.h
//      Purpose :   The debugger, for Lua
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Compiled when CPU_DEBUGGER is defined. It fills the display while the program is stopped. The keys are in debugger.c.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>

void DBGStartStopped(void);                                                         // Stop at the first line (-debug)
bool DBGKey(uint8_t code);                                                          // One has gone down : true if it is the debugger's. (The keyboard's task)
void DBGUpdate(void);                                                               // Call it all the time
void DBGGo(int kind);                                                               // P8_GO and so on
bool DBGIsShowing(void);                                                            // Its screen is on the display
