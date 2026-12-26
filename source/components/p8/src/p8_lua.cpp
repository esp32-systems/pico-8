// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_lua.cpp
//      Purpose :   The commands that a cartridge has
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From the manual's "API Reference". A number that isn't given, or isn't one, is 0.
//

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include "p8_run.h"
#include "lauxlib.h"
#include "lualib.h"

#define CALL(name)      static int name(lua_State *L)

static inline FIX _Fix(lua_State *L,int n) { return lua_tonumber(L,n).bits(); }
static inline int _Int(lua_State *L,int n) { return _Fix(L,n) >> 16; }
static inline FIX _FixOr(lua_State *L,int n,FIX other) { return lua_isnoneornil(L,n) ? other : _Fix(L,n); }
static inline int _IntOr(lua_State *L,int n,int other) { return lua_isnoneornil(L,n) ? other : _Int(L,n); }
static inline FIX _Colour(lua_State *L,int n) { return lua_isnoneornil(L,n) ? NO_COLOUR : _Fix(L,n); }
static inline int _Give(lua_State *L,FIX v) { lua_pushnumber(L,lua_Number::frombits(v));return 1; }
static inline int _GiveInt(lua_State *L,int v) { return _Give(L,TO_FIX(v)); }
static inline uint8_t _Byte(int at) { return p8RAM[at]; }

// *******************************************************************************************
//
//      Drawing
//
// *******************************************************************************************

CALL(_cls) { DRWClear(_IntOr(L,1,0));return 0; }
CALL(_pset) { DRWPixel(_Int(L,1),_Int(L,2),_Colour(L,3));p8Cost += 2;return 0; }
CALL(_pget) { return _GiveInt(L,DRWGetPixel(_Int(L,1),_Int(L,2))); }
CALL(_sget) { return _GiveInt(L,DRWGetSprite(_Int(L,1),_Int(L,2))); }
CALL(_sset) { DRWSetSprite(_Int(L,1),_Int(L,2),_Colour(L,3));return 0; }
CALL(_rect) { DRWRectangle(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Colour(L,5),false);return 0; }
CALL(_rectfill) { DRWRectangle(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Colour(L,5),true);return 0; }
CALL(_rrect) { DRWRounded(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Int(L,5),_Colour(L,6),false);return 0; }
CALL(_rrectfill) { DRWRounded(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Int(L,5),_Colour(L,6),true);return 0; }
CALL(_circ) { DRWCircle(_Int(L,1),_Int(L,2),_IntOr(L,3,4),_Colour(L,4),false);return 0; }
CALL(_circfill) { DRWCircle(_Int(L,1),_Int(L,2),_IntOr(L,3,4),_Colour(L,4),true);return 0; }
CALL(_oval) { DRWOval(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Colour(L,5),false);return 0; }
CALL(_ovalfill) { DRWOval(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Colour(L,5),true);return 0; }

CALL(_line) {
    const int n = lua_gettop(L);
    if (n <= 1) { if (n == 1) DRWColour(_Colour(L,1)); p8RAM[A_LINE_FLAGS] = 1;return 0; }
    if (n <= 3) {                                                                   // From where the last ended, if there is one
        const int x = _Int(L,1),y = _Int(L,2);
        const int fromX = (int16_t)MEMPeek(A_LINE_X,2),fromY = (int16_t)MEMPeek(A_LINE_Y,2);
        if (_Byte(A_LINE_FLAGS)) { DRWColour(_Colour(L,3));MEMPoke(A_LINE_X,x,2);MEMPoke(A_LINE_Y,y,2);p8RAM[A_LINE_FLAGS] = 0; }
        else DRWLine(fromX,fromY,x,y,_Colour(L,3));
        return 0;
    }
    DRWLine(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Colour(L,5));
    return 0;
}

