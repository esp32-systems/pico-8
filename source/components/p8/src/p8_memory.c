// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_memory.c
//      Purpose :   The 64K that a cartridge can see
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The sprites and the screen can be moved, by 5F54 and 5F55. The two 8K blocks at 0 and 6000 then show what they were moved to.
//

#include <string.h>
#include "p8_machine.h"

uint8_t p8RAM[0x10000] __attribute__((aligned(4)));

void MEMResetDrawing(void) {
    memset(p8RAM + 0x5F00,0,0x40);
    for (int i = 0;i < 16;i++) {
        p8RAM[A_PALETTE + i] = p8RAM[A_SHOWN + i] = i;
        p8RAM[A_SECOND + i] = (i == 0) ? 0 : i;
    }
    memset(p8RAM + 0x5F54,0,12);memset(p8RAM + 0x5F70,0,16);
    p8RAM[A_PALETTE] |= 0x10;
    p8RAM[A_CLIP + 2] = p8RAM[A_CLIP + 3] = 128;
    p8RAM[A_COLOUR] = 6;
    p8RAM[A_LINE_FLAGS] = 1;
    p8RAM[A_SCREEN_AT] = 0x60;p8RAM[A_MAP_AT] = 0x20;p8RAM[A_MAP_WIDTH] = 128;
    p8RAM[A_PLANES] = 0xFF;
    p8TexturedBits = 13;
}

void MEMReset(void) { memset(p8RAM,0,sizeof(p8RAM));MEMResetDrawing(); }

uint32_t MEMMap(uint32_t a) {
    a &= 0xFFFF;
    if (a < 0x2000) return ((uint32_t)p8RAM[A_SPRITES_AT] << 8 | a) & 0xFFFF;
    if (a >= 0x6000 && a < 0x8000) return ((uint32_t)p8RAM[A_SCREEN_AT] << 8 | (a & 0x1FFF)) & 0xFFFF;
    return a;
}

static inline bool _IsMoved(void) { return p8RAM[A_SPRITES_AT] != 0 || p8RAM[A_SCREEN_AT] != 0x60; }

int32_t MEMPeek(uint32_t a,int bytes) {
    uint32_t v = 0;
    const bool isMoved = _IsMoved();
    for (int i = 0;i < bytes;i++) { const uint32_t at = (a + i) & 0xFFFF;v |= (uint32_t)p8RAM[isMoved ? MEMMap(at) : at] << (i * 8); }
    return v;
}

void MEMPoke(uint32_t a,int32_t value,int bytes) {
    const bool isMoved = _IsMoved();
    for (int i = 0;i < bytes;i++) { const uint32_t at = (a + i) & 0xFFFF;p8RAM[isMoved ? MEMMap(at) : at] = value >> (i * 8); }
}

void MEMCopy(uint32_t to,uint32_t from,int32_t size) {
    if (size <= 0) return;
    if (size > 0x10000) size = 0x10000;
    to &= 0xFFFF;from &= 0xFFFF;
    if (!_IsMoved() && to + size <= 0x10000 && from + size <= 0x10000) { memmove(p8RAM + to,p8RAM + from,size);return; }
    if (to <= from) for (int32_t i = 0;i < size;i++) p8RAM[MEMMap(to + i)] = p8RAM[MEMMap(from + i)];
    else for (int32_t i = size - 1;i >= 0;i--) p8RAM[MEMMap(to + i)] = p8RAM[MEMMap(from + i)];
}

void MEMSet(uint32_t to,int value,int32_t size) {
    if (size > 0x10000) size = 0x10000;
    for (int32_t i = 0;i < size;i++) p8RAM[MEMMap(to + i)] = value;
}
