// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   Lua-8 : a machine that runs PICO-8 cartridges
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -start <file>       A cartridge on the storage (.p8 .p8.png .p8.rom)
//          -load <file>        The same, but from the PC
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames (60ths of a second), then close
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the 64K when it closes
//          -samples <file>     Save the sound : 16 bits, one channel, 22050Hz
//          -debug              Start stopped, in the debugger (Scroll Lock)
//          -type <text>        Type this once it has started, for a cartridge that uses the keyboard. \n is RETURN
//

#include "lua8.h"
#include "p8_module.h"
#include "control_module.h"
#include "network_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "lua_debugger.h"
#endif
#include <string.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (600)
#define MOST_LOADED     (4 * 1024 * 1024)

static int speed = -1;
static FILE *samples = NULL;                                                        // -samples
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL;
static const char *typeText = NULL,*loadFile = NULL,*startFile = NULL;

static void _Options(void) {
    for (int i = 0;i + 1 < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typeText = value;
        if (strcmp(option,"-load") == 0) loadFile = value;
        if (strcmp(option,"-start") == 0) startFile = value;
        if (strcmp(option,"-samples") == 0) samples = fopen(value,"wb");
    }
}

/**
 * @brief      -load : a cartridge, from the PC.
 */
static bool _Load(void) {
    FILE *f = fopen(loadFile,"rb");
    uint8_t *data = (f == NULL) ? NULL : malloc(MOST_LOADED);
    const int size = (data == NULL) ? 0 : (int)fread(data,1,MOST_LOADED,f);
    if (f != NULL) fclose(f);
    const char *name = strrchr(loadFile,'/');
    char where[FS_MAXFILENAMESIZE+1];
    snprintf(where,sizeof(where),"/%s",(name == NULL) ? loadFile : name + 1);
    const bool ok = size > 0 && FILStartData(where,data,size);
    free(data);
    return ok;
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    MCHRedraw();
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0;a < 0x10000;a++) fputc(P8Peek(a),f);
    return fclose(f) == 0;
}

int MAINPROGRAM(void) {
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    FILInitialise();
    if (!P8Initialise() || !MCHInitialise(SNDGetSampleFrequency())) { LOG("Not enough memory");return 1; }
    INPInitialise();
    CTLSetInput(INPHoldButtons,INPType);
    SETSetVolume(SETGetVolume());
    SETLoad();
    _Options();
    MCHSetSamples(samples);
    if (samples == NULL) SNDSetSource(MCHFillSound);
    if (loadFile != NULL) { if (!_Load()) { LOG("%s : %s",loadFile,P8CartError());return 1; } }
    else if (startFile != NULL) { if (!FILStart(startFile,"")) { LOG("%s can't be started",startFile);if (framesWanted != 0) return 1; } }
    else SETStartLast();
    if (P8GetState() == P8_EMPTY) FILStartOwn();
    if (typeText != NULL) INPType(typeText);
    if (speed >= 0) MCHSetSpeed(speed);
    LOG("Lua-8 started");
    MCHSTATISTICS *s = MCHGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        const char *start = CTLStartWanted();
        if (start != NULL && start[0] == '\0') P8Restart();
        else if (start != NULL && !FILStart(start,"")) LOG("%s can't be started",start);
        #ifdef CPU_DEBUGGER
        DBGUpdate();
        #endif
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (MCHUpdate()) {
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, it uses %d%% of a frame",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * MCH_FRAME_US)),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,(int)(P8GetLoad() * 100));
                last = *s;
            }
            if (enough || MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
            INPUpdate();
        }
        if (enough) break;
        COMUpdate();
    }
    if (samples != NULL) fclose(samples);
    const bool ok = (pictureFile == NULL || _SavePicture()) && (dumpFile == NULL || _SaveMemory());
    P8Stop();
    return ok ? 0 : 1;
}