CALL(_spr) {
    DRWSprites(_Int(L,1),_Int(L,2),_Int(L,3),_FixOr(L,4,TO_FIX(1)),_FixOr(L,5,TO_FIX(1)),lua_toboolean(L,6),lua_toboolean(L,7));
    return 0;
}
CALL(_sspr) {
    const int w = _Int(L,3),h = _Int(L,4);
    DRWStretch(_Int(L,1),_Int(L,2),w,h,_Int(L,5),_Int(L,6),_IntOr(L,7,w),_IntOr(L,8,h),lua_toboolean(L,9),lua_toboolean(L,10));
    return 0;
}
CALL(_mget) { return _GiveInt(L,DRWGetMap(_Int(L,1),_Int(L,2))); }
CALL(_mset) { DRWSetMap(_Int(L,1),_Int(L,2),_Int(L,3));return 0; }
CALL(_map) {
    const int wide = _Byte(A_MAP_WIDTH) ? _Byte(A_MAP_WIDTH) : 256;
    DRWMap(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_IntOr(L,5,wide),_IntOr(L,6,64),_Int(L,7));
    return 0;
}
CALL(_tline) {
    if (lua_gettop(L) <= 1) { const int bits = _IntOr(L,1,13);p8TexturedBits = (bits < 0) ? 0 : (bits > 16) ? 16 : bits;return 0; }
    DRWTextured(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),_Fix(L,5),_Fix(L,6),_FixOr(L,7,0x2000),_Fix(L,8),_Int(L,9));
    return 0;
}
CALL(_fget) {
    const int n = _Int(L,1),flags = (n >= 0 && n < 256) ? _Byte(A_FLAGS + n) : 0;
    if (lua_isnoneornil(L,2)) return _GiveInt(L,flags);
    lua_pushboolean(L,flags >> (_Int(L,2) & 7) & 1);
    return 1;
}
CALL(_fset) {
    const int n = _Int(L,1);
    if (n < 0 || n > 255) return 0;
    uint8_t *at = p8RAM + A_FLAGS + n;
    if (lua_isnoneornil(L,3)) { *at = _Int(L,2);return 0; }
    const int bit = 1 << (_Int(L,2) & 7);
    if (lua_toboolean(L,3)) *at |= bit; else *at &= ~bit;
    return 0;
}

CALL(_print) {
    if (lua_gettop(L) == 0) return 0;
    lua_settop(L,4);
    lua_getglobal(L,"tostr");lua_pushvalue(L,1);lua_call(L,1,1);
    size_t size;
    const char *s = lua_tolstring(L,-1,&size);
    const bool hasPlace = !lua_isnoneornil(L,3);
    const int most = DRWPrint((const uint8_t *)s,size,hasPlace,_Int(L,2),_Int(L,3),_Colour(L,hasPlace ? 4 : 2));
    return _GiveInt(L,most);
}
CALL(_cursor) { p8RAM[A_CURSOR_X] = p8RAM[A_MARGIN] = _Int(L,1);p8RAM[A_CURSOR_Y] = _Int(L,2);DRWColour(_Colour(L,3));return 0; }
CALL(_color) { const uint8_t was = _Byte(A_COLOUR);DRWColour(_FixOr(L,1,TO_FIX(6)));return _GiveInt(L,was); }
CALL(_camera) {
    const int x = (int16_t)MEMPeek(A_CAMERA_X,2),y = (int16_t)MEMPeek(A_CAMERA_Y,2);
    MEMPoke(A_CAMERA_X,_Int(L,1),2);MEMPoke(A_CAMERA_Y,_Int(L,2),2);
    _GiveInt(L,x);_GiveInt(L,y);
    return 2;
}
CALL(_clip) {
    int was[4];
    for (int i = 0;i < 4;i++) was[i] = _Byte(A_CLIP + i);
    if (lua_gettop(L) < 4) DRWClip(0,0,128,128,false);
    else DRWClip(_Int(L,1),_Int(L,2),_Int(L,3),_Int(L,4),lua_toboolean(L,5));
    _GiveInt(L,was[0]);_GiveInt(L,was[1]);_GiveInt(L,was[2] - was[0]);_GiveInt(L,was[3] - was[1]);
    return 4;
}
CALL(_fillp) {
    const FIX was = (_Byte(A_PATTERN) | _Byte(A_PATTERN + 1) << 8) << 16 | _Byte(A_PATTERN_FLAGS) << 13;
    const FIX v = _Fix(L,1);
    p8RAM[A_PATTERN] = v >> 16;p8RAM[A_PATTERN + 1] = v >> 24;
    p8RAM[A_PATTERN_FLAGS] = (v >> 15 & 1) | (v >> 13 & 2) | (v >> 11 & 4);         // .1 hides, .01 is for sprites, .001 for everything
    return _Give(L,was);
}

