// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_draw.c
//      Purpose :   Drawing
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Everything goes through what is at 5F00 : a palette, a pattern, a camera, and a rectangle outside of which nothing is drawn.
//      A pen has all of that ready, for one shape.
//

#include <stdlib.h>
#include <string.h>
#include "p8_machine.h"

uint32_t p8Cost = 0;
int p8TexturedBits = 13;

typedef struct {
    uint8_t *screen;
    int left,top,right,bottom;                                                      // Inside, and just past it
    int x,y;                                                                        // The camera
    uint16_t pattern;                                                               // Bit 15 is its top left
    uint8_t on,off;                                                                 // The colours where the pattern is 0, and 1
    bool hidesOff,isSolid,inverts;
    uint8_t reads,writes;                                                           // Only these bits of what is there
} PEN;

static int _Short(int at) { return (int16_t)(p8RAM[at] | p8RAM[at + 1] << 8); }
static uint8_t *_Screen(void) { return p8RAM + ((p8RAM[A_SCREEN_AT] << 8) & 0xE000); }
static const uint8_t *_Sprites(void) { return p8RAM + ((p8RAM[A_SPRITES_AT] << 8) & 0xE000); }

void DRWColour(FIX colour) {
    if (colour == NO_COLOUR) return;
    p8RAM[A_COLOUR] = colour >> 16;
    if ((p8RAM[A_COLOUR_FLAGS] & 1) && (colour & 0x10000000)) {
        p8RAM[A_PATTERN] = colour;p8RAM[A_PATTERN + 1] = colour >> 8;
        p8RAM[A_PATTERN_FLAGS] = (colour >> 24) & 7;
    }
}

static void _Start(PEN *p) {
    p->screen = _Screen();
    p->left = p8RAM[A_CLIP] & 0x7F;p->top = p8RAM[A_CLIP + 1] & 0x7F;
    p->right = p8RAM[A_CLIP + 2];p->bottom = p8RAM[A_CLIP + 3];
    if (p->right > 128) p->right = 128;
    if (p->bottom > 128) p->bottom = 128;
    p->x = _Short(A_CAMERA_X);p->y = _Short(A_CAMERA_Y);
    p->pattern = p8RAM[A_PATTERN] | p8RAM[A_PATTERN + 1] << 8;
    p->hidesOff = p8RAM[A_PATTERN_FLAGS] & 1;p->inverts = false;
    const uint8_t planes = p8RAM[A_PLANES];
    p->writes = planes & 15;p->reads = planes >> 4;
}

static void _Pen(PEN *p,FIX colour) {
    DRWColour(colour);
    _Start(p);
    const uint8_t c = p8RAM[A_COLOUR];
    p->on = p8RAM[A_PALETTE + (c & 15)] & 15;p->off = p8RAM[A_PALETTE + (c >> 4)] & 15;
    if (p8RAM[A_PATTERN_FLAGS] & 4) { const uint8_t both = p8RAM[A_SECOND + p->on];p->on = both & 15;p->off = both >> 4; }
    p->isSolid = p->pattern == 0 || (p->on == p->off && !p->hidesOff);
    p->inverts = colour != NO_COLOUR && (p8RAM[A_COLOUR_FLAGS] & 2) && (colour & 0x18000000) == 0x18000000;
}

static inline void _Put(const PEN *p,uint8_t *at,bool isRight,uint8_t colour) {
    if (p->writes != 15 || p->reads != 15) {
        const uint8_t was = isRight ? *at >> 4 : *at & 15;
        colour = (was & ~p->writes) | (colour & p->writes & p->reads);
    }
    *at = isRight ? (*at & 0x0F) | colour << 4 : (*at & 0xF0) | colour;
}

static inline void _Dot(const PEN *p,int x,int y) {                                 // On the screen
    if (x < p->left || x >= p->right || y < p->top || y >= p->bottom) return;
    uint8_t colour = p->on;
    if (!p->isSolid && ((p->pattern >> (15 - ((y & 3) * 4 + (x & 3)))) & 1)) { if (p->hidesOff) return; colour = p->off; }
    _Put(p,p->screen + y * 64 + (x >> 1),x & 1,colour);
}

