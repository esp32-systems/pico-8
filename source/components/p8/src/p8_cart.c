// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_cart.c
//      Purpose :   Read a cartridge
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A .p8 is text, with a part for each thing. A .p8.png is a picture of 160 x 205, and the lowest two bits of each colour are
//      a byte. A .p8.rom is the same bytes, by themselves : what goes in memory, and at 4300 the program, which may be packed.
//

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "p8_module.h"

#define MOST_CODE       (0x10000)                                                   // PICO-8's own limit is 65535 characters

static const char *problem = "";
const char *P8CartError(void) { return problem; }

static bool _Wrong(const char *why) { problem = why;return false; }

// *******************************************************************************************
//
//      Its characters
//
// *******************************************************************************************

static const char *const low[16] = { "▮","■","□","⁙","⁘","‖","◀","▶","「","」","¥","•","、","。","゛","゜" };   // From 10
static const char *const high[128] = {                                              // From 80
    "█","▒","🐱","⬇","░","✽","●","♥","☉","웃","⌂","⬅","😐","♪","🅾","◆","…","➡","★","⧗","⬆","ˇ","∧","❎","▤","▥",
    "あ","い","う","え","お","か","き","く","け","こ","さ","し","す","せ","そ","た","ち","つ","て","と","な","に","ぬ","ね","の",
    "は","ひ","ふ","へ","ほ","ま","み","む","め","も","や","ゆ","よ","ら","り","る","れ","ろ","わ","を","ん","っ","ゃ","ゅ","ょ",
    "ア","イ","ウ","エ","オ","カ","キ","ク","ケ","コ","サ","シ","ス","セ","ソ","タ","チ","ツ","テ","ト","ナ","ニ","ヌ","ネ","ノ",
    "ハ","ヒ","フ","ヘ","ホ","マ","ミ","ム","メ","モ","ヤ","ユ","ヨ","ラ","リ","ル","レ","ロ","ワ","ヲ","ン","ッ","ャ","ュ","ョ",
    "◜","◝"
};

static bool _Is(const char *p,const char *end,const char *what,size_t *size) {
    *size = strlen(what);
    return (size_t)(end - p) >= *size && memcmp(p,what,*size) == 0;
}

size_t P8FromUTF8(const char *text,size_t size,char *to) {
    const char *end = text + size;
    size_t n = 0,length;
    for (const char *p = text;p < end;) {
        if ((uint8_t)*p < 0x80) { if (*p != '\r') to[n++] = *p; p++;continue; }
        if (_Is(p,end,"\xEF\xB8\x8F",&length)) { p += length;continue; }            // Only says to use a coloured one
        int found = -1;
        for (int i = 0;i < 128 && found < 0;i++) if (_Is(p,end,high[i],&length)) found = 0x80 + i;
        for (int i = 0;i < 16 && found < 0;i++) if (_Is(p,end,low[i],&length)) found = 0x10 + i;
        if (found < 0 && _Is(p,end,"○",&length)) found = 0x7F;
        if (found < 0) { found = *p;length = 1; }                                   // As it is
        to[n++] = found;p += length;
    }
    return n;
}

// *******************************************************************************************
//
//      Packed programs. There are two ways : ":c:", the older, and "pxa".
//
// *******************************************************************************************

static size_t _UnpackOld(const uint8_t *data,size_t size,char *to,size_t wanted) {
    static const char common[] = "\n 0123456789abcdefghijklmnopqrstuvwxyz!#%(){}[]<>+=/*:;.,~_";
    size_t n = 0;
    for (size_t at = 8;at < size && n < wanted;) {
        const int b = data[at++];
        if (b == 0) { if (at < size) to[n++] = data[at++]; }
        else if (b < 0x3C) to[n++] = common[b - 1];
        else {
            if (at >= size) break;
            const int next = data[at++];
            const size_t back = (b - 0x3C) * 16 + (next & 15);
            if (back == 0 || back > n) return 0;
            for (int i = (next >> 4) + 2;i > 0 && n < wanted;i--,n++) to[n] = to[n - back];
        }
    }
    return n;
}

static uint32_t _Take(const uint8_t *data,size_t size,size_t *bit,int count) {      // Lowest bit first
    uint32_t v = 0;
    for (int i = 0;i < count;i++,(*bit)++) if ((*bit >> 3) < size) v |= (uint32_t)((data[*bit >> 3] >> (*bit & 7)) & 1) << i;
    return v;
}

