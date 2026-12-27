// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger.c
//      Purpose :   The debugger, for Lua
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Scroll Lock stops the program at the next line that it runs, and shows the source, what is in the locals and globals, and
//      what called what. A program that has stopped with an error can be looked at in the same way.
//
//          F5, ESC, Scroll Lock    Run
//          F7                      One line
//          F8                      One line, and all of any function that it calls
//          F6                      Until this function ends
//          F9                      A breakpoint on the chosen line, or take it off
//          Up, down, page up, page down    Choose a line
//          F2                      Back to the line that it is at
//          F4                      What called this function, and what called that. (Then back to the first)
//          F3                      Memory instead of the globals, and back
//          0-9, A-F                The address of the memory
//          Left, right             More of the globals, or of the memory
//          F1                      Start the cartridge again
//          TAB, held               The cartridge's picture
//
//      The Lua is only looked at while it waits, by the main loop. Keys only go in a queue here.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "display_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "usb_keycodes.h"
#include "p8_module.h"
#include "lua_debugger.h"

#define SCALE           (2)
#define CELL_WIDTH      (6 * SCALE)
#define CELL_HEIGHT     (8 * SCALE)
#define COLUMNS         (106)
#define ROWS            (45)
#define LEFT            ((DSP_WIDTH - COLUMNS * CELL_WIDTH) / 2)

#define SOURCE_TOP      (2)
#define SOURCE_ROWS     (28)
#define SOURCE_WIDTH    (66)
#define SIDE            (68)                                                        // Where the locals and the calls are
#define SIDE_WIDTH      (COLUMNS - SIDE)
#define LOCAL_ROWS      (19)
#define CALLS_TOP       (SOURCE_TOP + LOCAL_ROWS + 1)
#define CALL_ROWS       (8)
#define BELOW_TOP       (SOURCE_TOP + SOURCE_ROWS + 1)
#define BELOW_ROWS      (11)
#define BELOW_COLUMNS   (2)                                                         // Of globals
#define KEYS            (16)

enum { PAPER,VALUE,NAME,HERE,BREAKPOINT,CHOSEN };                                   // Values are cyan, names green, where it is yellow
static const uint32_t colours[] = { 0x000044,0x00FFFF,0x00FF00,0xFFFF00,0xC00000,0x303880 };

typedef struct { uint8_t character,colours; } CELL;                                 // Ink, and the paper in the top half
static CELL (*cells)[COLUMNS] = NULL,(*painted)[COLUMNS] = NULL;
static bool showing = false,isPeeping = false,drawAll = false,startStopped = false;
static uint32_t stopsShown = 0;
static int top = 1,chosen = 1,level = 0,globalsFrom = 0;
static bool showsMemory = false;
static uint16_t address = 0x4300;
static uint8_t keyQueue[KEYS];
static uint32_t keysIn = 0,keysOut = 0;

void DBGStartStopped(void) { startStopped = true; }
bool DBGIsShowing(void) { return showing; }

bool DBGKey(uint8_t code) {
    if (!showing && code != KEY_SCROLLLOCK) return false;
    keyQueue[keysIn % KEYS] = code;
    __atomic_store_n(&keysIn,keysIn + 1,__ATOMIC_RELEASE);
    return true;
}

// *******************************************************************************************
//
//                                          The screen
//
// *******************************************************************************************

static void _Clear(void) { for (int y = 0;y < ROWS;y++) for (int x = 0;x < COLUMNS;x++) cells[y][x] = (CELL){ ' ',VALUE | PAPER << 4 }; }

static void _Print(int row,int column,int width,int ink,int paper,const char *text) {   // Filled with spaces to the width
    for (int i = 0;i < width && column + i < COLUMNS;i++) {
        const uint8_t c = (*text != '\0') ? *text++ : ' ';
        cells[row][column + i] = (CELL){ (c < 32 || c > 126) ? '?' : c,ink | paper << 4 };
    }
}

static void _Named(int row,int column,int width,const char *name,const char *value) {
    _Print(row,column,width,NAME,PAPER,name);
    const int length = strlen(name) + 1;
    if (length < width) _Print(row,column + length,width - length,VALUE,PAPER,value);
}

static void _DrawCell(uint8_t *fb,int row,int column) {
    const CELL *c = &cells[row][column];
    const uint8_t *glyph = commonFont + (c->character - 0x20) * 5;
    uint8_t *start = fb + row * CELL_HEIGHT * DSP_STRIDE + (LEFT + column * CELL_WIDTH) * DSP_BYTES_PER_PIXEL;
    for (int y = 0;y < CELL_HEIGHT;y++) {
        uint8_t *p = start + y * DSP_STRIDE;
        for (int x = 0;x < CELL_WIDTH;x++) {
            const bool on = x / SCALE < 5 && (glyph[x / SCALE] >> (y / SCALE) & 1);
            const uint32_t colour = colours[on ? c->colours & 15 : c->colours >> 4];
            *p++ = colour;*p++ = colour >> 8;*p++ = colour >> 16;
        }
    }
}

