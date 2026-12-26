// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_module.h
//      Purpose :   The machine that runs PICO-8's cartridges
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define P8_CART_SIZE        (0x4300)                                                // What of a cartridge isn't its program
#define P8_CODE_SIZE        (0x3D00)                                                // Its program, packed

//
//      A cartridge (p8_cart.c)
//
typedef struct {
    uint8_t data[P8_CART_SIZE];                                                     // As it is in memory : sprites, map, flags, music and sounds
    char *code;                                                                     // Its Lua, in PICO-8's own characters, and a 0
    size_t codeSize;
    int version;
} P8CART;

bool P8LoadCart(P8CART *cart,const uint8_t *file,size_t size);                      // .p8, .p8.png or .p8.rom, by what is in it
void P8FreeCart(P8CART *cart);
const char *P8CartError(void);                                                      // Why it wasn't one
size_t P8FromUTF8(const char *text,size_t size,char *to);                           // To its own characters. Never longer
size_t P8Unpack(const uint8_t *data,size_t size,char *to,size_t room);              // A packed program. 0 if it is wrong
//
//      A picture (p8_png.c) : 8 bits a colour, with or without alpha. As it is only for cartridges, nothing else is taken.
//
uint8_t *P8ReadPNG(const uint8_t *file,size_t size,int *width,int *height);         // RGBA, to be freed, or NULL

#ifdef __cplusplus
}
#endif
