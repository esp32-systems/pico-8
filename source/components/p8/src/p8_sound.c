// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_sound.c
//      Purpose :   Sounds, and music
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Four channels at 22050 a second. Each plays one of the 64 sounds, of 32 notes, and a note lasts for the sound's speed in ticks.
//      A tick is 183 samples. What a note is is looked at three times in each, and goes smoothly from one to the next.
//
//      The shapes of the waves, and how much each filter does, were measured by Sam Hocevar and others for zepto8 (WTFPL).
//

#include <string.h>
#include <math.h>
#include "p8_machine.h"

#define PIECE           (61)                                                        // A third of a tick
#define RATE            (22050)
enum { TRIANGLE,TILTED,SAW,SQUARE,PULSE,ORGAN,NOISE,PHASER,DRAWN };                 // The instruments. DRAWN is a waveform, in one of the first 8 sounds
enum { E_NONE,E_SLIDE,E_VIBRATO,E_DROP,E_IN,E_OUT,E_FAST,E_SLOW };

typedef struct {                                                                    // A sound, as it is played
    int sfx,note,tick;                                                              // -1 is nothing
    int left;                                                                       // Notes until it ends, or -1
    bool loops,isInstrument;
    uint8_t wasKey;float wasVolume;
} PLAYER;

typedef struct {                                                                    // A wave
    int kind,filters;
    uint32_t phase,second,slow;                                                     // 2^32 is once round
    float step;                                                                     // Of one sample
    float volume;
    float noise;
    const uint8_t *drawn;
} VOICE;

typedef struct {
    PLAYER main,instrument;                                                         // The second when the note's instrument is a sound
    VOICE now,before;                                                               // The one before fades out
    bool isMusic;
    int waits;                                                                      // A sound of the music's, that something else is over
    int lastNote,lastKey,lastKind;
    float echo[732],damp;
    int echoAt;
} CHANNEL;

static CHANNEL channels[4];
static struct { int pattern,tick,length,count,mask;float volume,step; } music;
static int piece = 0,tickCount = 0,inPiece = 0;
static float frequency[64];                                                         // As a part of a sample
static uint32_t noiseSeed = 0x12345;
static uint8_t samples[8192];                                                       // serial()'s
static uint32_t samplesIn = 0,samplesOut = 0;
static float mixed[PIECE];

static uint8_t *_Sound(int n) { return p8RAM + A_SFX + n * 68; }
static uint16_t _Note(const uint8_t *s,int n) { return s[n * 2] | s[n * 2 + 1] << 8; }
static int _Volume(uint16_t note) { return note >> 9 & 7; }
static int _Speed(const uint8_t *s) { return s[65] ? s[65] : 1; }

static void _Begin(PLAYER *p,int sfx,int note,int length,bool isInstrument,bool isMusic) {
    const uint8_t *s = _Sound(sfx);
    p->sfx = sfx;p->note = note;p->tick = 0;p->loops = true;p->isInstrument = isInstrument;
    p->wasKey = 24;p->wasVolume = 0;
    p->left = (length > 0) ? length : -1;
    const int from = s[66] & 0x7F,to = s[67];
    if (isMusic || isInstrument) { if (to <= from && p->left < 0) p->left = 32 - note; return; }
    if (to <= from) {                                                               // It ends after its last note that can be heard
        int last = 0;
        for (int i = 0;i < 32;i++) if (_Volume(_Note(s,i))) last = i + 1;
        if (to == 0 && from > 0 && from < last) last = from;
        last -= note;
        if (last < 1) last = 1;
        if (p->left < 0 || last < p->left) p->left = last;
    }
}

static void _Advance(PLAYER *p) {                                                   // A tick
    if (p->sfx < 0) return;
    const uint8_t *s = _Sound(p->sfx);
    if (++p->tick < _Speed(s)) return;
    const uint16_t was = _Note(s,p->note & 31);
    p->wasKey = was & 63;p->wasVolume = _Volume(was) / 7.0f;
    p->tick = 0;p->note++;
    const int from = s[66] & 0x7F,to = s[67];
    if (to > from && p->loops && p->note >= to) p->note = from;
    if (p->left > 0 && --p->left == 0) p->sfx = -1;
    if (p->note >= 32) p->sfx = -1;
}