static void _Show(void) {
    uint8_t *fb = DSPGetFrameBuffer();
    if (fb == NULL) return;
    if (drawAll) { DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,colours[PAPER]);DSPFlush(0,DSP_HEIGHT); }
    for (int row = 0;row < ROWS;row++) {
        if (!drawAll && memcmp(cells[row],painted[row],sizeof(cells[row])) == 0) continue;
        for (int x = 0;x < COLUMNS;x++) if (drawAll || memcmp(&cells[row][x],&painted[row][x],sizeof(CELL)) != 0) _DrawCell(fb,row,x);
        memcpy(painted[row],cells[row],sizeof(cells[row]));
        DSPFlush(row * CELL_HEIGHT,CELL_HEIGHT);
    }
    drawAll = false;
}

static void _Draw(void) {
    char text[COLUMNS * 2],name[40],value[COLUMNS];
    _Clear();
    const int line = P8GetLevel(level,name,sizeof(name)),count = P8GetLineCount(),levels = P8GetLevels();
    snprintf(text,sizeof(text),"%s : line %d, in %s",(P8GetState() == P8_FAILED) ? P8GetMessage() : "Stopped",line,name);
    _Print(0,0,COLUMNS,HERE,PAPER,text);
    if (chosen < 1) chosen = 1;
    if (chosen > count) chosen = count;
    if (chosen < top) top = chosen;
    if (chosen >= top + SOURCE_ROWS) top = chosen - SOURCE_ROWS + 1;
    for (int i = 0;i < SOURCE_ROWS && top + i <= count;i++) {
        const int n = top + i,paper = (n == chosen) ? CHOSEN : PAPER;
        P8GetSource(n,value,SOURCE_WIDTH - 7);
        snprintf(text,sizeof(text),"%5d%c%s",n,(n == chosen) ? '>' : P8IsBreakpoint(n) ? '*' : ' ',value);
        _Print(SOURCE_TOP + i,0,SOURCE_WIDTH,(n == line) ? HERE : VALUE,paper,text);
        for (int x = 0;x < 5;x++) cells[SOURCE_TOP + i][x].colours = ((n == line) ? HERE : NAME) | ((P8IsBreakpoint(n) ? BREAKPOINT : paper) << 4);
    }
    _Print(SOURCE_TOP - 1,SIDE,SIDE_WIDTH,NAME,PAPER,"Locals");
    for (int i = 0;i < LOCAL_ROWS - 1 && P8GetLocal(level,i,name,sizeof(name),value,SIDE_WIDTH - 1);i++) {
        _Named(SOURCE_TOP + i,SIDE,SIDE_WIDTH,name,value);
    }
    _Print(CALLS_TOP - 1,SIDE,SIDE_WIDTH,NAME,PAPER,"Called from (F4)");
    for (int i = 0;i < CALL_ROWS && i < levels;i++) {
        const int at = P8GetLevel(i,name,sizeof(name));
        snprintf(text,sizeof(text),"%5d %s",at,name);
        _Print(CALLS_TOP + i,SIDE,SIDE_WIDTH,(i == level) ? HERE : VALUE,PAPER,text);
        for (int x = 0;x < 5 && i != level;x++) cells[CALLS_TOP + i][SIDE + x].colours = NAME | PAPER << 4;
    }
    if (showsMemory) {
        _Print(BELOW_TOP - 1,0,COLUMNS,NAME,PAPER,"Memory (F3 : globals)");
        for (int row = 0;row < BELOW_ROWS;row++) {
            const uint16_t from = address + row * 16;
            int n = snprintf(text,sizeof(text),"%04x  ",from);
            for (int i = 0;i < 16;i++) n += snprintf(text + n,sizeof(text) - n,"%02x ",P8Peek(from + i));
            text[n++] = ' ';
            for (int i = 0;i < 16;i++) { const uint8_t c = P8Peek(from + i);text[n++] = (c < 32 || c > 126) ? '.' : c; }
            text[n] = '\0';
            _Print(BELOW_TOP + row,0,COLUMNS,VALUE,PAPER,text);
            for (int x = 0;x < 4;x++) cells[BELOW_TOP + row][x].colours = NAME | PAPER << 4;
        }
    } else {
        _Print(BELOW_TOP - 1,0,COLUMNS,NAME,PAPER,"Globals (F3 : memory)");
        const int width = COLUMNS / BELOW_COLUMNS;
        int total = 0;
        while (P8GetGlobal(total,name,sizeof(name),value,2)) total++;
        while (globalsFrom >= total && globalsFrom > 0) globalsFrom -= BELOW_ROWS;
        for (int i = 0;i < BELOW_ROWS * BELOW_COLUMNS && globalsFrom + i < total;i++) {
            if (globalsFrom + i == 0) P8GetGlobal(0,name,sizeof(name),value,width); else P8GetGlobal(globalsFrom + i,name,sizeof(name),value,width);
            _Named(BELOW_TOP + i % BELOW_ROWS,i / BELOW_ROWS * width,width - 1,name,value);
        }
    }
    P8GetSource(chosen,text,sizeof(text));                                          // All of a long line
    if ((int)strlen(text) > SOURCE_WIDTH - 7) _Print(ROWS - 2,0,COLUMNS,VALUE,CHOSEN,text);
    _Print(ROWS - 1,0,COLUMNS,NAME,PAPER,"F5 run  F7 step  F8 step over  F6 step out  F9 breakpoint  F2 here  F4 caller  F3 memory  F1 restart  TAB");
    _Show();
}