static void _Row(const PEN *p,int x0,int x1,int y) {                                // From x0 to x1
    if (y < p->top || y >= p->bottom) return;
    if (x0 < p->left) x0 = p->left;
    if (x1 >= p->right) x1 = p->right - 1;
    if (x0 > x1) return;
    p8Cost += (x1 - x0 + 1) >> 1;
    if (p->isSolid && p->writes == 15 && p->reads == 15) {
        uint8_t *line = p->screen + y * 64;
        if (x0 & 1) { line[x0 >> 1] = (line[x0 >> 1] & 0x0F) | p->on << 4;x0++; }
        if (!(x1 & 1)) { line[x1 >> 1] = (line[x1 >> 1] & 0xF0) | p->on;x1--; }
        if (x1 > x0) memset(line + (x0 >> 1),p->on * 0x11,(x1 - x0 + 1) >> 1);
        return;
    }
    for (;x0 <= x1;x0++) _Dot(p,x0,y);
}

static void _Span(const PEN *p,int x0,int x1,int y) {                               // Of a filled shape : or all but that
    if (!p->inverts) { _Row(p,x0,x1,y);return; }
    _Row(p,p->left,x0 - 1,y);_Row(p,x1 + 1,p->right - 1,y);
}
static void _Above(const PEN *p,int y0,int y1) {                                    // If it is inverted, what is above it and below
    if (!p->inverts) return;
    for (int y = p->top;y < p->bottom;y++) if (y < y0 || y > y1) _Row(p,p->left,p->right - 1,y);
}

// *******************************************************************************************
//
//      Shapes
//
// *******************************************************************************************

void DRWClear(int colour) {
    memset(_Screen(),(colour & 15) * 0x11,0x2000);
    p8RAM[A_CLIP] = p8RAM[A_CLIP + 1] = 0;p8RAM[A_CLIP + 2] = p8RAM[A_CLIP + 3] = 128;
    p8RAM[A_CURSOR_X] = p8RAM[A_CURSOR_Y] = p8RAM[A_MARGIN] = 0;
    p8Cost += 2048;
}

static int _Between(int v,int low,int high) { return (v < low) ? low : (v > high) ? high : v; }

void DRWClip(int x,int y,int w,int h,bool inOld) {
    int x1 = x + w,y1 = y + h;
    x = _Between(x,0,128);y = _Between(y,0,128);x1 = _Between(x1,0,128);y1 = _Between(y1,0,128);
    if (inOld) {
        const uint8_t *c = p8RAM + A_CLIP;
        x = _Between(x,c[0],c[2]);y = _Between(y,c[1],c[3]);x1 = _Between(x1,c[0],c[2]);y1 = _Between(y1,c[1],c[3]);
    }
    p8RAM[A_CLIP] = x;p8RAM[A_CLIP + 1] = y;p8RAM[A_CLIP + 2] = x1;p8RAM[A_CLIP + 3] = y1;
}

void DRWPixel(int x,int y,FIX colour) {
    PEN p;_Pen(&p,colour);
    _Dot(&p,x - p.x,y - p.y);
}

int DRWGetPixel(int x,int y) {
    x -= _Short(A_CAMERA_X);y -= _Short(A_CAMERA_Y);
    if ((unsigned)x > 127 || (unsigned)y > 127) return (p8RAM[A_MISC] & 0x10) ? p8RAM[0x5F5B] : 0;
    return (_Screen()[y * 64 + (x >> 1)] >> ((x & 1) * 4)) & 15;
}

int DRWGetSprite(int x,int y) {
    if ((unsigned)x > 127 || (unsigned)y > 127) return (p8RAM[A_MISC] & 0x10) ? p8RAM[0x5F59] : 0;
    return (_Sprites()[y * 64 + (x >> 1)] >> ((x & 1) * 4)) & 15;
}

void DRWSetSprite(int x,int y,FIX colour) {
    DRWColour(colour);
    if ((unsigned)x > 127 || (unsigned)y > 127) return;
    const int c = p8RAM[A_PALETTE + (p8RAM[A_COLOUR] & 15)] & 15;
    uint8_t *at = (uint8_t *)_Sprites() + y * 64 + (x >> 1);
    *at = (x & 1) ? (*at & 15) | c << 4 : (*at & 0xF0) | c;
}

