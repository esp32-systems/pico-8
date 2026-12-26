// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_print.c
//      Purpose :   Printing, and the control codes that can be in it
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From the manual's "P8SCII Control Codes".
//

#include <string.h>
#include "p8_machine.h"

typedef struct {
    int x,y,homeX,homeY,startX,wrap,width,wide,height,tab,offX,offY;
    int colour,behind,outline,outlineColour,most,rowHeight;
    bool pads,isWide,isTall,stripes,inverts,isSolid,underlines,isCustom,noInside;
} STATE;

static int _Value(uint8_t c) { return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a') ? c - 'a' + 10 : 0; }
static int _Hex(uint8_t c) { return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : 0; }
static FIX _Colour(int c) { return TO_FIX(c & 15); }

static void _Shape(STATE *s,const uint8_t *rows,int count,int wide,int x,int y,int colour) {
    const int sx = s->isWide ? 2 : 1,sy = s->isTall ? 2 : 1;
    for (int r = 0;r < count;r++) for (int i = 0;i < wide;i++) {
        if ((((rows[r] >> i) & 1) != 0) == s->inverts) continue;
        for (int b = 0;b < sy;b++) for (int a = 0;a < sx;a++) if (!s->stripes || (a == 0 && b == 0)) DRWPixel(x + i * sx + a,y + r * sy + b,_Colour(colour));
    }
}

static void _Draw(STATE *s,const uint8_t *rows,int count,int wide,int cellW,int cellH,bool pads) {
    const int sx = s->isWide ? 2 : 1,sy = s->isTall ? 2 : 1,x = s->x + s->offX,y = s->y + s->offY;
    if (s->isSolid) {
        const int edge = pads ? 1 : 0;
        DRWRectangle(x - edge,y - edge,x + cellW * sx - 1 - edge + (edge ? 0 : 0),y + cellH * sy - 1 - edge,_Colour(s->behind),true);
    }
    if (s->outline) for (int n = 0;n < 8;n++) if (s->outline >> n & 1) {
        const int at = (n < 4) ? n : n + 1;
        _Shape(s,rows,count,wide,x + at % 3 - 1,y + at / 3 - 1,s->outlineColour);
    }
    if (!s->noInside) _Shape(s,rows,count,wide,x,y,s->colour);
    if (s->underlines) DRWRectangle(x,y + cellH * sy - 1,x + cellW * sx - 1,y + cellH * sy - 1,_Colour(s->colour),true);
    p8Cost += 24;
}

static void _Character(STATE *s,uint8_t c) {
    int width = (c < 0x80) ? s->width : s->wide,lift = 0;
    const uint8_t *rows = p8Font[c];
    int count = 5;
    if (s->isCustom) {
        const uint8_t *font = p8RAM + A_FONT;
        rows = font + c * 8;count = 8;
        if ((font[5] & 1) && c >= 16) {                                             // Each has a nibble, for how wide it is
            const int n = (font[c >> 1] >> ((c & 1) * 4)) & 15;
            width += (n & 4) ? (n & 3) - 4 : n & 3;lift = n >> 3;
        }
    }
    const int sx = s->isWide ? 2 : 1;
    if (s->x + width * sx > s->wrap && s->wrap > 0 && s->x > s->startX) { s->x = s->startX;s->y += s->rowHeight; }
    s->y -= lift;
    _Draw(s,rows,count,8,width,s->height,s->pads);
    s->y += lift;
    s->x += width * sx;
    const int tall = s->height * (s->isTall ? 2 : 1);
    if (tall > s->rowHeight) s->rowHeight = tall;
    if (s->x > s->most) s->most = s->x;
}

static void _Font(STATE *s,bool isCustom) {
    s->isCustom = isCustom;
    const uint8_t *f = p8RAM + A_FONT;
    s->width = isCustom ? f[0] : 4;s->wide = isCustom ? f[1] : 8;s->height = isCustom ? f[2] : 6;
    s->offX = isCustom ? (int8_t)f[3] : 0;s->offY = isCustom ? (int8_t)f[4] : 0;
    if (isCustom && f[6]) s->tab = f[6];
}

static void _Scroll(int rows) {
    MEMCopy(0x6000,0x6000 + rows * 64,(128 - rows) * 64);
    MEMSet(0x6000 + (128 - rows) * 64,0,rows * 64);
}

int DRWPrint(const uint8_t *t,size_t size,bool hasPlace,int x,int y,FIX colour) {
    DRWColour(colour);
    const uint8_t patterned[3] = { p8RAM[A_PATTERN],p8RAM[A_PATTERN + 1],p8RAM[A_PATTERN_FLAGS] },pen = p8RAM[A_COLOUR];
    p8RAM[A_PATTERN] = p8RAM[A_PATTERN + 1] = p8RAM[A_PATTERN_FLAGS] = 0;           // It is never patterned
    STATE s;
    memset(&s,0,sizeof(s));
    if (!hasPlace) { x = p8RAM[A_CURSOR_X];y = p8RAM[A_CURSOR_Y]; }
    s.x = s.homeX = x;s.y = s.homeY = y;s.startX = hasPlace ? x : p8RAM[A_MARGIN];
    s.pads = true;s.tab = 16;s.colour = pen & 15;s.most = 0;
    _Font(&s,false);
    const uint8_t *d = p8RAM + A_PRINT;
    if (d[0] & 1) {
        s.pads = d[0] & 2;s.isWide = d[0] & 4;s.isTall = d[0] & 8;s.isSolid = d[0] & 16;s.inverts = d[0] & 32;s.stripes = d[0] & 64;
        if (d[0] & 128) _Font(&s,true);
        if (d[1] & 15) s.width = d[1] & 15;
        if (d[1] >> 4) s.height = d[1] >> 4;
        if (d[2] & 15) s.wide = d[2] & 15;
        if (d[2] >> 4) s.tab = ((d[2] >> 4) + 1) * 4;
        if (d[3] & 15) s.offX = d[3] & 15;
        if (d[3] >> 4) s.offY = d[3] >> 4;
    }
    s.rowHeight = s.height * (s.isTall ? 2 : 1);
    const uint8_t *end = t + size;
    bool newLine = !hasPlace;
    #define NEXT() ((t < end) ? *t++ : (uint8_t)'0')
    while (t < end) {
        uint8_t c = *t++;
        int times = 1;
        if (c == 1) { times = _Value(NEXT());c = NEXT(); }
        if (c >= 16) { while (times-- > 0) _Character(&s,c); continue; }
        switch(c) {
            case 0: t = end;newLine = false;break;
            case 2: s.behind = _Value(NEXT());s.isSolid = true;break;
            case 3: s.x += _Value(NEXT()) - 16;break;
            case 4: s.y += _Value(NEXT()) - 16;break;
            case 5: s.x += _Value(NEXT()) - 16;s.y += _Value(NEXT()) - 16;break;
            case 7: while (t < end && *t != ' ' && *t >= 16) t++; break;            // Sounds, below in p8_sound.c when it is written
            case 8: s.x -= s.width * (s.isWide ? 2 : 1);break;
            case 9: { const int from = (s.isCustom && (p8RAM[A_FONT + 5] & 2)) ? s.homeX : 0;if (s.tab > 0) s.x = from + ((s.x - from) / s.tab + 1) * s.tab;break; }
            case 10: s.x = s.startX;s.y += s.rowHeight;s.rowHeight = s.height * (s.isTall ? 2 : 1);break;
            case 11: {
                const int at = _Value(NEXT()),wasX = s.x,wasY = s.y,most = s.most;
                const uint8_t over = NEXT();
                s.x += at % 4 - 2 - s.width;s.y += at / 4 - 8;
                s.x += s.width - ((s.isWide ? 2 : 1) * s.width - s.width);
                s.x -= s.width;s.x += 0;
                if (over >= 16) _Character(&s,over);
                s.x = wasX;s.y = wasY;s.most = most;
                break;
            }
            case 12: s.colour = _Value(NEXT()) & 15;break;
            case 13: s.x = s.startX;break;
            case 14: _Font(&s,true);break;
            case 15: _Font(&s,false);break;
            case 6: {
                c = NEXT();
                bool on = true;
                if (c == '-') { on = false;c = NEXT(); }
                switch(c) {
                    case 'c': DRWClear(_Value(NEXT()));s.x = s.homeX = 0;s.y = s.homeY = 0;break;
                    case 'd': NEXT();break;                                         // (It is all printed at once.)
                    case 'g': s.x = s.homeX;s.y = s.homeY;break;
                    case 'h': s.homeX = s.x;s.homeY = s.y;break;
                    case 'j': s.x = _Value(NEXT()) * 4;s.y = _Value(NEXT()) * 4;break;
                    case 'r': s.wrap = _Value(NEXT()) * 4;break;
                    case 's': s.tab = _Value(NEXT());break;
                    case 'x': s.width = _Value(NEXT());break;
                    case 'y': s.height = _Value(NEXT());s.rowHeight = s.height * (s.isTall ? 2 : 1);break;
                    case 'u': s.underlines = on;break;
                    case 'w': s.isWide = on;break;
                    case 't': s.isTall = on;break;
                    case '=': s.stripes = on;break;
                    case 'p': s.isWide = s.isTall = s.stripes = on;break;
                    case 'i': s.inverts = on;break;
                    case 'b': s.pads = on;break;
                    case '#': s.isSolid = on;break;
                    case 'o': {
                        const uint8_t which = NEXT();
                        s.outlineColour = (which == '$' || which == '!') ? s.colour : _Value(which) & 15;s.noInside = which == '!';
                        const int high = _Hex(NEXT());s.outline = high << 4 | _Hex(NEXT());
                        break;
                    }
                    case '@': case '!': {
                        uint32_t at = 0;size_t n = 0;
                        for (int i = 0;i < 4;i++) at = at << 4 | _Hex(NEXT());
                        if (c == '@') for (int i = 0;i < 4;i++) n = n << 4 | _Hex(NEXT()); else n = end - t;
                        for (;n > 0 && t < end;n--) MEMPoke(at++,*t++,1);
                        break;
                    }
                    case '.': case ':': case ',': case ';': {
                        uint8_t rows[8];
                        for (int i = 0;i < 8;i++) {
                            if (c == '.' || c == ',') rows[i] = NEXT(); else { const int high = _Hex(NEXT());rows[i] = high << 4 | _Hex(NEXT()); }
                        }
                        _Draw(&s,rows,8,8,8,8,(c == ',' || c == ';') && s.pads);
                        s.x += 8 * (s.isWide ? 2 : 1);
                        if (s.x > s.most) s.most = s.x;
                        break;
                    }
                }
                break;
            }
        }
    }
    p8RAM[A_PATTERN] = patterned[0];p8RAM[A_PATTERN + 1] = patterned[1];p8RAM[A_PATTERN_FLAGS] = patterned[2];
    p8RAM[A_COLOUR] = (pen & 0xF0) | s.colour;
    if (hasPlace) { p8RAM[A_CURSOR_X] = s.startX;p8RAM[A_CURSOR_Y] = s.y + s.rowHeight;p8RAM[A_MARGIN] = s.startX; }
    else {
        if (newLine) { s.x = s.startX;s.y += s.rowHeight; }
        if (newLine && s.y > 122 && !(p8RAM[A_MISC] & 0x40)) { _Scroll(s.y - 122);s.y = 122; }
        p8RAM[A_CURSOR_X] = s.x;p8RAM[A_CURSOR_Y] = s.y;
    }
    return s.most;
}
