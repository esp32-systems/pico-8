// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   The keyboard, gamepads and mouse, as a cartridge sees them
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Esc        Start the cartridge again
//      Ctrl-F12        Turbo, on or off
//      P, Enter        The menu, unless the cartridge has the keyboard. (So does a pad's Start)
//
//      Player one is the cursor keys, with Z, C or N, and X, V or M. Player two is S F E D, with left Shift or Tab, and A or Q. Each
//      pad is a player as well.
//

#include <stdlib.h>
#include <string.h>
#include "pico_8.h"
#include "p8_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "lua_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define DEAD            (64)                                                        // A stick this near its middle is there
#define A_DEVKIT        (0x5F2D)                                                    // 1 : it has the keyboard and the mouse
#define A_PAUSE         (0x5F30)                                                    // 1 : not the menu, this time

static volatile bool turboWanted = false,resetWanted = false,menuWanted = false;
static uint8_t held[8];
static char *toType = NULL;
static int typed = 0,swapped = 0;

static const struct { uint8_t key,player,bit; } keys[] = {
    { KEY_LEFT,0,P8_LEFT },{ KEY_RIGHT,0,P8_RIGHT },{ KEY_UP,0,P8_UP },{ KEY_DOWN,0,P8_DOWN },
    { KEY_Z,0,P8_O },{ KEY_C,0,P8_O },{ KEY_N,0,P8_O },{ KEY_X,0,P8_X },{ KEY_V,0,P8_X },{ KEY_M,0,P8_X },
    { KEY_S,1,P8_LEFT },{ KEY_F,1,P8_RIGHT },{ KEY_E,1,P8_UP },{ KEY_D,1,P8_DOWN },
    { KEY_LEFTSHIFT,1,P8_O },{ KEY_TAB,1,P8_O },{ KEY_A,1,P8_X },{ KEY_Q,1,P8_X }
};

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    if (DBGKey(code)) return;
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
    if (code == KEY_ENTER || code == KEY_P) menuWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }
void INPHoldButtons(int player,uint8_t bits) { if (player >= 0 && player < 8) held[player] = bits; }
void INPSetSwapped(int on) { swapped = on; }
int INPGetSwapped(void) { return swapped; }

void INPType(const char *text) {
    free(toType);
    toType = strdup(text);typed = 0;
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\r';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

static void _Mouse(void) {
    int32_t x = 0,y = 0,buttons = 0;
    HIDGetMouseStatus(&x,&y,&buttons);
    static int32_t lastWheel = 0;
    const int32_t wheel = HIDGetMouseWheel();
    const int turned = wheel - lastWheel;
    lastWheel = wheel;
    x = (x - VID_LEFT) / VID_SCALE;y = (y - VID_TOP) / VID_SCALE;
    P8SetMouse((x < 0) ? 0 : (x > 127) ? 127 : x,(y < 0) ? 0 : (y > 127) ? 127 : y,buttons,(turned > 0) - (turned < 0));
}

void INPUpdate(void) {
    const bool hasKeyboard = P8Peek(A_DEVKIT) & 1;
    uint8_t bits[8];
    static bool wasStart = false;
    bool isStart = false;
    memcpy(bits,held,sizeof(bits));
    for (size_t i = 0;i < sizeof(keys) / sizeof(keys[0]);i++) if (KBDIsUSBKeyDown(keys[i].key)) bits[keys[i].player] |= keys[i].bit;
    for (int i = 0;i < HID_MAX_GAMEPADS;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        if (p == NULL || !p->connected) continue;
        const int x = (p->dx != 0) ? p->dx * 128 : p->lx,y = (p->dy != 0) ? p->dy * 128 : p->ly;
        const bool one = p->b || p->y,two = p->a || p->x;                           // The bottom and left, or the right and top
        bits[i] |= ((x < -DEAD) ? P8_LEFT : 0) | ((x > DEAD) ? P8_RIGHT : 0) | ((y < -DEAD) ? P8_UP : 0) | ((y > DEAD) ? P8_DOWN : 0) |
                   ((swapped ? two : one) ? P8_O : 0) | ((swapped ? one : two) ? P8_X : 0);
        if (p->buttons & HIDPAD_MENU) isStart = true;
    }
    for (int i = 0;i < 8;i++) P8SetButtons(i,bits[i]);
    _Mouse();
    for (uint8_t c;(c = KBDGetKey()) != 0;) if (hasKeyboard) P8TypeKey(c);
    if (toType != NULL && hasKeyboard && P8KeysWaiting() < 4) {
        if (toType[typed] != '\0') P8TypeKey(toType[typed++]); else { free(toType);toType = NULL; }
    }
    if (isStart && !wasStart) menuWanted = true;
    wasStart = isStart;
    if (menuWanted) {
        menuWanted = false;
        if (P8Peek(A_PAUSE) & 1) P8Poke(A_PAUSE,0); else if (!hasKeyboard || isStart) MENOpen();
    }
    if (turboWanted) { turboWanted = false;MCHSetSpeed(MCHGetSpeed() == 0 ? 1 : 0); }
    if (resetWanted) { resetWanted = false;P8Restart(); }
}