void DRWLine(int x0,int y0,int x1,int y1,FIX colour) {
    PEN p;_Pen(&p,colour);
    p8RAM[A_LINE_X] = x1;p8RAM[A_LINE_X + 1] = x1 >> 8;p8RAM[A_LINE_Y] = y1;p8RAM[A_LINE_Y + 1] = y1 >> 8;
    p8RAM[A_LINE_FLAGS] = 0;
    x0 -= p.x;x1 -= p.x;y0 -= p.y;y1 -= p.y;
    if (y0 == y1) { _Row(&p,(x0 < x1) ? x0 : x1,(x0 < x1) ? x1 : x0,y0);return; }
    const bool isWide = abs(x1 - x0) >= abs(y1 - y0);                               // A step along the longer way, and as much as it needs of the other
    int a0 = isWide ? x0 : y0,a1 = isWide ? x1 : y1,b0 = isWide ? y0 : x0,b1 = isWide ? y1 : x1;
    if (a0 > a1) { int t = a0;a0 = a1;a1 = t;t = b0;b0 = b1;b1 = t; }
    const int64_t step = (a1 > a0) ? ((int64_t)(b1 - b0) * 65536) / (a1 - a0) : 0;
    const int low = isWide ? p.left : p.top,high = isWide ? p.right : p.bottom;
    for (int a = (a0 < low) ? low : a0;a <= a1 && a < high;a++) {
        const int b = (int)(((int64_t)b0 * 65536 + step * (a - a0) + 0x8000) >> 16);
        if (isWide) _Dot(&p,a,b); else _Dot(&p,b,a);
        p8Cost++;
    }
}

void DRWRectangle(int x0,int y0,int x1,int y1,FIX colour,bool fills) {
    PEN p;_Pen(&p,colour);
    if (x0 > x1) { const int t = x0;x0 = x1;x1 = t; }
    if (y0 > y1) { const int t = y0;y0 = y1;y1 = t; }
    x0 -= p.x;x1 -= p.x;y0 -= p.y;y1 -= p.y;
    if (fills) {
        _Above(&p,y0,y1);
        for (int y = _Between(y0,0,128);y <= y1 && y < 128;y++) _Span(&p,x0,x1,y);
        return;
    }
    p.inverts = false;
    _Row(&p,x0,x1,y0);
    if (y1 != y0) _Row(&p,x0,x1,y1);
    for (int y = _Between(y0 + 1,0,128);y < y1 && y < 128;y++) { _Dot(&p,x0,y);if (x1 != x0) _Dot(&p,x1,y); }
}

//
//      An eighth of a circle, as PICO-8 draws it (these steps are from zepto8). x is the longer way.
//
typedef struct { int x,y,error; } EIGHTH;

static inline void _NextOf(EIGHTH *e,int r) {
    e->y++;
    if (e->error < r - 1) { e->error += 1 + 2 * e->y;return; }
    e->x--;
    e->error += 1 + 2 * (e->y - e->x);
}

static int _CornerWidth(int r,int row) {                                            // How far in the edge is, so many rows from the top
    int in = r;
    for (EIGHTH e = { r,0,0 };e.x >= e.y;_NextOf(&e,r)) {
        if (r - e.y == row && r - e.x < in) in = r - e.x;
        if (r - e.x == row && r - e.y < in) in = r - e.y;
    }
    return in;
}