static void _ResetPalette(int which) {
    for (int i = 0;i < 16;i++) {
        if (which == 0) p8RAM[A_PALETTE + i] = i | (i == 0 ? 0x10 : 0);
        if (which == 1) p8RAM[A_SHOWN + i] = i;
        if (which == 2) p8RAM[A_SECOND + i] = i;
    }
}
static int _SetPalette(int which,int c,int to) {
    uint8_t *at = p8RAM + ((which == 1) ? A_SHOWN : (which == 2) ? A_SECOND : A_PALETTE) + (c & 15);
    const int was = *at;
    if (which == 0) { *at = (*at & 0x10) | (to & 15);return was & 15; }
    *at = to;
    return was;
}
CALL(_pal) {
    if (lua_gettop(L) == 0 || (lua_isnil(L,1) && lua_gettop(L) == 1)) { for (int i = 0;i < 3;i++) _ResetPalette(i); return 0; }
    if (lua_istable(L,1)) {
        const int which = _Int(L,2);
        lua_pushnil(L);
        while (lua_next(L,1)) {
            if (lua_isnumber(L,-2)) _SetPalette(which,_Int(L,-2),_Int(L,-1));
            lua_pop(L,1);
        }
        return 0;
    }
    if (lua_gettop(L) == 1) { _ResetPalette(_Int(L,1));return 0; }
    return _GiveInt(L,_SetPalette(_Int(L,3),_Int(L,1),_Int(L,2)));
}
CALL(_palt) {
    if (lua_isnoneornil(L,1)) { for (int i = 0;i < 16;i++) p8RAM[A_PALETTE + i] = (_Byte(A_PALETTE + i) & 15) | (i == 0 ? 0x10 : 0); return 0; }
    if (lua_isnoneornil(L,2)) {
        const int bits = _Int(L,1);
        for (int i = 0;i < 16;i++) p8RAM[A_PALETTE + i] = (_Byte(A_PALETTE + i) & 15) | ((bits >> (15 - i) & 1) << 4);
        return 0;
    }
    uint8_t *at = p8RAM + A_PALETTE + (_Int(L,1) & 15);
    const bool was = *at & 0x10;
    *at = (*at & 15) | (lua_toboolean(L,2) ? 0x10 : 0);
    lua_pushboolean(L,was);
    return 1;
}

// *******************************************************************************************
//
//      Memory
//
// *******************************************************************************************

static int _Peek(lua_State *L,int bytes) {
    const uint32_t at = (uint32_t)_Int(L,1) & 0xFFFF;
    int n = _IntOr(L,2,1);
    if (n > 8192) n = 8192;
    if (n <= 0) return 0;
    luaL_checkstack(L,n,"peek");
    for (int i = 0;i < n;i++) { const int32_t v = MEMPeek(at + i * bytes,bytes);_Give(L,(bytes == 4) ? v : TO_FIX(v)); }
    p8Cost += n;
    return n;
}
static int _Poke(lua_State *L,int bytes) {
    const uint32_t at = (uint32_t)_Int(L,1) & 0xFFFF;
    const int n = lua_gettop(L);
    if (n == 1) MEMPoke(at,0,bytes);
    for (int i = 2;i <= n;i++) { const FIX v = _Fix(L,i);MEMPoke(at + (i - 2) * bytes,(bytes == 4) ? v : v >> 16,bytes); }
    p8Cost += n;
    return 0;
}
CALL(_peek) { return _Peek(L,1); }
CALL(_peek2) { return _Peek(L,2); }
CALL(_peek4) { return _Peek(L,4); }
CALL(_poke) { return _Poke(L,1); }
CALL(_poke2) { return _Poke(L,2); }
CALL(_poke4) { return _Poke(L,4); }

