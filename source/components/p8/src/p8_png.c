// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_png.c
//      Purpose :   Read a PNG file
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From the PNG specification, RFC 1950 and RFC 1951.
//

#include <stdlib.h>
#include <string.h>
#include "p8_module.h"

typedef struct {
    const uint8_t *data;
    size_t size,at;
    uint32_t bits;
    int count;
    bool isBad;
} BITS;

typedef struct { uint16_t counts[16],symbols[288]; } CODES;                         // How many there are of each length, and what they are, in order

static uint32_t _Bits(BITS *b,int n) {
    while (b->count < n) {
        if (b->at >= b->size) { b->isBad = true;return 0; }
        b->bits |= (uint32_t)b->data[b->at++] << b->count;b->count += 8;
    }
    const uint32_t v = b->bits & ((1u << n) - 1);
    b->bits >>= n;b->count -= n;
    return v;
}

static void _MakeCodes(CODES *c,const uint8_t *lengths,int n) {
    uint16_t at[16] = { 0 };
    memset(c->counts,0,sizeof(c->counts));
    for (int i = 0;i < n;i++) c->counts[lengths[i]]++;
    c->counts[0] = 0;
    for (int i = 1;i < 16;i++) at[i] = at[i - 1] + c->counts[i - 1];
    for (int i = 0;i < n;i++) if (lengths[i]) c->symbols[at[lengths[i]]++] = i;
}

static int _Symbol(BITS *b,const CODES *c) {
    int code = 0,first = 0,index = 0;
    for (int length = 1;length < 16;length++) {
        code |= _Bits(b,1);
        const int n = c->counts[length];
        if (code - first < n) return c->symbols[index + code - first];
        index += n;first = (first + n) << 1;code <<= 1;
        if (b->isBad) break;
    }
    b->isBad = true;
    return -1;
}

/**
 * @return     false if it is damaged, or isn't exactly "room" bytes
 */
static bool _Inflate(const uint8_t *data,size_t size,uint8_t *to,size_t room) {
    static const uint16_t lengthBase[] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const uint8_t lengthMore[] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const uint16_t distanceBase[] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const uint8_t order[] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    if (size < 6 || (data[0] & 15) != 8) return false;
    BITS b = { .data = data,.size = size,.at = 2 };
    CODES *codes = malloc(sizeof(CODES) * 2);
    if (codes == NULL) return false;
    CODES *literals = codes,*distances = codes + 1;
    size_t n = 0;
    for (bool isLast = false;!isLast && !b.isBad;) {
        isLast = _Bits(&b,1);
        const int type = _Bits(&b,2);
        uint8_t lengths[320] = { 0 };
        if (type == 0) {
            b.bits = 0;b.count = 0;                                                 // To the next byte
            const uint32_t length = _Bits(&b,16);_Bits(&b,16);
            if (b.isBad || length > b.size - b.at || length > room - n) { b.isBad = true;break; }
            memcpy(to + n,b.data + b.at,length);b.at += length;n += length;
            continue;
        }
        if (type == 1) {
            for (int i = 0;i < 288;i++) lengths[i] = (i < 144) ? 8 : (i < 256) ? 9 : (i < 280) ? 7 : 8;
            _MakeCodes(literals,lengths,288);
            memset(lengths,5,30);_MakeCodes(distances,lengths,30);
        } else if (type == 2) {
            const int most = _Bits(&b,5) + 257,mostDistances = _Bits(&b,5) + 1,given = _Bits(&b,4) + 4;
            for (int i = 0;i < given;i++) lengths[order[i]] = _Bits(&b,3);
            _MakeCodes(literals,lengths,19);
            memset(lengths,0,sizeof(lengths));
            for (int i = 0;i < most + mostDistances && !b.isBad;) {
                const int s = _Symbol(&b,literals);
                if (s < 16) { lengths[i++] = (s < 0) ? 0 : s;continue; }
                if (s == 16 && i == 0) { b.isBad = true;break; }
                const int value = (s == 16) ? lengths[i - 1] : 0;
                int times = (s == 16) ? 3 + _Bits(&b,2) : (s == 17) ? 3 + _Bits(&b,3) : 11 + _Bits(&b,7);
                while (times-- > 0 && i < most + mostDistances) lengths[i++] = value;
            }
            if (most > 286) b.isBad = true;
            if (b.isBad) break;
            _MakeCodes(distances,lengths + most,mostDistances);_MakeCodes(literals,lengths,most);
        } else { b.isBad = true;break; }
        while (!b.isBad) {
            const int s = _Symbol(&b,literals);
            if (s == 256 || s < 0) break;
            if (s < 256) { if (n >= room) b.isBad = true; else to[n++] = s; continue; }
            if (s > 285) { b.isBad = true;break; }
            size_t length = lengthBase[s - 257] + _Bits(&b,lengthMore[s - 257]);
            const int d = _Symbol(&b,distances);
            if (d < 0 || d > 29) { b.isBad = true;break; }
            const size_t distance = distanceBase[d] + _Bits(&b,(d < 2) ? 0 : (d >> 1) - 1);
            if (distance > n || length > room - n) { b.isBad = true;break; }
            for (;length > 0;length--,n++) to[n] = to[n - distance];
        }
    }
    free(codes);
    return !b.isBad && n == room;
}

