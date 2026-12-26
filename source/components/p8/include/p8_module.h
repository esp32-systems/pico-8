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
#include <stdio.h>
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
void P8KeepTime(bool on);                                                           // On the board : draw less if it is too slow for a cartridge
P8CART *P8NewCart(void);                                                             // An empty one, or NULL. It is too big for the stack
void P8DeleteCart(P8CART *cart);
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
void P8Restart(void);
void P8Tick(void);
P8STATE P8GetState(void);
const char *P8GetMessage(void);                                                     // Why it stopped
void P8SetButtons(int player,uint8_t bits);
void P8SetMouse(int x,int y,int buttons,int wheel);
void P8TypeKey(uint8_t key);
int P8KeysWaiting(void);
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
//      The debugger's (p8_debug.cpp). It stops before a line. What has stopped with an error can be looked at too
//
enum { P8_GO,P8_STEP,P8_OVER,P8_OUT };
void P8Break(void);                                                                 // At the next line that it runs
bool P8IsStopped(void);
uint32_t P8GetStops(void);                                                          // How many times it has
void P8Continue(int kind);
void P8SetBreakpoint(int line,bool on);
bool P8IsBreakpoint(int line);
uint64_t P8GetInstructions(void);                                                   // Since it started, nearly
int P8GetLevels(void);                                                              // Of Lua functions. 0 is where it is
int P8GetLevel(int level,char *name,int size);                                      // Its line, and what it is called
bool P8GetLocal(int level,int n,char *name,int nameSize,char *value,int size);      // From 0. false after the last
bool P8GetGlobal(int n,char *name,int nameSize,char *value,int size);               // Not functions. In order
int P8GetLineCount(void);
int P8GetSource(int line,char *to,int size);                                        // From 1. Its length
bool P8Evaluate(const char *text,char *result,int size);                            // An expression, or commands. Locals can be seen, not changed
uint8_t P8Peek(uint32_t address);
void P8Poke(uint32_t address,uint8_t data);
//
//      What it asks of whoever runs it. Set before P8Initialise.
//
typedef struct {
    bool (*loadCart)(const char *name,P8CART *cart);                                // Another, by the name that the cartridge gives
    bool (*saved)(const char *id,uint8_t *data,bool writes);                        // Its 256 bytes. false if there are none
    void (*log)(const char *text);                                                  // printh()
    bool (*isKeyDown)(int usbCode);                                                 // stat(28,code)
    void (*clock)(int *six,bool isLocal);                                           // Year, month, day, hour, minute, second
} P8HOST;
extern P8HOST p8Host;

//
//      Playing it, in time (p8_play.c, p8_video.c, p8_files.c)
//
#define MCH_FRAME_US    (16667)
#define MCH_MAX_SPEED   (16)
#define P8_RATE         (22050)
typedef struct { uint64_t busy;uint32_t frames,drawn;int outOfStep; } MCHSTATISTICS;

bool MCHInitialise(int soundRate);
bool MCHUpdate(void);                                                               // Run a tick if it is time for one. Call it all the time
void MCHSetSpeed(int times);                                                        // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // and then pause
uint32_t MCHFramesLeft(void);
MCHSTATISTICS *MCHGetStatistics(void);
void MCHSetSamples(FILE *file);                                                     // Keep the sound too
void MCHRedraw(void);                                                               // All of the picture, now
void MCHFillSound(int16_t *stereo,int frames);                                      // (The sound's task)
bool VIDInitialise(void);
bool VIDReady(void);
void VIDShow(bool all);
#define VID_SCALE       (5)
#define VID_LEFT        (320)
#define VID_TOP         (40)

void FILInitialise(void);                                                           // Before P8Initialise
bool FILStart(const char *name,const char *parameter);                              // A cartridge on the storage. false : P8CartError()
bool FILStartData(const char *name,const uint8_t *data,int size);                   // or one that has been read
void FILStartOwn(void);                                                             // The one that says what to do
const char *FILWhere(void);                                                         // Which is in, or ""
bool FILIsCart(const char *name);

#ifdef __cplusplus
}
#endif