static inline int32_t _Size(lua_State *L,int n) { return _Int(L,n) & 0xFFFF; }      // Up to FFFF, so -1 is a lot

CALL(_memcpy) { MEMCopy(_Size(L,1),_Size(L,2),_Size(L,3));p8Cost += _Size(L,3) / 2;return 0; }
CALL(_memset) { MEMSet(_Size(L,1),_Int(L,2),_Size(L,3));p8Cost += _Size(L,3) / 2;return 0; }

static int _Between(lua_State *L,bool writes) {                                     // reload() and cstore()
    int32_t to = _Size(L,1),from = _Size(L,2),size = lua_isnoneornil(L,3) ? P8_CART_SIZE : _Size(L,3);
    P8CART *other = NULL,*cart = &p8Cart;
    if (lua_isstring(L,4) && !writes) {
        other = P8NewCart();
        if (other == NULL || p8Host.loadCart == NULL || !p8Host.loadCart(lua_tostring(L,4),other)) { P8DeleteCart(other);return 0; }
        cart = other;
    }
    if (lua_isstring(L,4) && writes) return 0;                                      // Another cartridge isn't changed
    for (int32_t i = 0;i < size;i++) {
        if (writes) { if (to + i < P8_CART_SIZE) cart->data[to + i] = p8RAM[MEMMap(from + i)]; }
        else p8RAM[MEMMap(to + i)] = (from + i < P8_CART_SIZE) ? cart->data[from + i] : 0;
    }
    P8DeleteCart(other);
    p8Cost += size;
    return _GiveInt(L,size);
}
CALL(_reload) { return _Between(L,false); }
CALL(_cstore) { return _Between(L,true); }

char p8SavedID[65] = "";
static uint8_t savedAs[256];
bool P8SavedChanged(uint8_t *was) {
    if (p8SavedID[0] == '\0' || memcmp(savedAs,p8RAM + A_SAVED,256) == 0) return false;
    memcpy(savedAs,p8RAM + A_SAVED,256);memcpy(was,savedAs,256);
    return true;
}
CALL(_cartdata) {
    const char *id = lua_tostring(L,1);
    if (id == NULL || id[0] == '\0') { p8SavedID[0] = '\0';return 0; }
    if (strlen(id) > 64) return luaL_error(L,"cartdata id too long");
    for (const char *p = id;*p;p++) if (!isalnum((unsigned char)*p) && *p != '_' && *p != '-') return luaL_error(L,"bad cartdata id");
    if (p8SavedID[0] != '\0') return luaL_error(L,"cartdata() can only be called once");
    strcpy(p8SavedID,id);
    memset(p8RAM + A_SAVED,0,256);
    const bool ok = p8Host.saved != NULL && p8Host.saved(id,p8RAM + A_SAVED,false);
    memcpy(savedAs,p8RAM + A_SAVED,256);
    lua_pushboolean(L,ok);
    return 1;
}
CALL(_dget) { const int n = _Int(L,1);return _Give(L,(n >= 0 && n < 64) ? MEMPeek(A_SAVED + n * 4,4) : 0); }
CALL(_dset) { const int n = _Int(L,1);if (n >= 0 && n < 64) MEMPoke(A_SAVED + n * 4,_Fix(L,2),4);return 0; }

// *******************************************************************************************
//
//      Tables
//
// *******************************************************************************************