static size_t _UnpackNew(const uint8_t *data,size_t size,char *to,size_t wanted) {
    uint8_t recent[256];                                                            // The last used are first
    size_t bit = 64,n = 0;
    for (int i = 0;i < 256;i++) recent[i] = i;
    while (n < wanted && (bit >> 3) < size) {
        if (_Take(data,size,&bit,1)) {                                              // A character
            int more = 0;
            while (more < 4 && _Take(data,size,&bit,1)) more++;
            const int index = _Take(data,size,&bit,4 + more) + (((1 << more) - 1) << 4);
            if (index > 255) return 0;
            const uint8_t c = recent[index];
            memmove(recent + 1,recent,index);recent[0] = c;
            to[n++] = c;
        } else {                                                                    // What came before, again
            const int bits = _Take(data,size,&bit,1) ? (_Take(data,size,&bit,1) ? 5 : 10) : 15;
            const size_t back = _Take(data,size,&bit,bits) + 1;
            if (bits == 10 && back == 1) {                                          // Characters as they are, to a 0
                for (int c;n < wanted && (bit >> 3) < size && (c = _Take(data,size,&bit,8)) != 0;) to[n++] = c;
                continue;
            }
            int length = 3,part;
            do { part = _Take(data,size,&bit,3);length += part; } while (part == 7 && (bit >> 3) < size);
            if (back > n) return 0;
            for (;length > 0 && n < wanted;length--,n++) to[n] = to[n - back];
        }
    }
    return n;
}

size_t P8Unpack(const uint8_t *data,size_t size,char *to,size_t room) {
    size_t n = 0;
    if (size > 8) {
        const size_t wanted = (data[4] << 8) | data[5];
        const bool isNew = memcmp(data,"\0pxa",4) == 0,isOld = memcmp(data,":c:\0",4) == 0;
        if (isNew || isOld) {
            if (wanted > room) return 0;
            return isNew ? _UnpackNew(data,size,to,wanted) : _UnpackOld(data,size,to,wanted);
        }
    }
    for (;n < size && n < room && data[n] != 0;n++) to[n] = data[n];                // It isn't packed
    return n;
}

// *******************************************************************************************
//
//      The three kinds
//
// *******************************************************************************************

static bool _FromBytes(P8CART *cart,const uint8_t *data,size_t size) {
    if (size < 0x8000) return _Wrong("It is too short");
    memcpy(cart->data,data,P8_CART_SIZE);
    cart->version = (size > 0x8000) ? data[0x8000] : 0;
    cart->codeSize = P8Unpack(data + P8_CART_SIZE,P8_CODE_SIZE,cart->code,MOST_CODE);
    return cart->codeSize > 0 || data[P8_CART_SIZE] == 0 || _Wrong("Its program is damaged");
}

static bool _FromPicture(P8CART *cart,const uint8_t *file,size_t size) {
    int width,height;
    uint8_t *rgba = P8ReadPNG(file,size,&width,&height);
    if (rgba == NULL) return _Wrong("The picture is damaged");
    bool ok = width * height >= 0x8001;
    if (!ok) _Wrong("It is a picture, and not a cartridge");
    for (int i = 0;ok && i < width * height;i++) {
        const uint8_t *p = rgba + i * 4;
        rgba[i] = ((p[3] & 3) << 6) | ((p[0] & 3) << 4) | ((p[1] & 3) << 2) | (p[2] & 3);
    }
    ok = ok && _FromBytes(cart,rgba,width * height);
    free(rgba);
    return ok;
}

static int _Digit(char c) { return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1; }

static int _Number(const char **p,const char *end,int digits) {                     // So many digits, or -1
    int v = 0;
    while (digits-- > 0) {
        if (*p >= end || _Digit(**p) < 0) return -1;
        v = v * 16 + _Digit(*(*p)++);
    }
    return v;
}

static void _Bytes(uint8_t *to,int room,int *at,const char *p,const char *end,bool isSwapped) {
    for (int v;*at < room && (v = _Number(&p,end,2)) >= 0;) to[(*at)++] = isSwapped ? (v << 4 | v >> 4) & 0xFF : v;
}

static void _Sound(uint8_t *sfx,const char *p,const char *end) {
    for (int i = 0;i < 4;i++) { const int v = _Number(&p,end,2);if (v < 0) return;sfx[64 + i] = v; }
    for (int i = 0;i < 32;i++) {
        const int pitch = _Number(&p,end,2),wave = _Number(&p,end,1),volume = _Number(&p,end,1),effect = _Number(&p,end,1);
        if (effect < 0) return;
        const int note = (pitch & 63) | (wave & 7) << 6 | (volume & 7) << 9 | (effect & 7) << 12 | (wave & 8) << 12;
        sfx[i * 2] = note;sfx[i * 2 + 1] = note >> 8;
    }
}

static void _Music(uint8_t *pattern,const char *p,const char *end) {                // Its flags are the top bits of the first bytes
    const int flags = _Number(&p,end,2);
    while (p < end && *p == ' ') p++;
    for (int i = 0;i < 4;i++) {
        const int v = _Number(&p,end,2);
        if (flags < 0 || v < 0) return;
        pattern[i] = (v & 0x7F) | ((flags >> i & 1) << 7);
    }
}