void DRWRounded(int x,int y,int w,int h,int r,FIX colour,bool fills) {
    PEN p;_Pen(&p,colour);
    if (w <= 0 || h <= 0) return;
    r = _Between(r,0,((w < h) ? w : h) / 2);
    x -= p.x;y -= p.y;
    const int x1 = x + w - 1,y1 = y + h - 1;
    if (fills) _Above(&p,y,y1); else p.inverts = false;
    int before = -1;
    for (int row = 0;row < (h + 1) / 2;row++) {
        const int in = (row < r) ? _CornerWidth(r,row) : 0;
        for (int side = 0;side < ((row == h - 1 - row) ? 1 : 2);side++) {
            const int at = side ? y1 - row : y + row;
            if (fills) { _Span(&p,x + in,x1 - in,at);continue; }
            if (row == 0) { _Row(&p,x + in,x1 - in,at);continue; }
            const int to = (before > in + 1) ? before - 1 : in;                     // To where the row before began
            _Row(&p,x + in,x + to,at);_Row(&p,x1 - to,x1 - in,at);
        }
        before = in;
    }
}

void DRWCircle(int cx,int cy,int r,FIX colour,bool fills) {
    PEN p;_Pen(&p,colour);
    if (r < 0) return;
    cx -= p.x;cy -= p.y;
    if (!p.inverts && (cx + r < p.left || cx - r >= p.right || cy + r < p.top || cy - r >= p.bottom)) return;
    if (fills) _Above(&p,cy - r,cy + r); else p.inverts = false;
    for (EIGHTH e = { r,0,0 };e.x >= e.y;) {                                        // The rest are the same
        const int x = e.y,y = e.x;
        _NextOf(&e,r);
        if (!fills) {
            _Dot(&p,cx + x,cy + y);_Dot(&p,cx - x,cy + y);_Dot(&p,cx + x,cy - y);_Dot(&p,cx - x,cy - y);
            _Dot(&p,cx + y,cy + x);_Dot(&p,cx - y,cy + x);_Dot(&p,cx + y,cy - x);_Dot(&p,cx - y,cy - x);
            p8Cost += 4;
            continue;
        }
        _Span(&p,cx - y,cx + y,cy + x);
        if (x > 0) _Span(&p,cx - y,cx + y,cy - x);
        if (e.x != y && x != y) { _Span(&p,cx - x,cx + x,cy + y);_Span(&p,cx - x,cx + x,cy - y); }     // Only the widest on that row
    }
}

void DRWOval(int x0,int y0,int x1,int y1,FIX colour,bool fills) {
    PEN p;_Pen(&p,colour);
    if (x0 > x1) { const int t = x0;x0 = x1;x1 = t; }
    if (y0 > y1) { const int t = y0;y0 = y1;y1 = t; }
    x0 -= p.x;x1 -= p.x;y0 -= p.y;y1 -= p.y;
    if (!p.inverts && (x1 < p.left || x0 >= p.right || y1 < p.top || y0 >= p.bottom)) return;
    if (fills) _Above(&p,y0,y1); else p.inverts = false;
    const int64_t w = x1 - x0 + 1,h = y1 - y0 + 1;
    int before = -1;
    for (int row = 0;row < (h + 1) / 2;row++) {                                     // The first pixel whose middle is inside : in halves of one
        const int64_t dy = h - 1 - 2 * row;
        int in = (before < 0) ? (int)((w - 1) / 2) : before;
        while (in > 0) {
            const int64_t dx = w - 1 - 2 * (in - 1);
            if (dx * dx * h * h + dy * dy * w * w > w * w * h * h) break;
            in--;
        }
        for (int side = 0;side < ((row == h - 1 - row) ? 1 : 2);side++) {
            const int at = side ? y1 - row : y0 + row;
            if (fills) { _Span(&p,x0 + in,x1 - in,at);continue; }
            if (row == 0) { _Row(&p,x0 + in,x1 - in,at);continue; }
            const int to = (before > in + 1) ? before - 1 : in;
            _Row(&p,x0 + in,x0 + to,at);_Row(&p,x1 - to,x1 - in,at);
        }
        before = in;
    }
}

// *******************************************************************************************
//
//      Sprites, and the map
//
// *******************************************************************************************

static void _SpritePen(PEN *p) {
    _Start(p);
    if (!(p8RAM[A_PATTERN_FLAGS] & 2)) p->pattern = 0;
}

