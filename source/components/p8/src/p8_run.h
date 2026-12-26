// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_run.h
//      Purpose :   What the Lua commands ask of the part that runs them
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
#pragma once

#include "p8_machine.h"
#include "lua.h"

extern P8CART p8Cart;                                                               // As it was loaded : reload() and cstore() use it
extern char p8Parameter[256];
extern bool p8IsStepped;

void RUNWait(lua_State *L);                                                         // flip()
void RUNAsk(lua_State *L,int what,const char *message);                             // Stop, and then do this. Doesn't come back
enum { ASK_STOP = 1,ASK_RESTART,ASK_LOAD };
int32_t RUNTime(void);                                                              // t(), as a FIX
bool RUNButton(int b,int player);
int RUNButtons(void);
bool RUNPressed(int b,int player);
int RUNPressedAll(void);
bool RUNKeyWaits(void);
int RUNGetKey(void);
void RUNGetMouse(int *x,int *y,int *buttons,int *wheel);
lua_State *RUNCurrent(void);                                                        // Where it is, when the other thread looks at it. Or NULL
void RUNHook(bool on);
void RUNSetMenuItem(int n,const char *label,bool hasCall);
void P8AddCommands(lua_State *L);                                                   // (p8_lua.cpp)
bool P8CallMenu(lua_State *L,int n,int buttons);
bool P8SavedChanged(uint8_t *was);                                                  // What cartdata() keeps
extern char p8SavedID[65];
