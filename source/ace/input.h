// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.h
//      Purpose :   Keys for the emulator itself, gamepads, and typing by itself
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

void INPInitialise(void);
void INPUpdate(void);                                                               // All the time,
void INPFrame(void);                                                                // and after each frame
void INPRestart(void);                                                              // Turn it off and on
void INPTypeWhenReady(const char *text);                                            // \\n in it is RETURN
bool INPStartFile(const char *name);                                                // A tape or a snapshot, on the storage
bool INPStartSnapshot(const uint8_t *data,int size);
void INPStartTape(void);                                                            // Restart, and run the tape's first program
