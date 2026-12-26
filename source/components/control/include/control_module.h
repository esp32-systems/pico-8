// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control_module.h
//      Purpose :   Control of the machine from the PC, over the serial link, interface.
//      Date :      11th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include "common_module.h"

void CTLUpdate(void);                                                               // Do any commands that have come.
void CTLSetInput(void (*hold)(int player,uint8_t bits),void (*type)(const char *text));     // What holds buttons, and types
const char *CTLStartWanted(void);                                                   // START came : a cartridge's name. Or NULL