CALL(_add) {
    if (!lua_istable(L,1)) return 0;
    const int n = lua_rawlen(L,1);
    if (lua_isnoneornil(L,3)) { lua_pushvalue(L,2);lua_rawseti(L,1,n + 1);lua_pushvalue(L,2);return 1; }
    int at = _Int(L,3);
    if (at < 1) at = 1;
    if (at > n + 1) at = n + 1;
    for (int i = n;i >= at;i--) { lua_rawgeti(L,1,i);lua_rawseti(L,1,i + 1); }
    lua_pushvalue(L,2);lua_rawseti(L,1,at);
    lua_pushvalue(L,2);
    p8Cost += n - at;
    return 1;
}
static int _Remove(lua_State *L,int at,int n) {
    lua_rawgeti(L,1,at);
    for (int i = at;i < n;i++) { lua_rawgeti(L,1,i + 1);lua_rawseti(L,1,i); }
    lua_pushnil(L);lua_rawseti(L,1,n);
    p8Cost += n - at;
    return 1;
}
CALL(_del) {
    if (!lua_istable(L,1)) return 0;
    const int n = lua_rawlen(L,1);
    for (int i = 1;i <= n;i++) {
        lua_rawgeti(L,1,i);
        const bool same = lua_compare(L,-1,2,LUA_OPEQ);
        lua_pop(L,1);p8Cost += 2;
        if (same) return _Remove(L,i,n);
    }
    return 0;
}
CALL(_deli) {
    if (!lua_istable(L,1)) return 0;
    const int n = lua_rawlen(L,1),at = _IntOr(L,2,n);
    return (at >= 1 && at <= n) ? _Remove(L,at,n) : 0;
}
CALL(_count) {
    if (!lua_istable(L,1)) return _GiveInt(L,0);
    const int n = lua_rawlen(L,1);
    int found = 0;
    for (int i = 1;i <= n;i++) {
        lua_rawgeti(L,1,i);
        if (lua_isnoneornil(L,2) ? !lua_isnil(L,-1) : lua_compare(L,-1,2,LUA_OPEQ)) found++;
        lua_pop(L,1);
    }
    return _GiveInt(L,found);
}
CALL(_NextOf) {                                                                     // The table, where it is, and what was there : it may have been deleted since
    int at = lua_tointeger(L,lua_upvalueindex(2));
    lua_rawgeti(L,lua_upvalueindex(1),at);
    if (at == 0 || lua_rawequal(L,-1,lua_upvalueindex(3))) { lua_pop(L,1);lua_rawgeti(L,lua_upvalueindex(1),++at); }
    const int n = lua_rawlen(L,lua_upvalueindex(1));
    while (lua_isnil(L,-1) && at < n) { lua_pop(L,1);lua_rawgeti(L,lua_upvalueindex(1),++at); }
    lua_pushinteger(L,at);lua_replace(L,lua_upvalueindex(2));
    lua_pushvalue(L,-1);lua_replace(L,lua_upvalueindex(3));
    p8Cost += 4;
    return 1;
}
static int _Nothing(lua_State *) { return 0; }
CALL(_all) {
    if (!lua_istable(L,1)) { lua_pushcfunction(L,_Nothing);return 1; }
    lua_pushvalue(L,1);lua_pushinteger(L,0);lua_pushnil(L);
    lua_pushcclosure(L,_NextOf,3);
    return 1;
}
CALL(_foreach) {
    if (!lua_istable(L,1)) return 0;
    lua_settop(L,2);
    _all(L);
    for (;;) {
        lua_pushvalue(L,3);lua_call(L,0,1);
        if (lua_isnil(L,-1)) return 0;
        lua_pushvalue(L,2);lua_insert(L,-2);lua_call(L,1,0);
    }
}
CALL(_pairs) {                                                                      // (nil is allowed)
    if (lua_isnoneornil(L,1)) { lua_pushcfunction(L,_Nothing);return 1; }
    lua_pushvalue(L,lua_upvalueindex(1));lua_pushvalue(L,1);lua_call(L,1,3);
    return 3;
}
CALL(_pack) {
    const int n = lua_gettop(L);
    lua_createtable(L,n,1);
    lua_insert(L,1);
    for (int i = n;i >= 1;i--) lua_rawseti(L,1,i);
    _GiveInt(L,n);lua_setfield(L,1,"n");
    return 1;
}
CALL(_unpack) {
    if (!lua_istable(L,1)) return 0;
    const int from = _IntOr(L,2,1),to = _IntOr(L,3,lua_rawlen(L,1));
    if (from > to) return 0;
    if (!lua_checkstack(L,to - from + 1)) return luaL_error(L,"too many results to unpack");
    for (int i = from;i <= to;i++) lua_rawgeti(L,1,i);
    return to - from + 1;
}
CALL(_sub) {
    size_t size;
    const char *s = lua_tolstring(L,1,&size);
    if (s == NULL) return 0;
    const int n = size;
    int from = _IntOr(L,2,1),to = lua_isnone(L,3) ? n : lua_isnumber(L,3) ? _Int(L,3) : from;
    if (from < 0) { from += n + 1;if (from < 1) from = 1; }
    if (lua_isnumber(L,3) && to < 0) to += n + 1;
    if (!lua_isnone(L,3) && !lua_isnumber(L,3)) to = from;
    if (from < 1) from = 1;
    if (to > n) to = n;
    if (from > to) lua_pushliteral(L,""); else lua_pushlstring(L,s + from - 1,to - from + 1);
    return 1;
}
CALL(_StringIndex) {                                                                // ("abc")[2]
    if (!lua_isnumber(L,2) || lua_type(L,2) != LUA_TNUMBER) return 0;
    size_t size;
    const char *s = lua_tolstring(L,1,&size);
    int at = _Int(L,2);
    if (at < 0) at += size + 1;
    if (at < 1 || at > (int)size) return 0;
    lua_pushlstring(L,s + at - 1,1);
    return 1;
}

