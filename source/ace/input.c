// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, gamepads, and typing by itself
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Esc        Turn it off and on
//

#include <stdlib.h>
#include <string.h>
#include "ace.h"
#include "ace_module.h"
#include "usb_keycodes.h"
#include "roms_module.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either
#define DEAD            (64)                                                        // A stick this near its middle is there

static volatile bool resetWanted = false,turboWanted = false;
static char *toType = NULL;
#define MOST_SNAPSHOT   (0x20000)
#define AFTER_FRAMES    (100)                                                       // What is typed is for what has been started

static bool startsTape = false;
static int waitFrames = 0;

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

void INPRestart(void) { KEYType("");free(toType);toType = NULL;startsTape = false;waitFrames = 0;MCHReset(); }
void INPStartTape(void) { INPRestart();startsTape = true; }

bool INPStartSnapshot(const uint8_t *data,int size) {
    INPRestart();
    if (!SNPLoad(data,size)) return false;
    waitFrames = AFTER_FRAMES;
    return true;
}

/**
 * @brief      A file that is on the storage : a tape, or a snapshot.
 */
bool INPStartFile(const char *name) {
    if (!SNPIsSnapshot(name)) { if (!TAPInsert(name)) return false; INPStartTape();return true; }
    const int32_t h = FSOpenMode((char *)name,FSMODE_READ);
    if (h < 0) return false;
    uint8_t *data = malloc(MOST_SNAPSHOT);
    const int32_t size = (data == NULL) ? -1 : FSRead(h,data,MOST_SNAPSHOT);
    FSClose(h);
    const bool ok = size > 0 && INPStartSnapshot(data,size);
    free(data);
    return ok;
}

/**
 * @brief      Once FORTH has started : load the tape's first program, and run it.
 */
static void _Start(void) {
    static char text[1024];
    startsTape = false;
    if (!TAPCommand(text,sizeof(text))) { LOG("There is nothing on the tape");return; }
    KEYType(text);
}

void INPFrame(void) {
    if (!MCHIsReady()) return;
    if (startsTape) { _Start();return; }
    if (waitFrames > 0) { waitFrames--;return; }
    if (toType == NULL || KEYIsTyping()) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

void INPUpdate(void) {
    for (int i = 0;i < 2;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        uint8_t bits = 0;
        if (p != NULL && p->connected) {
            const int x = (p->dx != 0) ? p->dx * 128 : p->lx,y = (p->dy != 0) ? p->dy * 128 : p->ly;
            bits = ((x < -DEAD) ? JOY_LEFT : 0) | ((x > DEAD) ? JOY_RIGHT : 0) | ((y < -DEAD) ? JOY_UP : 0) | ((y > DEAD) ? JOY_DOWN : 0) |
                   ((p->a || p->x) ? JOY_BUTTON : 0) | ((p->b || p->y) ? JOY_BUTTON2 : 0);
        }
        KEYSetJoystick(i,bits);
    }
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}