static uint16_t _Look(const PLAYER *p,float *step,float *volume) {                  // The note that it is at. The step is 0 to 1 of a sample
    const uint8_t *s = _Sound(p->sfx);
    const int speed = _Speed(s);
    const uint16_t note = _Note(s,p->note & 31);
    const float t = (p->tick + piece / 3.0f) / speed;                               // How much of it is done
    const int ticks = p->note * speed + p->tick;
    float f = frequency[note & 63],v = _Volume(note) / 7.0f;
    switch(note >> 12 & 7) {
        case E_SLIDE:
            f = frequency[p->wasKey] + (f - frequency[p->wasKey]) * t;
            if (p->wasVolume > 0) v = p->wasVolume + (v - p->wasVolume) * t;
            break;
        case E_VIBRATO: { const float w = fmodf((ticks + piece / 3.0f) / 16.0f,1.0f);f *= 1 + 0.0595f * (fabsf(w - 0.5f) - 0.25f);break; }
        case E_DROP: f *= 1 - t;break;
        case E_IN: v *= t;break;
        case E_OUT: v *= 1 - t;break;
        case E_FAST: case E_SLOW: {
            const int each = (((note >> 12 & 7) == E_FAST) ? 4 : 8) / ((speed <= 8) ? 2 : 1);
            f = frequency[_Note(s,(p->note & 28) | (ticks / each & 3)) & 63];
            break;
        }
    }
    *step = f;*volume = v;
    return note;
}

// *******************************************************************************************
//
//      The waves
//
// *******************************************************************************************

static inline float _Wave(VOICE *v,int kind,uint32_t phase,bool buzz) {
    const float t = (phase >> 8) * (1.0f / 16777216.0f);
    float r;
    switch(kind) {
        case TRIANGLE:
            r = 1 - fabsf(4 * t - 2);
            if (buzz) r = r * 0.75f + 0.25f * ((t < 0.875f) ? 2 * t / 0.875f - 1 : 16 * (1 - t) - 1);
            return r * 0.5f;
        case TILTED: { const float a = buzz ? 0.975f : 0.875f;return ((t < a) ? 2 * t / a - 1 : 2 * (1 - t) / (1 - a) - 1) * 0.5f; }
        case SAW:
            r = (t < 0.5f) ? t : t - 1;
            if (buzz) r = r * 0.83f - ((v->slow + 0x40000000u < 0x80000000u) ? 0 : 0.085f);
            return r * 0.653f;
        case SQUARE: return (t < (buzz ? 0.4f : 0.5f)) ? 0.25f : -0.25f;
        case PULSE: return (t < (buzz ? 0.255f : 0.316f)) ? 0.25f : -0.25f;
        case ORGAN:
            r = (t < 0.5f) ? 3 - fabsf(24 * t - 6) : 1 - fabsf(16 * t - 12);
            if (buzz) { if (t < 0.5f) { r = r * 2 + 3;r = (r > -1.875f) ? r * 0.2f - 1 : r + 0.5f; } else r += 0.5f; }
            return r / 9;
        case PHASER: {
            const float u = (v->slow >> 8) * (1.0f / 16777216.0f);
            r = 2 - fabsf(8 * t - 4) + 1 - fabsf(4 * u - 2);
            if (buzz) {
                const float b = ((phase * 2 + 0x80000000u) >> 8) * (1.0f / 16777216.0f),c = ((phase * 4) >> 8) * (1.0f / 16777216.0f);
                r += 0.25f - fabsf(b - 0.5f) + 0.125f - fabsf(0.5f * c - 0.25f);
            }
            return r / 6;
        }
        case DRAWN: {                                                               // 64 samples, and in between
            const int at = phase >> 26;
            const float part = ((phase >> 2) & 0xFFFFFF) * (1.0f / 16777216.0f);
            const float a = (int8_t)v->drawn[at],b = (int8_t)v->drawn[(at + 1) & 63];
            return (a + (b - a) * part) * (0.5f / 128);
        }
    }
    return 0;
}