// *******************************************************************************************
//
//      Everything else
//
// *******************************************************************************************

static uint32_t randomHigh,randomLow;
static uint32_t _Random(void) {
    randomHigh = ((randomHigh << 16) | (randomHigh >> 16)) + randomLow;randomLow += randomHigh;
    return randomHigh;
}
static void _Seed(uint32_t seed) {
    randomHigh = seed ? seed ^ 0xBEAD29BA : 0x60009755;randomLow = seed ? seed : 0xDEADBEEF;
    for (int i = 0;i < 32;i++) _Random();
}
CALL(_srand) { _Seed(_Fix(L,1));return 0; }
CALL(_rnd) {
    if (lua_istable(L,1)) {
        const int n = lua_rawlen(L,1);
        if (n == 0) return 0;
        lua_rawgeti(L,1,_Random() % n + 1);
        return 1;
    }
    const uint32_t most = _FixOr(L,1,TO_FIX(1));
    return _Give(L,most ? _Random() % most : 0);
}

CALL(_btn) {
    if (lua_isnoneornil(L,1)) return _GiveInt(L,RUNButtons());
    lua_pushboolean(L,RUNButton(_Int(L,1),_Int(L,2)));
    return 1;
}
CALL(_btnp) {
    if (lua_isnoneornil(L,1)) return _GiveInt(L,RUNPressedAll());
    lua_pushboolean(L,RUNPressed(_Int(L,1),_Int(L,2)));
    return 1;
}
CALL(_time) { return _Give(L,RUNTime()); }
CALL(_flip) { RUNWait(L);return 0; }
CALL(_stop) { RUNAsk(L,ASK_STOP,lua_isstring(L,1) ? lua_tostring(L,1) : "");return 0; }
CALL(_run) { snprintf(p8Parameter,sizeof(p8Parameter),"%s",lua_isstring(L,1) ? lua_tostring(L,1) : "");RUNAsk(L,ASK_RESTART,"");return 0; }
CALL(_load) {
    const char *name = lua_tostring(L,1);
    if (name == NULL) return 0;
    snprintf(p8Parameter,sizeof(p8Parameter),"%s",lua_isstring(L,3) ? lua_tostring(L,3) : "");
    RUNAsk(L,ASK_LOAD,name);
    return 0;
}
CALL(_assert) {
    if (lua_toboolean(L,1)) return lua_gettop(L);
    return luaL_error(L,"%s",lua_isstring(L,2) ? lua_tostring(L,2) : "assertion failed!");
}
static int _reset(lua_State *) { MEMResetDrawing();return 0; }
CALL(_printh) {
    lua_getglobal(L,"tostr");lua_pushvalue(L,1);lua_call(L,1,1);
    if (p8Host.log != NULL) p8Host.log(lua_tostring(L,-1));
    return 0;
}
CALL(_menuitem) {
    const int n = _Int(L,1) & 0xFF;
    if (lua_isnil(L,1) || n < 1 || n > 5) return 0;
    lua_getfield(L,LUA_REGISTRYINDEX,"menu");
    lua_pushvalue(L,3);lua_rawseti(L,-2,n);
    RUNSetMenuItem(n,lua_isstring(L,2) ? lua_tostring(L,2) : NULL,lua_isfunction(L,3));
    return 0;
}
bool P8CallMenu(lua_State *L,int n,int buttons) {
    bool stays = false;
    lua_getfield(L,LUA_REGISTRYINDEX,"menu");lua_rawgeti(L,-1,n);
    if (lua_isfunction(L,-1)) { lua_pushinteger(L,buttons);lua_call(L,1,1);stays = lua_toboolean(L,-1); }
    lua_settop(L,0);
    return stays;
}
CALL(_extcmd) {
    const char *what = lua_tostring(L,1);
    if (what != NULL && strcmp(what,"reset") == 0) RUNAsk(L,ASK_RESTART,"");
    if (what != NULL && strcmp(what,"shutdown") == 0) RUNAsk(L,ASK_STOP,"");
    return 0;
}
CALL(_stat) {
    const int n = _Int(L,1);
    int x,y,buttons,wheel,now[6] = { 2026,1,1,0,0,0 };
    switch(n) {
        case 0: { const int k = lua_gc(L,LUA_GCCOUNT,0);return _Give(L,TO_FIX(k) + (lua_gc(L,LUA_GCCOUNTB,0) << 6)); }
        case 1: case 2: return _Give(L,(FIX)(P8GetLoad() * 65536));
        case 5: return _GiveInt(L,41);
        case 124: lua_pushliteral(L,"/");return 1;
        case 4: lua_pushliteral(L,"");return 1;
        case 6: lua_pushstring(L,p8Parameter);return 1;
        case 7: case 8: return _GiveInt(L,P8GetRate());
        case 30: lua_pushboolean(L,RUNKeyWaits());return 1;
        case 31: { const int k = RUNGetKey();const char c = k;if (k <= 0) lua_pushliteral(L,""); else lua_pushlstring(L,&c,1); return 1; }
        case 32: case 33: case 34: case 36: RUNGetMouse(&x,&y,&buttons,&wheel);return _GiveInt(L,(n == 32) ? x : (n == 33) ? y : (n == 34) ? buttons : wheel);
        case 110: lua_pushboolean(L,p8IsStepped);return 1;
    }
    if (n == 28) { lua_pushboolean(L,p8Host.isKeyDown != NULL && p8Host.isKeyDown(_Int(L,2)));return 1; }
    if (n >= 80 && n <= 95) { if (p8Host.clock != NULL) p8Host.clock(now,n >= 90); return _GiveInt(L,(n % 10 < 6) ? now[n % 10] : 0); }
    if (n == 57) { lua_pushboolean(L,SNDStatus(57));return 1; }
    if (n >= 16 && n <= 26) return _GiveInt(L,SNDStatus(n + 30));
    if ((n >= 46 && n <= 56) || n == 108 || n == 109) return _GiveInt(L,SNDStatus(n));
    return _GiveInt(L,0);
}
CALL(_sfx) { SNDPlay(_Int(L,1),_IntOr(L,2,-1),_Int(L,3),_Int(L,4));return 0; }
CALL(_music) { SNDMusic(_Int(L,1),_Int(L,2),_Int(L,3));return 0; }
CALL(_serial) { return _GiveInt(L,(_Int(L,1) == 0x808) ? SNDSerial(_Size(L,2),_Size(L,3)) : 0); }
static int _silent(lua_State *) { return 0; }