static uint32_t _Long(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }

static int _Paeth(int a,int b,int c) {
    const int pa = abs(b - c),pb = abs(a - c),pc = abs(a + b - 2 * c);
    return (pa <= pb && pa <= pc) ? a : (pb <= pc) ? b : c;
}

uint8_t *P8ReadPNG(const uint8_t *file,size_t size,int *width,int *height) {
    if (size < 33 || memcmp(file,"\x89PNG\r\n\x1a\n",8) != 0 || memcmp(file + 12,"IHDR",4) != 0) return NULL;
    const uint32_t w = _Long(file + 16),h = _Long(file + 20);
    const int type = file[25],channels = (type == 6) ? 4 : 3;
    if (w == 0 || h == 0 || w > 1024 || h > 1024 || file[24] != 8 || (type != 6 && type != 2) || file[28] != 0) return NULL;
    uint8_t *packed = malloc(size);
    if (packed == NULL) return NULL;
    size_t n = 0;
    for (size_t at = 8;at + 12 <= size;) {                                          // Its data may be in several pieces
        const uint32_t length = _Long(file + at);
        if (length > size - at - 12) break;
        if (memcmp(file + at + 4,"IDAT",4) == 0) { memcpy(packed + n,file + at + 8,length);n += length; }
        at += length + 12;
    }
    const size_t line = w * channels;
    uint8_t *raw = malloc((line + 1) * h),*out = malloc(w * h * 4);
    bool ok = raw != NULL && out != NULL && _Inflate(packed,n,raw,(line + 1) * h);
    for (uint32_t y = 0;ok && y < h;y++) {                                          // Each line may be how it differs from what is about it
        uint8_t *p = raw + y * (line + 1) + 1;
        const uint8_t *above = p - line - 1;
        for (size_t x = 0;x < line;x++) {
            const int a = (x >= (size_t)channels) ? p[x - channels] : 0,b = (y > 0) ? above[x] : 0,c = (y > 0 && x >= (size_t)channels) ? above[x - channels] : 0;
            switch(p[-1]) {
                case 0: break;
                case 1: p[x] += a;break;
                case 2: p[x] += b;break;
                case 3: p[x] += (a + b) >> 1;break;
                case 4: p[x] += _Paeth(a,b,c);break;
                default: ok = false;
            }
        }
        for (uint32_t x = 0;x < w;x++) {
            memcpy(out + (y * w + x) * 4,p + x * channels,3);
            out[(y * w + x) * 4 + 3] = (channels == 4) ? p[x * 4 + 3] : 255;
        }
    }
    free(packed);free(raw);
    if (!ok) { free(out);return NULL; }
    *width = w;*height = h;
    return out;
}