static inline void _SpriteDot(const PEN *p,int x,int y,int c) {                     // On the screen, and inside the rectangle
    const uint8_t mapped = p8RAM[A_PALETTE + c];
    if (mapped & 0x10) return;
    uint8_t colour = mapped & 15;
    if (p8RAM[A_PATTERN_FLAGS] & 2) {
        const uint8_t both = p8RAM[A_SECOND + colour];
        const bool isOff = (p->pattern >> (15 - ((y & 3) * 4 + (x & 3)))) & 1;
        if (isOff && p->hidesOff) return;
        colour = isOff ? both >> 4 : both & 15;
    }
    _Put(p,p->screen + y * 64 + (x >> 1),x & 1,colour);
}

static void _Blit(const PEN *p,int sx,int sy,int w,int h,int x,int y,bool flipX,bool flipY) {   // One for one
    const uint8_t *sprites = _Sprites();
    const int left = (x < p->left) ? p->left - x : 0,top = (y < p->top) ? p->top - y : 0;
    const int right = (x + w > p->right) ? p->right - x : w,bottom = (y + h > p->bottom) ? p->bottom - y : h;
    if (left >= right || top >= bottom) return;
    p8Cost += (right - left) * (bottom - top) / 2;
    for (int row = top;row < bottom;row++) {
        const int from = sy + (flipY ? h - 1 - row : row);
        if ((unsigned)from > 127) continue;
        const uint8_t *line = sprites + from * 64;
        for (int i = left;i < right;i++) {
            const int at = sx + (flipX ? w - 1 - i : i);
            if ((unsigned)at > 127) continue;
            _SpriteDot(p,x + i,y + row,(line[at >> 1] >> ((at & 1) * 4)) & 15);
        }
    }
}

void DRWSprites(int n,int x,int y,FIX w,FIX h,bool flipX,bool flipY) {
    PEN p;_SpritePen(&p);
    if (n < 0 || n > 255) return;
    const int pixels = TO_INT(w * 8),rows = TO_INT(h * 8);
    if (pixels > 0 && rows > 0) _Blit(&p,(n & 15) * 8,(n >> 4) * 8,pixels,rows,x - p.x,y - p.y,flipX,flipY);
}

void DRWStretch(int sx,int sy,int sw,int sh,int dx,int dy,int dw,int dh,bool flipX,bool flipY) {
    PEN p;_SpritePen(&p);
    if (dw < 0) { dw = -dw;dx -= dw;flipX = !flipX; }
    if (dh < 0) { dh = -dh;dy -= dh;flipY = !flipY; }
    if (dw == 0 || dh == 0) return;
    dx -= p.x;dy -= p.y;
    if (sw == dw && sh == dh) { _Blit(&p,sx,sy,sw,sh,dx,dy,flipX,flipY);return; }
    const uint8_t *sprites = _Sprites();
    const int32_t stepX = (int32_t)(((int64_t)sw << 16) / dw),stepY = (int32_t)(((int64_t)sh << 16) / dh);
    const int left = (dx < p.left) ? p.left - dx : 0,top = (dy < p.top) ? p.top - dy : 0;
    const int right = (dx + dw > p.right) ? p.right - dx : dw,bottom = (dy + dh > p.bottom) ? p.bottom - dy : dh;
    if (left < right && top < bottom) p8Cost += (right - left) * (bottom - top) / 2;
    for (int row = top;row < bottom;row++) {
        const int from = sy + (int)(((int64_t)(flipY ? dh - 1 - row : row) * stepY) >> 16);
        if ((unsigned)from > 127) continue;
        const uint8_t *line = sprites + from * 64;
        for (int i = left;i < right;i++) {
            const int at = sx + (int)(((int64_t)(flipX ? dw - 1 - i : i) * stepX) >> 16);
            if ((unsigned)at > 127) continue;
            _SpriteDot(&p,dx + i,dy + row,(line[at >> 1] >> ((at & 1) * 4)) & 15);
        }
    }
}