static void _Play(VOICE *v,float from,float to) {                                   // Add a piece, and the volume goes from one to the other
    if (from <= 0 && to <= 0) { v->phase += (uint32_t)(v->step * 4294967296.0f) * PIECE;return; }
    const uint32_t step = (uint32_t)(v->step * 4294967296.0f);
    const bool buzz = v->filters & 4;
    const int detune = v->filters / 8 % 3;
    const float change = (to - from) / PIECE;
    if (v->kind == NOISE) {
        const float scale = v->step * 8.858923f,over = 1 / (1 + scale);
        const float key = v->step / frequency[63],quiet = 1 + 0.2f * log2f((key > 0.001f) ? 1 / key : 1000);
        const float loud = 1.5f * ((quiet > 2) ? 2 : quiet);
        for (int i = 0;i < PIECE;i++,from += change) {
            noiseSeed = noiseSeed * 1664525 + 1013904223;
            v->noise = (v->noise + scale * ((int32_t)noiseSeed * (1.0f / 2147483648.0f))) * over;
            float r = v->noise * loud;
            if (v->filters & 2) { const float t = (v->phase >> 8) * (1.0f / 16777216.0f);r *= 2 * ((t < 0.5f) ? t : t - 1); }
            mixed[i] += r * from;v->phase += step;
        }
        return;
    }
    const uint32_t slow = (v->kind == SAW) ? step / 2 : step - step / 110;
    float other = 0;                                                                // The second voice's, for DETUNE
    int kind = v->kind;
    if (detune) switch(v->kind) {
        case TRIANGLE: other = (detune == 1) ? 0.75f : 1.5f;break;
        case ORGAN: other = (detune == 1) ? 200 / 199.0f : 800 / 199.0f;if (detune == 2) kind = TRIANGLE; break;
        case PHASER: other = (detune == 1) ? 0.98f : 400 / 199.0f;break;
        default: other = (detune == 1) ? 200 / 199.0f : 400 / 199.0f;break;
    }
    const uint32_t second = (uint32_t)(v->step * other * 4294967296.0f);
    for (int i = 0;i < PIECE;i++,from += change) {
        float r = _Wave(v,v->kind,v->phase,buzz);
        if (detune) { r += 0.5f * _Wave(v,kind,v->second,buzz);v->second += second; }
        mixed[i] += r * from;
        v->phase += step;v->slow += slow;
    }
}

// *******************************************************************************************
//
//      Channels
//
// *******************************************************************************************

static void _Launch(int c,int sfx,int note,int length,bool isMusic) {
    CHANNEL *h = &channels[c];
    _Begin(&h->main,sfx,note,length,false,isMusic);
    h->isMusic = isMusic;h->lastNote = h->lastKey = h->lastKind = -1;h->instrument.sfx = -1;
}

static void _StopMusic(void) {
    for (int c = 0;c < 4;c++) { if (channels[c].isMusic) channels[c].main.sfx = -1; channels[c].waits = -1; }
    music.pattern = -1;music.mask = 0;
}

static void _Pattern(int n) {
    const int mask = music.mask;
    _StopMusic();
    if (n < 0 || n > 63) return;
    const uint8_t *p = p8RAM + A_MUSIC + n * 4;
    int longest = 0,length = 0;
    for (int c = 0;c < 4 && length == 0;c++) if (!(p[c] & 0x40)) {                  // As long as the first that doesn't loop, or else the slowest
        const uint8_t *s = _Sound(p[c] & 63);
        const int from = s[66] & 0x7F,to = s[67];
        if (to > from) { if (32 * _Speed(s) > longest) longest = 32 * _Speed(s); }
        else length = ((to == 0 && from > 0 && from < 32) ? from : 32) * _Speed(s);
    }
    if (length == 0) length = longest;
    if (length == 0) return;
    music.pattern = n;music.tick = 0;music.length = length;music.mask = mask;
    for (int c = 0;c < 4;c++) if (!(p[c] & 0x40)) {
        if (channels[c].main.sfx < 0) _Launch(c,p[c] & 63,0,0,true); else channels[c].waits = p[c] & 63;
    }
}

void SNDMusic(int n,int fade,int mask) {
    if (n < -1 || n > 63) return;
    if (n < 0) { if (fade <= 0 || music.pattern < 0) _StopMusic(); else music.step = -music.volume * 183000.0f / RATE / fade; return; }
    music.mask = mask & 15;music.count = 0;
    music.volume = (fade > 0) ? 0 : 1;music.step = (fade > 0) ? 183000.0f / RATE / fade : 0;
    _Pattern(n);
}