static bool _FromText(P8CART *cart,const char *text,size_t size) {
    enum { NONE,LUA,GFX,GFF,MAP,SFX,MUSIC } part = NONE;
    static const char *const names[] = { "","__lua__","__gfx__","__gff__","__map__","__sfx__","__music__" };
    const char *end = text + size,*code = NULL,*codeEnd = NULL;
    int at = 0;
    for (int i = 0;i < 64;i++) {                                                    // As they are if there are none
        cart->data[0x3200 + i * 68 + 65] = 16;
        for (int c = 0;c < 4;c++) cart->data[0x3100 + i * 4 + c] = 0x40 | (c + 1);
    }
    for (const char *p = text;p < end;) {
        const char *next = memchr(p,'\n',end - p),*stop = (next != NULL) ? next : end;
        next = (next != NULL) ? next + 1 : end;
        while (stop > p && stop[-1] == '\r') stop--;
        if (stop - p > 4 && p[0] == '_' && p[1] == '_' && stop[-1] == '_' && stop[-2] == '_') {
            int found = -1;
            for (int i = LUA;i <= MUSIC;i++) if ((size_t)(stop - p) == strlen(names[i]) && memcmp(p,names[i],stop - p) == 0) found = i;
            const bool isOther = (stop - p == 9 && memcmp(p,"__label__",9) == 0) || (stop - p >= 9 && memcmp(p,"__meta:",7) == 0);
            if (found > 0 || isOther) {
                if (part == LUA) codeEnd = p;
                part = (found > 0) ? found : NONE;at = 0;
                if (part == LUA) code = next;
                p = next;
                continue;
            }
        }
        if (part == NONE && strncmp(p,"version ",8) == 0) cart->version = atoi(p + 8);
        if (part == GFX) _Bytes(cart->data,0x2000,&at,p,stop,true);
        if (part == GFF) _Bytes(cart->data + 0x3000,0x100,&at,p,stop,false);
        if (part == MAP) _Bytes(cart->data + 0x2000,0x1000,&at,p,stop,false);
        if (part == SFX && at < 64 && stop > p) _Sound(cart->data + 0x3200 + at++ * 68,p,stop);
        if (part == MUSIC && at < 64 && stop > p) _Music(cart->data + 0x3100 + at++ * 4,p,stop);
        p = next;
    }
    if (part == LUA) codeEnd = end;
    if (code == NULL) return _Wrong("It has no program");
    if (codeEnd - code > MOST_CODE * 3) return _Wrong("Its program is too long");
    char *more = realloc(cart->code,codeEnd - code + 1);
    if (more == NULL) return _Wrong("There is no memory for it");
    cart->code = more;
    cart->codeSize = P8FromUTF8(code,codeEnd - code,cart->code);
    return true;
}

bool P8LoadCart(P8CART *cart,const uint8_t *file,size_t size) {
    memset(cart,0,sizeof(*cart));
    problem = "";
    cart->code = malloc(MOST_CODE + 1);
    if (cart->code == NULL) return _Wrong("There is no memory for it");
    if (size >= 3 && memcmp(file,"\xEF\xBB\xBF",3) == 0) { file += 3;size -= 3; }
    const bool ok = (size > 8 && memcmp(file,"\x89PNG",4) == 0) ? _FromPicture(cart,file,size) :
                    (size > 16 && memcmp(file,"pico-8 cartridge",16) == 0) ? _FromText(cart,(const char *)file,size) :
                    (size == 0x8000 || size == 0x8001 || size == 0x8020) ? _FromBytes(cart,file,size) : _Wrong("It isn't a cartridge");
    if (!ok) { P8FreeCart(cart);return false; }
    static const char compatible[] = "if(_update60)_update=function()_update60()";    // Its last line, which PICO-8 adds for its older versions
    cart->code[cart->codeSize] = '\0';
    char *last = strstr(cart->code,compatible);
    for (char *more = last;more != NULL;more = strstr(last + 1,compatible)) last = more;
    if (last != NULL && strchr(last,'\n') == NULL && strcmp(cart->code + cart->codeSize - 3,"end") == 0) cart->codeSize = last - cart->code;
    cart->code[cart->codeSize] = '\0';
    return true;
}

P8CART *P8NewCart(void) { return calloc(1,sizeof(P8CART)); }
void P8DeleteCart(P8CART *cart) { if (cart != NULL) P8FreeCart(cart); free(cart); }
void P8FreeCart(P8CART *cart) { free(cart->code);cart->code = NULL;cart->codeSize = 0; }