static uint8_t *_Tile(int x,int y) {                                                // Or NULL, if there is none
    const int width = p8RAM[A_MAP_WIDTH] ? p8RAM[A_MAP_WIDTH] : 256;
    int at = p8RAM[A_MAP_AT] << 8;
    if (x < 0 || y < 0 || x >= width) return NULL;
    if (at >= 0x8000) { at += y * width + x;return (at < 0x10000) ? p8RAM + at : NULL; }
    if (at >= 0x3000 && at < 0x4000) at -= 0x2000;
    if (at < 0x1000 || at >= 0x3000) return NULL;
    at += y * width + x;                                                            // From 1000 to 2FFF, and then from 1000 to where it began
    if (at >= 0x3000) { at -= 0x2000;if (at >= p8RAM[A_MAP_AT] << 8 || at >= 0x2000) return NULL; }
    return p8RAM + (at < 0x2000 ? MEMMap(at) : (uint32_t)at);
}

int DRWGetMap(int x,int y) { const uint8_t *t = _Tile(x,y);return (t != NULL) ? *t : (p8RAM[A_MISC] & 0x10) ? p8RAM[0x5F5A] : 0; }
void DRWSetMap(int x,int y,int tile) { uint8_t *t = _Tile(x,y);if (t != NULL) *t = tile; }

void DRWMap(int tx,int ty,int x,int y,int w,int h,int layers) {
    PEN p;_SpritePen(&p);
    x -= p.x;y -= p.y;
    const bool drawsZero = p8RAM[A_MISC] & 8;
    int first = 0,firstRow = 0;
    if (x < p.left) first = (p.left - x) >> 3;
    if (y < p.top) firstRow = (p.top - y) >> 3;
    for (int row = firstRow;row < h && y + row * 8 < p.bottom;row++) for (int i = first;i < w && x + i * 8 < p.right;i++) {
        const uint8_t *t = _Tile(tx + i,ty + row);
        if (t == NULL || (*t == 0 && !drawsZero) || (layers != 0 && !(p8RAM[A_FLAGS + *t] & layers))) continue;
        _Blit(&p,(*t & 15) * 8,(*t >> 4) * 8,8,8,x + i * 8,y + row * 8,false,false);
    }
}

void DRWTextured(int x0,int y0,int x1,int y1,FIX mx,FIX my,FIX dx,FIX dy,int layers) {
    PEN p;_SpritePen(&p);
    x0 -= p.x;x1 -= p.x;y0 -= p.y;y1 -= p.y;
    const int shift = p8TexturedBits;                                               // To pixels
    const uint32_t maskX = ((uint32_t)p8RAM[A_TLINE_MASK] << (shift + 3)) - 1,maskY = ((uint32_t)p8RAM[A_TLINE_MASK + 1] << (shift + 3)) - 1;
    const uint8_t *sprites = _Sprites();
    const bool drawsZero = p8RAM[A_MISC] & 8,isWide = abs(x1 - x0) >= abs(y1 - y0);
    const int length = isWide ? abs(x1 - x0) : abs(y1 - y0),along = ((isWide ? x1 - x0 : y1 - y0) < 0) ? -1 : 1;
    const int64_t step = (length > 0) ? ((int64_t)(isWide ? y1 - y0 : x1 - x0) * 65536) / length : 0;
    uint32_t u = mx,v = my;
    for (int i = 0;i <= length;i++,u += dx,v += dy) {
        const int other = (int)(((int64_t)(isWide ? y0 : x0) * 65536 + step * i + 0x8000) >> 16);
        const int x = isWide ? x0 + i * along : other,y = isWide ? other : y0 + i * along;
        if (x < p.left || x >= p.right || y < p.top || y >= p.bottom) continue;
        p8Cost += 2;
        const uint32_t px = (u & maskX) >> shift,py = (v & maskY) >> shift;
        const uint8_t *t = _Tile(((px >> 3) + p8RAM[A_TLINE_FROM]) & 0xFF,((py >> 3) + p8RAM[A_TLINE_FROM + 1]) & 0xFF);
        if (t == NULL || (*t == 0 && !drawsZero) || (layers != 0 && !(p8RAM[A_FLAGS + *t] & layers))) continue;
        const int sx = (*t & 15) * 8 + (px & 7),sy = (*t >> 4) * 8 + (py & 7);
        _SpriteDot(&p,x,y,(sprites[sy * 64 + (sx >> 1)] >> ((sx & 1) * 4)) & 15);
    }
}
