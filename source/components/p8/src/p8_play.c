// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_play.c
//      Purpose :   Running it in real time, or faster
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A tick is a 60th of a second. Each makes its own sound, which waits in a ring for the sound's task. It is 22050 a second,
//      made into the display's or the PC's rate as it is taken, a little quicker or slower to keep the ring part full.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "sound_module.h"
#include "p8_module.h"
#ifdef CPU_DEBUGGER
#include "lua_debugger.h"
#endif

#define SEEN_US         (16000)                                                     // Faster than real : drawn this often
#define LATE_US         (40000)                                                     // and when late, this often
#define MOST_LATE       (10)                                                        // Frames, and then it starts again from now
#define RING            (8192)                                                      // Samples : a power of 2
#define USUAL           (1500)                                                      // How many wait, about

static int wanted = 1,rate = 48000;
static bool paused = false,redraw = true;
static uint32_t framesLeft = 0;
static uint64_t startTime = 0;
static uint32_t startTicks = 0,ticks = 0;
static MCHSTATISTICS statistics;
static FILE *samples = NULL;
static int16_t ring[RING];
static uint32_t added = 0,taken = 0;

#define GET(v)          __atomic_load_n(&(v),__ATOMIC_ACQUIRE)
#define SET(v,n)        __atomic_store_n(&(v),n,__ATOMIC_RELEASE)

static void _StartAgain(void) { startTime = COMClockMicroseconds();startTicks = ticks; }

bool MCHInitialise(int soundRate) { rate = soundRate;return VIDInitialise(); }
void MCHSetSpeed(int times) { wanted = (times < 0) ? 0 : (times > MCH_MAX_SPEED) ? MCH_MAX_SPEED : times;P8KeepTime(wanted == 1);_StartAgain(); }
int MCHGetSpeed(void) { return wanted; }
void MCHPause(bool on) { paused = on;framesLeft = 0;_StartAgain(); }
bool MCHIsPaused(void) { return paused; }
void MCHRunFrames(uint32_t frames) { MCHPause(true);framesLeft = frames; }
uint32_t MCHFramesLeft(void) { return framesLeft; }
void MCHRedraw(void) { redraw = true;VIDShow(true); }
MCHSTATISTICS *MCHGetStatistics(void) { return &statistics; }
void MCHSetSamples(FILE *file) { samples = file; }

/**
 * @brief      Keep in step with the display, if it is at 60 : each picture is shown just after the display has drawn the last.
 */
#define NEARLY_US       (100)
#define NUDGE_US        (100)

static void _KeepInStep(uint64_t due) {
    uint64_t sync;
    uint32_t period;
    statistics.outOfStep = -1;
    if (wanted != 1 || !DSPGetSync(&sync,&period) || abs((int)period - MCH_FRAME_US) > NEARLY_US) return;
    int late = (int)((int64_t)(due - sync) % (int)period);
    if (late > (int)period / 2) late -= period;
    if (late < -(int)period / 2) late += period;
    statistics.outOfStep = abs(late);
    int move = -late / 8;
    startTime += (move > NUDGE_US) ? NUDGE_US : (move < -NUDGE_US) ? -NUDGE_US : (move == 0) ? -late : move;
}

static void _Sound(void) {
    static int16_t made[P8_RATE / 60 + 1];
    static int part = 0;
    part += P8_RATE;
    const int count = part / 60;
    part %= 60;
    P8GetSound(made,count);
    if (samples != NULL) fwrite(made,2,count,samples);
    if (added - GET(taken) + count > RING) return;                                  // Flat out, or nobody is listening
    for (int i = 0;i < count;i++) ring[(added + i) % RING] = made[i];
    SET(added,added + count);
}

void MCHFillSound(int16_t *stereo,int frames) {
    static uint32_t part = 0;                                                       // Of a sample : 65536 is one
    static bool isPlaying = false;
    uint32_t waiting = GET(added) - taken;
    if (waiting > USUAL * 3) { taken += waiting - USUAL;waiting = USUAL; }          // Faster than real
    if (!isPlaying && waiting >= USUAL) isPlaying = true;
    uint32_t step = (uint32_t)((uint64_t)P8_RATE * 65536 / rate);
    step += (int32_t)step * ((int)waiting - USUAL) / (USUAL * 64);
    for (;frames > 0;frames--) {
        if (isPlaying && waiting < 2) isPlaying = false;
        int v = 0;
        if (isPlaying) {
            const int a = ring[taken % RING],b = ring[(taken + 1) % RING];
            v = a + (((b - a) * (int)(part >> 1)) >> 15);
            part += step;
            if (part >= 65536) { part -= 65536;waiting--;SET(taken,taken + 1); }
        }
        *stereo++ = v;*stereo++ = v;
    }
}

bool MCHUpdate(void) {
    static uint64_t lastDrawn = 0;
    static uint32_t shownFrame = 0;
    if (paused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    bool draw = true;
    if (wanted != 0) {
        uint64_t due = startTime + (uint64_t)(ticks - startTicks) * 50000 / 3 / wanted;
        if (now < due) return false;
        if (now - due > MCH_FRAME_US * MOST_LATE) { _StartAgain();due = now; }
        _KeepInStep(due);
        draw = now - due < MCH_FRAME_US || now - lastDrawn >= LATE_US;
    }
    if (wanted != 1) draw = now - lastDrawn >= SEEN_US;
    #ifdef CPU_DEBUGGER
    static bool wasShowing = false;                                                 // Don't draw over its screen
    const bool isShowing = DBGIsShowing();
    if (isShowing) draw = false; else if (wasShowing) redraw = true;
    wasShowing = isShowing;
    #endif
    P8Tick();
    _Sound();
    ticks++;statistics.frames++;
    if (P8GetFrames() == shownFrame && !redraw) draw = false;                       // The same as it was
    if (draw && VIDReady()) { shownFrame = P8GetFrames();VIDShow(redraw);redraw = false;lastDrawn = now;statistics.drawn++; }
    statistics.busy += COMClockMicroseconds() - now;
    if (framesLeft != 0) framesLeft--;
    return true;
}