// *******************************************************************************************
//
//                                             Keys
//
// *******************************************************************************************

static void _Here(void) {
    char name[40];
    const int line = P8GetLevel(level,name,sizeof(name));
    if (line > 0) { chosen = line;if (line < top || line >= top + SOURCE_ROWS) top = (line > SOURCE_ROWS / 2) ? line - SOURCE_ROWS / 2 : 1; }
}

static void _Leave(void) {                                                          // Its picture comes back
    if (!showing) return;
    showing = false;
    DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0);DSPFlush(0,DSP_HEIGHT);
    MCHRedraw();
}

void DBGGo(int kind) {
    if (P8GetState() == P8_FAILED) { if (kind == P8_GO) { _Leave();SNDMute(false); } return; }
    P8Continue(kind);
    if (kind == P8_GO) { _Leave();SNDMute(false); }
}

static bool _Key(uint8_t code) {                                                    // true : draw it again
    const int digit = (code >= KEY_1 && code <= KEY_9) ? code - KEY_1 + 1 : (code == KEY_0) ? 0 : (code >= KEY_A && code <= KEY_F) ? code - KEY_A + 10 : -1;
    if (digit >= 0 && showsMemory) { address = address << 4 | digit;return true; }
    switch(code) {
        case KEY_F5: case KEY_ESC: case KEY_SCROLLLOCK: DBGGo(P8_GO);return false;
        case KEY_F7: DBGGo(P8_STEP);return false;
        case KEY_F8: DBGGo(P8_OVER);return false;
        case KEY_F6: DBGGo(P8_OUT);return false;
        case KEY_F9: P8SetBreakpoint(chosen,!P8IsBreakpoint(chosen));break;
        case KEY_F1: _Leave();SNDMute(false);P8Restart();return false;
        case KEY_F2: level = 0;_Here();break;
        case KEY_F4: level = (level + 1 < P8GetLevels()) ? level + 1 : 0;_Here();break;
        case KEY_F3: showsMemory = !showsMemory;break;
        case KEY_UP: chosen--;break;
        case KEY_DOWN: chosen++;break;
        case KEY_PAGEUP: chosen -= SOURCE_ROWS;top -= SOURCE_ROWS;break;
        case KEY_PAGEDOWN: chosen += SOURCE_ROWS;top += SOURCE_ROWS;break;
        case KEY_LEFT: if (showsMemory) address -= BELOW_ROWS * 16; else if (globalsFrom >= BELOW_ROWS) globalsFrom -= BELOW_ROWS; break;
        case KEY_RIGHT: if (showsMemory) address += BELOW_ROWS * 16; else globalsFrom += BELOW_ROWS; break;
        default: return false;
    }
    if (top < 1) top = 1;
    return true;
}

void DBGUpdate(void) {
    bool draws = false,isAsked = false;
    if (startStopped && P8GetState() == P8_RUNNING) { startStopped = false;P8Break(); }
    if (cells == NULL) {
        cells = malloc(sizeof(*cells) * ROWS);painted = malloc(sizeof(*painted) * ROWS);
        if (cells == NULL || painted == NULL) { free(cells);cells = NULL;return; }
    }
    while (keysOut != __atomic_load_n(&keysIn,__ATOMIC_ACQUIRE)) {
        const uint8_t code = keyQueue[keysOut++ % KEYS];
        if (showing) draws |= _Key(code);
        else if (code == KEY_SCROLLLOCK) { if (P8IsStopped()) isAsked = true; else P8Break(); }
    }
    if (isAsked || P8GetStops() != stopsShown) {                                    // It has just stopped, or an error is to be looked at
        stopsShown = P8GetStops();
        if (!showing) { showing = drawAll = true;SNDMute(true); }
        level = 0;_Here();draws = true;
    }
    if (!showing) return;
    if (!P8IsStopped() && P8GetState() != P8_RUNNING) { _Leave();SNDMute(false);return; }
    if (KBDIsUSBKeyDown(KEY_TAB) != isPeeping) {                                    // Held : the picture
        isPeeping = !isPeeping;
        DSPFillRect(0,0,DSP_WIDTH,DSP_HEIGHT,0);DSPFlush(0,DSP_HEIGHT);
        if (isPeeping) MCHRedraw(); else draws = drawAll = true;
    }
    if (draws && !isPeeping) _Draw();
}
