// The sine, less 4 times the angle, for each 1/16384 of a turn up to a quarter ; and the arctangent, in turns, of 0 to 1 in 2048ths. Both are
// rounded to the nearest 1/65536. They are worked out when it starts.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

static uint16_t sintable[4097],atantable[2049];

static void TrigStart(void) {
    const double turn = 6.283185307179586;
    if (atantable[2048] != 0) return;
    for (int i = 0;i <= 4096;i++) sintable[i] = (uint16_t)(floor(sin(turn * i / 16384) * 65536 + 0.5) - i * 16);
    for (int i = 0;i <= 2048;i++) atantable[i] = (uint16_t)floor(atan(i / 2048.0) / turn * 65536 + 0.5);
}