static const luaL_Reg commands[] = {
    { "cls",_cls },{ "pset",_pset },{ "pget",_pget },{ "sget",_sget },{ "sset",_sset },{ "line",_line },{ "rect",_rect },{ "rectfill",_rectfill },
    { "rrect",_rrect },{ "rrectfill",_rrectfill },{ "circ",_circ },{ "circfill",_circfill },{ "oval",_oval },{ "ovalfill",_ovalfill },
    { "spr",_spr },{ "sspr",_sspr },{ "map",_map },{ "mapdraw",_map },{ "tline",_tline },{ "mget",_mget },{ "mset",_mset },{ "fget",_fget },{ "fset",_fset },
    { "print",_print },{ "cursor",_cursor },{ "color",_color },{ "camera",_camera },{ "clip",_clip },{ "fillp",_fillp },{ "pal",_pal },{ "palt",_palt },
    { "peek",_peek },{ "peek2",_peek2 },{ "peek4",_peek4 },{ "poke",_poke },{ "poke2",_poke2 },{ "poke4",_poke4 },{ "memcpy",_memcpy },{ "memset",_memset },
    { "reload",_reload },{ "cstore",_cstore },{ "cartdata",_cartdata },{ "dget",_dget },{ "dset",_dset },
    { "add",_add },{ "del",_del },{ "deli",_deli },{ "count",_count },{ "all",_all },{ "foreach",_foreach },{ "sub",_sub },{ "pack",_pack },{ "unpack",_unpack },
    { "rnd",_rnd },{ "srand",_srand },{ "btn",_btn },{ "btnp",_btnp },{ "time",_time },{ "t",_time },{ "flip",_flip },{ "stop",_stop },{ "run",_run },
    { "load",_load },{ "assert",_assert },{ "reset",_reset },{ "printh",_printh },{ "menuitem",_menuitem },{ "extcmd",_extcmd },{ "stat",_stat },
    { "sfx",_sfx },{ "music",_music },{ "serial",_serial },{ "holdframe",_silent },{ "_set_fps",_silent },
    { NULL,NULL }
};

