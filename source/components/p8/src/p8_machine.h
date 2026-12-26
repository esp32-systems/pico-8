// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_machine.h
//      Purpose :   What the machine's parts share
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "p8_module.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef int32_t FIX;                                                                // 16 bits, and 16 more after the point
#define TO_FIX(n)       ((FIX)((uint32_t)(int32_t)(n) << 16))
#define TO_INT(f)       ((f) >> 16)                                                 // The one below

//
//      Memory (p8_memory.c)
//
extern uint8_t p8RAM[0x10000];

enum {                                                                              // Where things are. From the manual, and PICO-8's own wiki
    A_GFX = 0,A_SHARED = 0x1000,A_MAP = 0x2000,A_FLAGS = 0x3000,A_MUSIC = 0x3100,A_SFX = 0x3200,A_USER = 0x4300,A_FONT = 0x5600,A_SAVED = 0x5E00,
    A_PALETTE = 0x5F00,                                                             // Bit 4 is that it isn't drawn
    A_SHOWN = 0x5F10,                                                               // The display's palette
    A_CLIP = 0x5F20,                                                                // Left, top, and past the right and the bottom
    A_MARGIN = 0x5F24,A_COLOUR,A_CURSOR_X,A_CURSOR_Y,A_CAMERA_X,A_CAMERA_Y = 0x5F2A,A_MODE = 0x5F2C,A_DEVKIT,A_KEEP,
    A_PAUSE = 0x5F30,A_PATTERN = 0x5F31,A_PATTERN_FLAGS = 0x5F33,A_COLOUR_FLAGS,A_LINE_FLAGS,A_MISC,
    A_TLINE_MASK = 0x5F38,A_TLINE_FROM = 0x5F3A,A_LINE_X = 0x5F3C,A_LINE_Y = 0x5F3E,
    A_SPRITES_AT = 0x5F54,A_SCREEN_AT,A_MAP_AT,A_MAP_WIDTH,A_PRINT = 0x5F58,A_REPEAT = 0x5F5C,A_PLANES = 0x5F5E,A_HIGH_MODE,A_SECOND = 0x5F60
};

void MEMReset(void);                                                                // As it is when it is turned on
void MEMResetDrawing(void);                                                         // reset()
uint32_t MEMMap(uint32_t address);                                                  // Where it really is : the sprites and screen can be moved
int32_t MEMPeek(uint32_t address,int bytes);
void MEMPoke(uint32_t address,int32_t value,int bytes);
void MEMCopy(uint32_t to,uint32_t from,int32_t size);
void MEMSet(uint32_t to,int value,int32_t size);
//
//      Drawing (p8_draw.c). Everything is in whole pixels, before the camera. "colour" is as in Lua : it may have a pattern in it.
//
#define NO_COLOUR       ((FIX)0x80000000)                                           // The one that it had
extern uint32_t p8Cost;                                                             // What drawing has used of a frame, in the machine's cycles

void DRWColour(FIX colour);
void DRWClear(int colour);
void DRWClip(int x,int y,int w,int h,bool inOld);
void DRWPixel(int x,int y,FIX colour);
int DRWGetPixel(int x,int y);
int DRWGetSprite(int x,int y);
void DRWSetSprite(int x,int y,FIX colour);
void DRWLine(int x0,int y0,int x1,int y1,FIX colour);
void DRWRectangle(int x0,int y0,int x1,int y1,FIX colour,bool fills);
void DRWRounded(int x,int y,int w,int h,int r,FIX colour,bool fills);
void DRWCircle(int x,int y,int r,FIX colour,bool fills);
void DRWOval(int x0,int y0,int x1,int y1,FIX colour,bool fills);
void DRWSprites(int n,int x,int y,FIX w,FIX h,bool flipX,bool flipY);
void DRWStretch(int sx,int sy,int sw,int sh,int dx,int dy,int dw,int dh,bool flipX,bool flipY);
int DRWGetMap(int x,int y);
void DRWSetMap(int x,int y,int tile);
void DRWMap(int tx,int ty,int x,int y,int w,int h,int layers);
void DRWTextured(int x0,int y0,int x1,int y1,FIX mx,FIX my,FIX dx,FIX dy,int layers);
extern int p8TexturedBits;                                                          // tline(n) : how many bits of it are after the pixel
//
//      Printing (p8_print.c)
//
extern const uint8_t p8Font[256][5];
int DRWPrint(const uint8_t *text,size_t size,bool hasPlace,int x,int y,FIX colour); // How far right it got

//
//      Sound (p8_sound.c)
//
void SNDReset(void);
void SNDPlay(int n,int channel,int offset,int length);
void SNDMusic(int n,int fade,int mask);
int SNDStatus(int n);
int SNDSerial(uint32_t from,int size);
const uint8_t *SNDPrinted(const uint8_t *text,const uint8_t *end);

#ifdef __cplusplus
}
#endif
