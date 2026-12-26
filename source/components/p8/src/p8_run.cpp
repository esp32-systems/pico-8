// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_run.cpp
//      Purpose :   Run a cartridge
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Its Lua has a thread of its own, and only one of the two runs at a time. P8Tick() lets it go, and it comes back when it waits
//      for the next frame. So a cartridge can wait anywhere : in a loop of its own, or in a coroutine.
//
//      PICO-8 has 8,000,000 cycles a second, and an instruction is two. What drawing uses is added. A cartridge that takes longer
//      than a frame has to wait for the next, as there, and its _update is done again for each one missed.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "p8_run.h"
extern "C" uint64_t COMClockMicroseconds(void);
#include "lauxlib.h"
#include "lualib.h"
#ifndef RUNTIME
#include "esp_pthread.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#endif

#define CYCLES          (8000000)
#define CHECK           (500)                                                       // Instructions between looks at the time
#define MOST_LATE       (4)                                                         // Frames in one, at the most

P8HOST p8Host = {};
P8CART p8Cart;
char p8Parameter[256] = "";
bool p8IsStepped = false;

const uint8_t p8Colours[32][3] = {                                                  // CC-0, as the font is
    { 0x00,0x00,0x00 },{ 0x1D,0x2B,0x53 },{ 0x7E,0x25,0x53 },{ 0x00,0x87,0x51 },{ 0xAB,0x52,0x36 },{ 0x5F,0x57,0x4F },{ 0xC2,0xC3,0xC7 },{ 0xFF,0xF1,0xE8 },
    { 0xFF,0x00,0x4D },{ 0xFF,0xA3,0x00 },{ 0xFF,0xEC,0x27 },{ 0x00,0xE4,0x36 },{ 0x29,0xAD,0xFF },{ 0x83,0x76,0x9C },{ 0xFF,0x77,0xA8 },{ 0xFF,0xCC,0xAA },
    { 0x29,0x18,0x14 },{ 0x11,0x1D,0x35 },{ 0x42,0x21,0x36 },{ 0x12,0x53,0x59 },{ 0x74,0x2F,0x29 },{ 0x49,0x33,0x3B },{ 0xA2,0x88,0x79 },{ 0xF3,0xEF,0x7D },
    { 0xBE,0x12,0x50 },{ 0xFF,0x6C,0x24 },{ 0xA8,0xE7,0x2E },{ 0x00,0xB5,0x43 },{ 0x06,0x5A,0xB5 },{ 0x75,0x46,0x65 },{ 0xFF,0x6E,0x59 },{ 0xFF,0x9D,0x81 }
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;
static bool itsTurn = false,isAlive = false,isQuitting = false;                     // The Lua's turn ; there is a thread ; it is to end
static pthread_t thread;

static P8STATE state = P8_EMPTY;
static char message[256] = "",nextCart[128] = "";
static int asked = 0;                                                               // What it asked for as it stopped
static uint32_t frames = 0,updates = 0;
static int perFrame = 2,waiting = 0;                                                // Ticks. 2 is 30 frames a second
static float load = 0;
static int late = 1;                                                                // How many frames the last took
static uint32_t instructions = 0,costAt = 0;
static bool isDrawing = false;
static lua_State *current = NULL;                                                   // The coroutine that is running, or the main one
static bool isStopped = false,stopWanted = false;                                   // In the debugger
static uint32_t stopCount = 0;
static int stepKind = 0,stepDepth = 0;
static lua_State *stepIn = NULL;
static uint8_t breaks[8192];                                                        // A bit for each line
static int breakCount = 0;
static uint64_t everDone = 0;
static uint8_t shown[128 * 128] __attribute__((aligned(4)));

static uint8_t buttons[8];
static uint16_t heldFor[8][7];
static int mouseX,mouseY,mouseButtons,mouseWheel;
static uint8_t keys[32];
static int keysIn = 0,keysOut = 0;
static char menuLabels[6][17];
static bool menuCalls[6];
static int menuChosen = 0,menuButtons = 0;
static bool menuStays = false;
static bool keepsTime = true;
static uint64_t began = 0;

// *******************************************************************************************
//
//      The two threads
//
// *******************************************************************************************

static void _Hand(bool toLua) {                                                     // Give the other its turn, and wait for our own
    pthread_mutex_lock(&lock);
    itsTurn = toLua;
    pthread_cond_broadcast(&changed);
    while (itsTurn == toLua && isAlive) pthread_cond_wait(&changed,&lock);
    pthread_mutex_unlock(&lock);
}

static void _Quiet(void) { SNDPlay(-1,-1,0,0);SNDMusic(-1,0,0); }
static uint32_t _Cycles(void) { return instructions * 2 + p8Cost; }

static void _Present(void) {                                                        // Copy the screen, as the palette is now
    const uint8_t *from = p8RAM + ((p8RAM[A_SCREEN_AT] << 8) & 0xE000);
    const uint8_t mode = p8RAM[A_MODE];
    const uint8_t *palette = p8RAM + A_SHOWN,*second = p8RAM + A_SECOND;
    const uint8_t high = p8RAM[A_HIGH_MODE];
    if (mode == 0 && (high & 0xF0) != 0x10) {                                       // Nearly always : two pixels at a time
        static uint16_t pairs[256];
        static uint8_t was[16];
        static bool ready = false;
        if (!ready || memcmp(was,palette,16) != 0) {
            for (int i = 0;i < 256;i++) pairs[i] = (palette[i & 15] & 0x8F) | ((palette[i >> 4] & 0x8F) << 8);
            memcpy(was,palette,16);ready = true;
        }
        uint16_t *to = (uint16_t *)shown;
        for (int i = 0;i < 0x2000;i++) *to++ = pairs[from[i]];
        frames++;
        return;
    }
    for (int y = 0;y < 128;y++) {
        const bool other = (high & 0xF0) == 0x10 && (p8RAM[0x5F70 + (y >> 3)] >> (y & 7) & 1);
        for (int x = 0;x < 128;x++) {
            int sx = x,sy = y;
            switch(mode) {                                                          // Stretched, mirrored, flipped or turned
                case 1: sx = x >> 1;break;
                case 2: sy = y >> 1;break;
                case 3: sx = x >> 1;sy = y >> 1;break;
                case 5: sx = (x < 64) ? x : 127 - x;break;
                case 6: sy = (y < 64) ? y : 127 - y;break;
                case 7: sx = (x < 64) ? x : 127 - x;sy = (y < 64) ? y : 127 - y;break;
                case 129: sx = 127 - x;break;
                case 130: sy = 127 - y;break;
                case 131: case 134: sx = 127 - x;sy = 127 - y;break;
                case 133: sx = y;sy = 127 - x;break;
                case 135: sx = 127 - y;sy = x;break;
            }
            const uint8_t c = (from[sy * 64 + (sx >> 1)] >> ((sx & 1) * 4)) & 15;
            shown[y * 128 + x] = (other ? second[c] : palette[c]) & 0x8F;
        }
    }
    frames++;
}

static void _Frame(void) {                                                          // Wait until the frame's time has gone
    const uint32_t cycles = _Cycles(),each = CYCLES / 60 * perFrame;
    load = (float)cycles / each;
    late = (cycles + each - 1) / each;
    #ifndef RUNTIME                                                                 // The board may need longer than PICO-8 would. Then draw less too
    if (keepsTime) {
        const int took = COMClockMicroseconds() - began,has = 1000000 / 60 * perFrame;
        if ((took + has - 1) / has > late) late = (took + has - 1) / has;
    }
    #endif
    if (late < 1) late = 1;
    if (late > MOST_LATE) late = MOST_LATE;
    _Present();
    waiting = late * perFrame;
    _Hand(false);
    instructions = 0;p8Cost = 0;costAt = 0;
    began = COMClockMicroseconds();
}
void P8KeepTime(bool on) { keepsTime = on; }

void RUNWait(lua_State *L) {
    current = L;
    _Frame();
    if (isQuitting) luaL_error(L,"stopped");
}

// *******************************************************************************************
//
//      The debugger : it stops at a line. The other thread then looks at the Lua, as nothing runs meanwhile
//
// *******************************************************************************************

static int _Depth(lua_State *L) { lua_Debug ar;int n = 0;while (lua_getstack(L,n,&ar)) n++; return n; }

static void _Look(lua_State *L,lua_Debug *ar);
static void _SetHook(lua_State *L) {
    const bool lines = stopWanted || stepKind != 0 || breakCount != 0;
    lua_sethook(L,_Look,LUA_MASKCOUNT | (lines ? LUA_MASKLINE : 0),CHECK);
}

static void _Line(lua_State *L,int line) {
    bool stops = stopWanted || (line > 0 && line < (int)sizeof(breaks) * 8 && (breaks[line >> 3] >> (line & 7) & 1));
    if (stepKind == P8_STEP) stops = true;
    if (stepKind == P8_OVER && L == stepIn && _Depth(L) <= stepDepth) stops = true;
    if (stepKind == P8_OUT && L == stepIn && _Depth(L) < stepDepth) stops = true;
    if (!stops) return;
    stopWanted = false;stepKind = 0;
    current = L;isStopped = true;stopCount++;
    while (isStopped && !isQuitting) _Hand(false);
    isStopped = false;began = COMClockMicroseconds();
    if (isQuitting) luaL_error(L,"stopped");
    _SetHook(L);
}

bool P8IsStopped(void) { return isStopped || (state == P8_FAILED && isAlive); }
void P8Break(void) { if (state == P8_RUNNING && isAlive && !isStopped) { stopWanted = true;if (current != NULL) _SetHook(current); } }
void P8Continue(int kind) {
    if (!isStopped) return;
    stepKind = kind;stepIn = current;stepDepth = _Depth(current);waiting = 0;isStopped = false;
    _SetHook(current);
}
bool P8IsBreakpoint(int line) { return line > 0 && line < (int)sizeof(breaks) * 8 && (breaks[line >> 3] >> (line & 7) & 1); }
void P8SetBreakpoint(int line,bool on) {
    if (line <= 0 || line >= (int)sizeof(breaks) * 8 || P8IsBreakpoint(line) == on) return;
    breaks[line >> 3] ^= 1 << (line & 7);breakCount += on ? 1 : -1;
    if (current != NULL && isAlive) _SetHook(current);
}
lua_State *RUNCurrent(void) { return (isAlive && current != NULL) ? current : NULL; }
void RUNHook(bool on) { if (current == NULL) return; if (on) _SetHook(current); else lua_sethook(current,NULL,0,0); }

static void _Look(lua_State *L,lua_Debug *ar) {                                     // Every few instructions, and perhaps each line
    if (ar->event == LUA_HOOKLINE) { _Line(L,ar->currentline);return; }
    instructions += CHECK;everDone += CHECK;current = L;
    if (isQuitting) luaL_error(L,"stopped");
    if (!isDrawing && _Cycles() > (uint32_t)CYCLES / 60 * perFrame * MOST_LATE) {   // Its own loop, and it doesn't wait. Or a long start
        _Frame();
        if (isQuitting) luaL_error(L,"stopped");
    }
}

void RUNAsk(lua_State *L,int what,const char *text) {
    asked = what;
    if (what == ASK_LOAD) snprintf(nextCart,sizeof(nextCart),"%s",text); else snprintf(message,sizeof(message),"%s",text);
    isQuitting = true;
    luaL_error(L,"stopped");
}

static void _Repeats(void) {                                                        // For btnp() : how many updates each has been down
    for (int p = 0;p < 8;p++) for (int b = 0;b < 7;b++) {
        if (!(buttons[p] >> b & 1)) heldFor[p][b] = 0; else if (heldFor[p][b] < 60000) heldFor[p][b]++;
    }
    updates++;
}

static int _Failed(lua_State *L) {                                                  // As it goes wrong, with everything as it was
    if (isQuitting) return 1;
    snprintf(message,sizeof(message),"%s",lua_tostring(L,1) ? lua_tostring(L,1) : "It failed");
    MEMResetDrawing();
    DRWRectangle(0,0,127,40,TO_FIX(0),true);
    char text[300];
    snprintf(text,sizeof(text),"\x06rwit stopped\n%s",message);
    DRWPrint((const uint8_t *)text,strlen(text),true,1,1,TO_FIX(14));
    _Present();
    current = L;state = P8_FAILED;
    while (!isQuitting) _Hand(false);                                               // The debugger can look, until something else is started
    return 1;
}

static int _Main(lua_State *L) {
    if (luaL_loadbuffer(L,p8Cart.code,p8Cart.codeSize,"@cart")) return lua_error(L);
    lua_call(L,0,0);
    lua_getglobal(L,"_update60");
    const bool isFast = !lua_isnil(L,-1);
    lua_settop(L,0);
    if (isFast) perFrame = 1;
    lua_getglobal(L,"_init");
    if (!lua_isnil(L,-1)) lua_call(L,0,0);
    lua_settop(L,0);
    lua_getglobal(L,"_update");lua_getglobal(L,"_update60");lua_getglobal(L,"_draw");
    const bool hasLoop = !lua_isnil(L,1) || !lua_isnil(L,2) || !lua_isnil(L,3);
    lua_settop(L,0);
    if (hasLoop) for (;;) {
        if (menuChosen) { menuStays = P8CallMenu(L,menuChosen,menuButtons);menuChosen = 0; }
        for (int i = late;i > 0;i--) {
            _Repeats();
            lua_getglobal(L,isFast ? "_update60" : "_update");
            if (!lua_isnil(L,-1)) lua_call(L,0,0);
            lua_settop(L,0);
        }
        lua_getglobal(L,"_draw");
        isDrawing = true;
        if (!lua_isnil(L,-1)) lua_call(L,0,0);
        isDrawing = false;
        lua_settop(L,0);
        RUNWait(L);
    }
    _Present();
    return 0;
}

//
//      Lua's memory. It asks for very many small pieces, and says how large each was when it is done with it, so they
//      are kept in a list for each size and used again. The board's own way took a fifth of a busy cartridge's time.
//      All of it is given back when the cartridge ends.
//
//      The first of it is in the chip's memory. Most of all that has to have Lua's own stack, which is written to all
//      the time : writing to PSRAM is very slow, even with the cache (a C stack there made it 12 times slower).
//
#define SMALL           (256)                                                       // Larger pieces are the system's
#define BLOCK           (32 * 1024)
#define FAST            (72 * 1024)                                                 // How much of the chip's is used

#define MOST_FAST       (24 * 1024)                                                 // The largest piece that can be

typedef struct block { struct block *next; } BLOCKS;
static BLOCKS *blocks;
static void *spare[SMALL / 16 + 1];
static uint8_t *blockAt,*blockEnd;
static int fastLeft;

static void *_System(void *p,size_t was,size_t size) {                              // One of the larger pieces
    #ifdef RUNTIME
    return realloc(p,size);
    #else
    const bool isFast = p != NULL && esp_ptr_internal(p);
    if (isFast) fastLeft += was;
    if ((p == NULL || isFast) && (int)size <= fastLeft && size <= MOST_FAST) {
        void *is = heap_caps_realloc(p,size,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (is != NULL) { fastLeft -= size;return is; }
    }
    return heap_caps_realloc(p,size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static void *_Piece(int each) {                                                     // each * 16 bytes
    void *p = spare[each];
    if (p != NULL) { spare[each] = *(void **)p;return p; }
    const size_t size = each * 16;
    if ((size_t)(blockEnd - blockAt) < size) {
        BLOCKS *b = NULL;
        #ifndef RUNTIME
        if (fastLeft >= BLOCK / 2) { b = (BLOCKS *)heap_caps_malloc(BLOCK / 2,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);fastLeft = (b == NULL) ? 0 : fastLeft - BLOCK / 2; }
        if (b != NULL) blockEnd = (uint8_t *)b + BLOCK / 2;
        #endif
        if (b == NULL) { b = (BLOCKS *)_System(NULL,0,BLOCK);if (b == NULL) return NULL; blockEnd = (uint8_t *)b + BLOCK; }
        b->next = blocks;blocks = b;
        blockAt = (uint8_t *)b + 16;
    }
    p = blockAt;blockAt += size;
    return p;
}

static void _NoBlocks(void) {
    while (blocks != NULL) { BLOCKS *b = blocks;blocks = b->next;free(b); }
    memset(spare,0,sizeof(spare));
    blockAt = blockEnd = NULL;fastLeft = FAST;
}

static void *_Allocate(void *,void *p,size_t was,size_t size) {
    const int from = (p != NULL && was <= SMALL) ? (was + 15) / 16 : 0,to = (size <= SMALL) ? (size + 15) / 16 : 0;
    if (p == NULL && size == 0) return NULL;
    if (from != 0 && from == to) return p;
    if (from == 0 && to == 0 && size != 0) return _System(p,was,size);                  // Large, before and after
    void *is = NULL;
    if (size != 0) {
        is = to ? _Piece(to) : _System(NULL,0,size);
        if (is == NULL) return NULL;
        if (p != NULL) memcpy(is,p,was < size ? was : size);
    }
    if (from) { *(void **)p = spare[from];spare[from] = p; }
    else if (p != NULL) {
        #ifndef RUNTIME
        if (esp_ptr_internal(p)) fastLeft += was;
        #endif
        free(p);
    }
    return is;
}

static void *_Thread(void *) {
    pthread_mutex_lock(&lock);
    while (!itsTurn) pthread_cond_wait(&changed,&lock);
    pthread_mutex_unlock(&lock);
    _NoBlocks();
    began = COMClockMicroseconds();
    lua_State *L = lua_newstate(_Allocate,NULL);
    if (L == NULL) { state = P8_FAILED;snprintf(message,sizeof(message),"There is no memory for it"); }
    else {
        lua_setpico8memory(L,p8RAM);
        P8AddCommands(L);
        current = L;
        _SetHook(L);
        lua_pushcfunction(L,_Failed);lua_pushcfunction(L,_Main);
        const int error = lua_pcall(L,0,0,1);
        if (state == P8_FAILED) {}
        else if (error && !isQuitting) { state = P8_FAILED;snprintf(message,sizeof(message),"%s",lua_tostring(L,-1) ? lua_tostring(L,-1) : "It failed"); }
        else state = P8_STOPPED;
        if (asked == 0 || asked == ASK_STOP) _Present();
        current = NULL;
        lua_close(L);
        _NoBlocks();
    }
    pthread_mutex_lock(&lock);
    isAlive = false;itsTurn = false;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
    return NULL;
}

// *******************************************************************************************
//
//      From outside
//
// *******************************************************************************************

static void _Save(void) {
    uint8_t data[256];
    if (P8SavedChanged(data) && p8Host.saved != NULL) p8Host.saved(p8SavedID,data,true);
}

void P8Stop(void) {
    if (isAlive) {
        isQuitting = true;isStopped = false;
        while (isAlive) _Hand(true);
        pthread_join(thread,NULL);
        _Save();
    }
    isQuitting = false;
}

static bool _Begin(void) {
    P8Stop();
    current = NULL;isStopped = false;stepKind = 0;everDone = 0;
    MEMReset();SNDReset();
    memcpy(p8RAM,p8Cart.data,P8_CART_SIZE);
    p8SavedID[0] = '\0';message[0] = '\0';asked = 0;
    frames = updates = 0;perFrame = 2;waiting = 0;late = 1;load = 0;instructions = p8Cost = 0;isDrawing = false;
    memset(heldFor,0,sizeof(heldFor));memset(menuCalls,0,sizeof(menuCalls));memset(menuLabels,0,sizeof(menuLabels));menuChosen = 0;
    keysIn = keysOut = 0;
    isAlive = true;itsTurn = false;state = P8_RUNNING;
    #ifndef RUNTIME
    esp_pthread_cfg_t config = esp_pthread_get_default_config();
    config.stack_size = 40 * 1024;config.pin_to_core = 0;config.prio = 5;config.thread_name = "lua";
    esp_pthread_set_cfg(&config);
    #endif
    if (pthread_create(&thread,NULL,_Thread,NULL) != 0) { isAlive = false;state = P8_FAILED;snprintf(message,sizeof(message),"There is no memory for it");return false; }
    return true;
}

bool P8Initialise(void) { MEMReset();SNDReset();return true; }

bool P8Start(P8CART *cart,const char *parameter) {
    P8Stop();
    P8FreeCart(&p8Cart);
    memset(breaks,0,sizeof(breaks));breakCount = 0;stopWanted = false;
    p8Cart = *cart;memset(cart,0,sizeof(*cart));
    if (parameter != p8Parameter) snprintf(p8Parameter,sizeof(p8Parameter),"%s",(parameter != NULL) ? parameter : "");
    return _Begin();
}

void P8Tick(void) {
    if (state != P8_RUNNING || isStopped) return;
    if (waiting > 0 && --waiting > 0) return;
    _Hand(true);
    if (isAlive) { if (state == P8_FAILED) _Quiet(); if (frames % 30 == 0) _Save(); return; }
    pthread_join(thread,NULL);
    _Save();_Quiet();
    isQuitting = false;
    if (asked == ASK_RESTART) _Begin();
    if (asked == ASK_LOAD) {
        P8CART *next = P8NewCart();
        if (next != NULL && p8Host.loadCart != NULL && p8Host.loadCart(nextCart,next)) P8Start(next,p8Parameter);
        else { state = P8_FAILED;snprintf(message,sizeof(message),"%.100s isn't here",nextCart); }
        P8DeleteCart(next);
    }
}

P8STATE P8GetState(void) { return state; }
const char *P8GetMessage(void) { return message; }
float P8GetLoad(void) { return (state == P8_RUNNING) ? (float)_Cycles() / (CYCLES / 60 * perFrame) : load; }
int P8GetRate(void) { return 60 / perFrame / late; }
uint32_t P8GetStops(void) { return stopCount; }
void P8Restart(void) { if (p8Cart.code != NULL) _Begin(); }
uint64_t P8GetInstructions(void) { return everDone; }
uint32_t P8GetFrames(void) { return frames; }
void P8GetPicture(uint8_t *to) { memcpy(to,shown,sizeof(shown)); }
int32_t RUNTime(void) { return (int32_t)((int64_t)updates * 65536 * perFrame / 60); }

void P8SetButtons(int player,uint8_t bits) { if (player >= 0 && player < 8) buttons[player] = bits; }
bool RUNButton(int b,int player) {
    if (player < 0 || player > 7 || b < 0 || b > 6) return false;
    return buttons[player] >> b & 1;
}
int RUNButtons(void) { return (buttons[0] & 0x3F) | (buttons[1] & 0x3F) << 8; }
bool RUNPressed(int b,int player) {
    if (player < 0 || player > 7 || b < 0 || b > 6) return false;
    const int scale = (perFrame == 1) ? 2 : 1,n = heldFor[player][b];
    const int first = (p8RAM[A_REPEAT] ? p8RAM[A_REPEAT] : 15) * scale,then = (p8RAM[A_REPEAT + 1] ? p8RAM[A_REPEAT + 1] : 4) * scale;
    return n == 1 || (p8RAM[A_REPEAT] != 255 && n > first && (n - 1 - first) % then == 0);
}
int RUNPressedAll(void) {
    int v = 0;
    for (int p = 0;p < 2;p++) for (int b = 0;b < 6;b++) if (RUNPressed(b,p)) v |= 1 << (p * 8 + b);
    return v;
}

void P8SetMouse(int x,int y,int b,int wheel) { mouseX = x;mouseY = y;mouseButtons = b;mouseWheel = wheel; }
void RUNGetMouse(int *x,int *y,int *b,int *wheel) { *x = mouseX;*y = mouseY;*b = mouseButtons;*wheel = mouseWheel; }
void P8TypeKey(uint8_t key) { if (keysIn - keysOut < 32) keys[keysIn++ & 31] = key; }
int P8KeysWaiting(void) { return keysIn - keysOut; }
bool RUNKeyWaits(void) { return (p8RAM[A_DEVKIT] & 1) && keysIn != keysOut; }
int RUNGetKey(void) { return RUNKeyWaits() ? keys[keysOut++ & 31] : 0; }

void RUNSetMenuItem(int n,const char *label,bool hasCall) { snprintf(menuLabels[n],sizeof(menuLabels[n]),"%s",(label != NULL) ? label : "");menuCalls[n] = hasCall; }
const char *P8GetMenuItem(int n) { return (n >= 1 && n <= 5 && menuLabels[n][0]) ? menuLabels[n] : NULL; }
bool P8ChooseMenuItem(int n,int b) {
    if (P8GetMenuItem(n) == NULL || !menuCalls[n] || state != P8_RUNNING) return false;
    menuChosen = n;menuButtons = b;menuStays = false;waiting = 0;
    P8Tick();
    return menuStays;
}