void P8AddCommands(lua_State *L) {
    luaL_requiref(L,"_G",luaopen_base,1);lua_pop(L,1);
    luaL_requiref(L,"pico8",luaopen_pico8,1);lua_pop(L,1);
    luaL_requiref(L,"coroutine",luaopen_coroutine,1);
    static const char *const routines[][2] = { { "cocreate","create" },{ "coresume","resume" },{ "costatus","status" },{ "yield","yield" } };
    for (int i = 0;i < 4;i++) { lua_getfield(L,-1,routines[i][1]);lua_setglobal(L,routines[i][0]); }
    lua_pop(L,1);
    static const char *const hidden[] = { "coroutine","pico8","dofile","loadfile","loadstring","collectgarbage","tostring","tonumber","pcall","xpcall","error","_VERSION","_G" };
    for (size_t i = 0;i < sizeof(hidden) / sizeof(hidden[0]);i++) { lua_pushnil(L);lua_setglobal(L,hidden[i]); }
    lua_getglobal(L,"pairs");lua_pushcclosure(L,_pairs,1);lua_setglobal(L,"pairs");
    for (const luaL_Reg *r = commands;r->name != NULL;r++) { lua_pushcfunction(L,r->func);lua_setglobal(L,r->name); }
    lua_newtable(L);lua_setfield(L,LUA_REGISTRYINDEX,"menu");
    lua_pushliteral(L,"");                                                          // Strings can be indexed
    lua_newtable(L);lua_pushcfunction(L,_StringIndex);lua_setfield(L,-2,"__index");
    lua_setmetatable(L,-2);lua_pop(L,1);
    static const struct { uint8_t c;FIX v; } glyphs[] = {                           // The buttons' pictures are numbers
        { 0x8B,0 },{ 0x91,1 },{ 0x94,2 },{ 0x83,3 },{ 0x8E,4 },{ 0x97,5 }
    };
    for (int i = 0;i < 6;i++) { const char name[2] = { (char)glyphs[i].c,0 };_GiveInt(L,glyphs[i].v);lua_setglobal(L,name); }
    static const uint16_t patterns[][2] = { { 0x80,0x0000 },{ 0x81,0x5A5A },{ 0x84,0x7D7D } };    // And others are patterns
    for (int i = 0;i < 3;i++) { const char name[2] = { (char)patterns[i][0],0 };_Give(L,(FIX)((uint32_t)patterns[i][1] << 16 | (i ? 0x8000 : 0)));lua_setglobal(L,name); }
    _Seed(1);
}