void SNDPlay(int n,int channel,int offset,int length) {
    if (n < -2 || n > 63 || channel < -2 || channel > 3 || offset > 31) return;
    if (offset < 0) offset = 0;
    if (channel == -2) { for (int c = 0;c < 4;c++) if (channels[c].main.sfx == n && n >= 0) channels[c].main.sfx = -1; return; }
    if (n < 0) {
        for (int c = 0;c < 4;c++) if ((channel == -1 || c == channel) && !channels[c].isMusic) { if (n == -1) channels[c].main.sfx = -1; else channels[c].main.loops = false; }
        return;
    }
    #define FREE(c) (!(music.pattern >= 0 && (music.mask >> (c) & 1)))
    for (int c = 0;c < 4 && channel < 0;c++) if (FREE(c) && (channels[c].main.sfx < 0 || (channels[c].main.sfx == n && !channels[c].isMusic))) channel = c;
    for (int c = 0;c < 4 && channel < 0;c++) if (FREE(c) && channels[c].isMusic) channel = c;
    if (channel < 0) {                                                              // Or the one that is quickest
        int least = 256;
        for (int c = 0;c < 4;c++) if (FREE(c) && _Speed(_Sound(channels[c].main.sfx)) <= least) { channel = c;least = _Speed(_Sound(channels[c].main.sfx)); }
    }
    if (channel < 0) return;
    for (int c = 0;c < 4;c++) if (channels[c].main.sfx == n && !channels[c].isMusic) channels[c].main.sfx = -1;
    CHANNEL *h = &channels[channel];
    if (h->main.sfx >= 0 && h->isMusic) h->waits = h->main.sfx;
    _Launch(channel,n,offset,length,false);
}

void SNDReset(void) {
    for (int i = 0;i < 64;i++) frequency[i] = 440.0f * powf(2,(i - 33) / 12.0f) / RATE;
    memset(channels,0,sizeof(channels));memset(&music,0,sizeof(music));
    for (int c = 0;c < 4;c++) { channels[c].main.sfx = channels[c].instrument.sfx = channels[c].waits = -1; }
    music.pattern = -1;music.volume = 1;
    samplesIn = samplesOut = 0;piece = inPiece = tickCount = 0;
}

int SNDSerial(uint32_t from,int size) {                                             // 8 bits, 5512 a second. How many it took
    int n = 0;
    for (;n < size && samplesIn - samplesOut < sizeof(samples);n++) samples[samplesIn++ % sizeof(samples)] = MEMPeek(from + n,1);
    return n;
}

int SNDStatus(int n) {                                                              // stat(46) and on
    if (n >= 46 && n <= 49) return channels[n - 46].main.sfx;
    if (n >= 50 && n <= 53) return (channels[n - 50].main.sfx < 0) ? -1 : channels[n - 50].main.note;
    if (n == 54) return music.pattern;
    if (n == 55) return music.count;
    if (n == 56) return (music.pattern < 0) ? 0 : music.tick;
    if (n == 57) return music.pattern >= 0;
    if (n == 108) return samplesIn - samplesOut;
    if (n == 109) return sizeof(samples);
    return 0;
}

