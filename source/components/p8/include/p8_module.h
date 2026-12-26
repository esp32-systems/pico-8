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

//
//      Running one (p8_run.cpp). P8Tick() is called 60 times a second, and a cartridge runs for as much of that as it needs.
//
enum { P8_LEFT = 1,P8_RIGHT = 2,P8_UP = 4,P8_DOWN = 8,P8_O = 16,P8_X = 32,P8_MENU = 64 };
typedef enum { P8_EMPTY,P8_RUNNING,P8_STOPPED,P8_FAILED } P8STATE;

bool P8Initialise(void);
bool P8Start(P8CART *cart,const char *parameter);                                   // Takes it : its program is then empty
void P8Stop(void);
void P8Tick(void);
P8STATE P8GetState(void);
const char *P8GetMessage(void);                                                     // Why it stopped
void P8SetButtons(int player,uint8_t bits);
void P8SetMouse(int x,int y,int buttons,int wheel);
void P8TypeKey(uint8_t key);
float P8GetLoad(void);                                                              // What stat(1) says : 1 is all of a frame
int P8GetRate(void);                                                                // Frames a second : 60, 30, or fewer if it can't keep up
uint32_t P8GetFrames(void);                                                         // Shown, since it started
void P8GetPicture(uint8_t *to);                                                     // 128 x 128 : each is 0 to 15, or 128 to 143 for the other 16 colours
void P8GetSound(int16_t *to,int count);                                           // 22050 a second
extern const uint8_t p8Colours[32][3];                                              // The palette, and the others from 16
//
//      Pause menu entries, which the cartridge adds
//
const char *P8GetMenuItem(int n);                                                   // 1 to 5, or NULL
bool P8ChooseMenuItem(int n,int buttons);                                           // true if the menu stays open
//
//      What it asks of whoever runs it. Set before P8Initialise.
//
typedef struct {
    bool (*loadCart)(const char *name,P8CART *cart);                                // Another, by the name that the cartridge gives
    bool (*saved)(const char *id,uint8_t *data,bool writes);                        // Its 256 bytes. false if there are none
    void (*log)(const char *text);                                                  // printh()
    void (*clock)(int *six,bool isLocal);                                           // Year, month, day, hour, minute, second
} P8HOST;
extern P8HOST p8Host;

#ifdef __cplusplus
}
#endif