static void _Piece(CHANNEL *h,int c) {                                              // One channel's part of a piece : "mixed" has only that
    const float was = h->now.volume;
    float step = 0,volume = 0;
    int kind = h->now.kind,filters = 0,key = -1;
    const uint8_t *drawn = NULL;
    if (h->main.sfx >= 0) {
        const uint16_t note = _Look(&h->main,&step,&volume);
        kind = note >> 6 & 7;filters = _Sound(h->main.sfx)[64];key = note & 63;
        if (volume > 0 && (note & 0x8000)) {                                        // The instrument is another sound
            const uint8_t *s = _Sound(kind);
            if (s[66] & 0x80) { drawn = s;kind = DRAWN; }
            else {
                const bool isNew = h->lastNote != h->main.note;
                if (h->instrument.sfx != kind && (h->instrument.sfx >= 0 || isNew)) _Begin(&h->instrument,kind,0,0,true,false);
                else if (isNew && (h->lastKey != key || h->main.wasVolume == 0 || (note >> 12 & 7) == E_DROP)) _Begin(&h->instrument,kind,0,0,true,false);
                float itsStep = 0,itsVolume = 0;
                if (h->instrument.sfx >= 0) {
                    const uint16_t inner = _Look(&h->instrument,&itsStep,&itsVolume);
                    step *= itsStep / frequency[24];
                    kind = inner >> 6 & 7;filters |= s[64] & 6;
                    if (s[64] / 8 % 3) filters = filters % 8 + s[64] / 8 * 8;
                    if ((inner & 0x8000) && (_Sound(kind)[66] & 0x80)) { drawn = _Sound(kind);kind = DRAWN; }
                }
                volume *= itsVolume;
            }
        } else h->instrument.sfx = -1;
        h->lastNote = h->main.note;h->lastKey = key;
    }
    if (!(volume > 0)) { kind = h->now.kind;filters = h->now.filters;drawn = h->now.drawn;step = h->now.step;volume = 0; }
    if (h->isMusic) volume *= music.volume;
    if (p8RAM[0x5F40] >> (c + 4) & 1) step *= 0.5f;
    if (step > 0.5f) step = 0.5f;
    const float ratio = (h->now.step > 0) ? step / h->now.step : 1;
    if (was > 0 && volume > 0 && (kind != h->now.kind || ratio > 1.03f || ratio < 0.97f)) {     // Something else : one fades as the other comes
        h->before = h->now;
        _Play(&h->before,was,0);
        h->now.kind = kind;h->now.filters = filters;h->now.step = step;h->now.volume = volume;h->now.drawn = drawn;
        _Play(&h->now,0,volume);
    } else {
        if (was <= 0) h->now.phase = 0;
        h->now.kind = kind;h->now.filters = filters;h->now.step = step;h->now.volume = volume;h->now.drawn = drawn;
        _Play(&h->now,was,volume);
    }
}

static int32_t _Finish(CHANNEL *h,int c,float *total) {                             // The filters
    int echo = h->now.filters / 24 % 3,damp = h->now.filters / 72 % 3;
    if (p8RAM[0x5F41] >> (c + 4) & 1) echo = 1;
    if (p8RAM[0x5F41] >> c & 1) echo = 2;
    if (p8RAM[0x5F43] >> (c + 4) & 1) damp = 1;
    if (p8RAM[0x5F43] >> c & 1) damp = 2;
    const int back = (echo == 1) ? 366 : 732;
    const float keeps = (damp == 1) ? 0.5f : 0.25f;
    const uint8_t rough = p8RAM[0x5F42];
    for (int i = 0;i < PIECE;i++) {
        float v = mixed[i];
        if (echo) v += 0.5f * h->echo[(h->echoAt + 732 - back) % 732];
        h->echo[h->echoAt] = v;
        if (++h->echoAt == 732) h->echoAt = 0;
        h->damp += (v - h->damp) * keeps;
        if (damp) v = h->damp + (v - h->damp) * keeps;
        if (rough >> c & 0x11) v = floorf(v * 8 + ((rough >> c & 1) && v < 0 ? 1 : 0)) / 7;
        total[i] += v;
    }
    return 0;
}

static float total[PIECE];

static void _Next(void) {                                                           // Make the next piece
    const uint8_t pauses = p8RAM[A_PAUSE];
    memset(total,0,sizeof(total));
    (void)pauses;
    for (int c = 0;c < 4;c++) {
        CHANNEL *h = &channels[c];
        if (h->main.sfx < 0 && h->waits >= 0) {                                     // The music's sound comes back
            const uint8_t *s = _Sound(h->waits);
            const int speed = _Speed(s),from = s[66] & 0x7F,to = s[67];
            int note = music.tick / speed;
            if (to > from && note >= to) note = from + (note - from) % (to - from);
            if (note < 32) { _Launch(c,h->waits,note,0,true);h->main.tick = music.tick % speed; }
            h->waits = -1;
        }
        memset(mixed,0,sizeof(mixed));
        _Piece(h,c);
        _Finish(h,c,total);
    }
    for (int i = 0;i < PIECE && samplesOut != samplesIn;i++) {
        total[i] += (samples[samplesOut % sizeof(samples)] - 128) * (0.5f / 128);
        if ((i & 3) == 3) samplesOut++;
    }
    if (++piece < 3) return;
    piece = 0;tickCount++;
    for (int c = 0;c < 4;c++) {
        if ((p8RAM[0x5F40] >> c & 1) && (tickCount & 1)) continue;
        _Advance(&channels[c].main);_Advance(&channels[c].instrument);
    }
    if (music.pattern < 0) return;
    music.volume += music.step;
    if (music.volume >= 1) { music.volume = 1;if (music.step > 0) music.step = 0; }
    if (music.volume <= 0 && music.step < 0) { music.volume = 0;_StopMusic();return; }
    if (++music.tick < music.length) return;
    const uint8_t *p = p8RAM + A_MUSIC + music.pattern * 4;
    int next = music.pattern + 1;
    music.count++;
    if (p[2] & 0x80) next = -1;
    else if (p[1] & 0x80) for (next = music.pattern;next > 0 && !(p8RAM[A_MUSIC + next * 4] & 0x80);next--) {}
    _Pattern(next);
}

void P8GetSound(int16_t *to,int count) {
    while (count-- > 0) {
        if (inPiece == 0) _Next();
        float v = total[inPiece] * 24000;
        *to++ = (v > 32767) ? 32767 : (v < -32768) ? -32768 : (int16_t)v;
        if (++inPiece == PIECE) inPiece = 0;
    }
}

// *******************************************************************************************
//
//      Sounds in what is printed : "\a", perhaps a number, and perhaps notes
//
// *******************************************************************************************

static int _Letter(uint8_t c) { return (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'z') ? c - 'a' + 10 : 0; }

const uint8_t *SNDPrinted(const uint8_t *t,const uint8_t *end) {                    // Where it ends
    int sfx = -1;
    while (t < end && *t >= '0' && *t <= '9') sfx = ((sfx < 0) ? 0 : sfx) * 10 + *t++ - '0';
    if (sfx > 63) return t;
    const bool isGiven = sfx >= 0;
    if (!isGiven) {
        for (int n = 60;n < 64 && sfx < 0;n++) { bool isUsed = false;for (int c = 0;c < 4;c++) if (channels[c].main.sfx == n) isUsed = true; if (!isUsed) sfx = n; }
        if (sfx < 0) sfx = 63;
    }
    uint8_t made[68];
    int count = 0,instrument = 5,volume = 5,effect = 0,octave = 2;
    memset(made,0,sizeof(made));made[65] = 8;
    bool goesOn = true;
    while (goesOn && t < end) {
        const uint8_t c = *t,next = (t + 1 < end) ? t[1] : '0';
        static const uint8_t keys[7] = { 9,11,0,2,4,5,7 };
        switch(c) {
            case 's': made[65] = _Letter(next);t += 2;break;
            case 'l': made[66] = _Letter(next);made[67] = (t + 2 < end) ? _Letter(t[2]) : 0;t += 3;break;
            case 'i': instrument = _Letter(next) & 7;t += 2;break;
            case 'v': volume = _Letter(next) & 7;t += 2;break;
            case 'x': effect = _Letter(next) & 7;t += 2;break;
            case '<': if (volume > 0) volume--; t++;break;
            case '>': if (volume < 7) volume++; t++;break;
            case '.': if (count < 32) count++; t++;break;
            case 'a': case 'b': case 'c': case 'd': case 'e': case 'f': case 'g': {
                int key = keys[c - 'a'];
                t++;
                if (t < end && (*t == '#' || *t == '-')) key += (*t++ == '#') ? 1 : -1;
                if (t < end && *t >= '0' && *t <= '5') octave = *t++ - '0';
                key += octave * 12;
                if (key < 0) key = 0;
                if (key > 63) key = 63;
                if (count < 32) { const int note = key | instrument << 6 | volume << 9 | effect << 12;made[count * 2] = note;made[count * 2 + 1] = note >> 8;count++; }
                break;
            }
            default: goesOn = false;
        }
    }
    if (t > end) t = end;
    if (count == 0 && !isGiven) { const int note = 36 | 5 << 9 | E_OUT << 12;made[0] = (uint8_t)note;made[1] = note >> 8;count = 1; }
    if (count > 0) memcpy(_Sound(sfx),made,sizeof(made));
    SNDPlay(sfx,-1,0,0);
    return t;
}
