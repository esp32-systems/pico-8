// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_debug.cpp
//      Purpose :   Looking at a cartridge's Lua, for the debugger and control.py
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      These are called by the other thread, while the Lua's waits : at a line, at an error, or for the next frame. They use the
//      coroutine that it was in, and leave its stack as it was.
//

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "p8_run.h"
#include "lauxlib.h"
#include "lualib.h"

#define MOST_STEPS      (2000000)                                                   // Of what is typed

uint8_t P8Peek(uint32_t a) { return p8RAM[MEMMap(a)]; }
void P8Poke(uint32_t a,uint8_t d) { p8RAM[MEMMap(a)] = d; }

// *******************************************************************************************
//
//      Values, as text
//
// *******************************************************************************************

static int _Add(char *to,int size,int at,const char *text) {
    while (*text != '\0' && at < size - 1) to[at++] = *text++;
    to[at] = '\0';
    return at;
}

static int _Number(char *to,int size,int at,lua_State *L,int i) {
    char text[32];
    const FIX v = lua_tonumber(L,i).bits();
    if ((v & 0xFFFF) == 0) snprintf(text,sizeof(text),"%d",(int)(v >> 16));
    else {
        snprintf(text,sizeof(text),"%.4f",v / 65536.0);
        for (char *p = text + strlen(text) - 1;*p == '0';p--) *p = '\0';
    }
    return _Add(to,size,at,text);
}

static int _Value(lua_State *L,int i,char *to,int size,int at,bool isInside) {
    if (i < 0) i = lua_gettop(L) + 1 + i;
    char text[48];
    switch(lua_type(L,i)) {
        case LUA_TNIL: return _Add(to,size,at,"nil");
        case LUA_TBOOLEAN: return _Add(to,size,at,lua_toboolean(L,i) ? "true" : "false");
        case LUA_TNUMBER: return _Number(to,size,at,L,i);
        case LUA_TSTRING: {
            size_t n;
            const char *s = lua_tolstring(L,i,&n);
            at = _Add(to,size,at,"\"");
            for (size_t j = 0;j < n && at < size - 2;j++) to[at++] = (s[j] >= 32 && s[j] < 127) ? s[j] : '?';
            to[at] = '\0';
            return _Add(to,size,at,"\"");
        }
        case LUA_TTABLE: {
            if (isInside) return _Add(to,size,at,"{..}");
            at = _Add(to,size,at,"{");
            int count = 0;
            if (!lua_checkstack(L,4)) return at;
            for (int n = 1;at < size - 8;n++,count++) {                             // The list first,
                lua_rawgeti(L,i,n);
                const bool isEnd = lua_isnil(L,-1);
                if (!isEnd) { if (count) at = _Add(to,size,at,","); at = _Value(L,-1,to,size,at,true); }
                lua_pop(L,1);
                if (isEnd) break;
            }
            lua_pushnil(L);
            while (at < size - 8 && lua_next(L,i)) {                                // then what has a name
                if (lua_type(L,-2) == LUA_TSTRING) {
                    if (count++) at = _Add(to,size,at,",");
                    at = _Add(to,size,at,lua_tostring(L,-2));at = _Add(to,size,at,"=");
                    at = _Value(L,-1,to,size,at,true);
                }
                lua_pop(L,1);
                if (at >= size - 8) lua_pop(L,1);
            }
            return _Add(to,size,at,"}");
        }
        case LUA_TTHREAD: snprintf(text,sizeof(text),"coroutine (%s)",(lua_status((lua_State *)lua_topointer(L,i)) == LUA_YIELD) ? "waiting" : "not waiting");return _Add(to,size,at,text);
        case LUA_TFUNCTION: {
            lua_Debug ar;
            lua_pushvalue(L,i);
            lua_getinfo(L,">S",&ar);
            if (ar.what[0] == 'C') return _Add(to,size,at,"function");
            snprintf(text,sizeof(text),"function, line %d",ar.linedefined);
            return _Add(to,size,at,text);
        }
    }
    return _Add(to,size,at,"?");
}

// *******************************************************************************************
//
//      Where it is
//
// *******************************************************************************************

static bool _Level(lua_State *L,int level,lua_Debug *ar) {                          // Only Lua's are counted
    for (int i = 0;lua_getstack(L,i,ar);i++) {
        lua_getinfo(L,"nSl",ar);
        if (ar->what[0] != 'C' && level-- == 0) return true;
    }
    return false;
}

int P8GetLevels(void) {
    lua_State *L = RUNCurrent();
    lua_Debug ar;
    int n = 0;
    if (L != NULL) while (_Level(L,n,&ar)) n++;
    return n;
}

int P8GetLevel(int level,char *name,int size) {
    lua_State *L = RUNCurrent();
    lua_Debug ar;
    if (L == NULL || !_Level(L,level,&ar)) { snprintf(name,size,"nothing");return 0; }
    if (ar.name != NULL) { snprintf(name,size,"%s",ar.name);return ar.currentline; }
    snprintf(name,size,"%s",(ar.what[0] == 'm') ? "the main program" : "a function");
    if (ar.what[0] == 'm') return ar.currentline;
    lua_pushglobaltable(L);lua_getinfo(L,"f",&ar);                                  // Called by us : what global has it
    lua_pushnil(L);
    while (lua_next(L,-3)) {
        if (lua_rawequal(L,-1,-3) && lua_type(L,-2) == LUA_TSTRING) { snprintf(name,size,"%s",lua_tostring(L,-2));lua_pop(L,2);break; }
        lua_pop(L,1);
    }
    lua_pop(L,2);
    return ar.currentline;
}

bool P8GetLocal(int level,int n,char *name,int nameSize,char *value,int size) {
    lua_State *L = RUNCurrent();
    lua_Debug ar;
    if (L == NULL || !lua_checkstack(L,20) || !_Level(L,level,&ar)) return false;
    for (int i = 1;;i++) {
        const char *s = lua_getlocal(L,&ar,i);
        if (s == NULL) break;
        if (s[0] != '(' && n-- == 0) { snprintf(name,nameSize,"%s",s);_Value(L,-1,value,size,0,false);lua_pop(L,1);return true; }
        lua_pop(L,1);
    }
    lua_getinfo(L,"f",&ar);
    for (int i = 1;;i++) {                                                          // Then those of the functions around it
        const char *s = lua_getupvalue(L,-1,i);
        if (s == NULL) break;
        if (strcmp(s,"_ENV") != 0 && n-- == 0) { snprintf(name,nameSize,"%s",s);_Value(L,-1,value,size,0,false);lua_pop(L,2);return true; }
        lua_pop(L,1);
    }
    lua_pop(L,1);
    return false;
}

#define MOST_GLOBALS    (512)
static int _Compare(const void *a,const void *b) { return strcmp(*(const char *const *)a,*(const char *const *)b); }

bool P8GetGlobal(int n,char *name,int nameSize,char *value,int size) {
    static const char *names[MOST_GLOBALS];                                         // They are kept from the first to the last, as nothing runs
    static int count = 0;
    lua_State *L = RUNCurrent();
    if (L == NULL || n < 0 || !lua_checkstack(L,20)) return false;
    if (n == 0) {
        count = 0;
        lua_pushglobaltable(L);lua_pushnil(L);
        while (lua_next(L,-2)) {
            const char *s = (lua_type(L,-2) == LUA_TSTRING) ? lua_tostring(L,-2) : NULL;
            if (s != NULL && (uint8_t)s[0] < 0x80 && !lua_isfunction(L,-1) && count < MOST_GLOBALS) names[count++] = s;
            lua_pop(L,1);
        }
        lua_pop(L,1);
        qsort(names,count,sizeof(names[0]),_Compare);
    }
    if (n >= count) return false;
    snprintf(name,nameSize,"%s",names[n]);
    lua_pushglobaltable(L);lua_pushstring(L,names[n]);lua_rawget(L,-2);
    _Value(L,-1,value,size,0,false);
    lua_pop(L,2);
    return true;
}

// *******************************************************************************************
//
//      The program, and commands typed in the middle of it
//
// *******************************************************************************************

int P8GetLineCount(void) {
    int n = 1;
    for (size_t i = 0;i < p8Cart.codeSize;i++) if (p8Cart.code[i] == '\n') n++;
    return (p8Cart.code == NULL) ? 0 : n;
}

int P8GetSource(int line,char *to,int size) {
    static int atLine = 1;                                                          // Where the last was : they are asked for in order
    static size_t at = 0;
    static const char *of = NULL;
    int n = 0;
    to[0] = '\0';
    if (p8Cart.code == NULL || line < 1) return 0;
    const char *code = (const char *)p8Cart.code;
    if (of != code || line < atLine || at > p8Cart.codeSize) { of = code;atLine = 1;at = 0; }
    for (;atLine < line && at < p8Cart.codeSize;at++) if (code[at] == '\n') atLine++;
    if (atLine != line) return 0;
    for (size_t i = at;i < p8Cart.codeSize && code[i] != '\n' && n < size - 1;i++) {
        const uint8_t c = code[i];
        if (c == '\t') { to[n++] = ' ';if (n < size - 1) to[n++] = ' '; }
        else if (c != '\r') to[n++] = (c >= 32 && c < 127) ? c : '?';
    }
    to[n] = '\0';
    return n;
}

static void _TooLong(lua_State *L,lua_Debug *) { luaL_error(L,"that takes too long"); }

bool P8Evaluate(const char *text,char *result,int size) {
    lua_State *L = RUNCurrent();
    result[0] = '\0';
    if (L == NULL || !lua_checkstack(L,40)) { snprintf(result,size,"Nothing is running");return false; }
    const int top = lua_gettop(L);
    char *code = (char *)malloc(strlen(text) + 8);
    if (code == NULL) return false;
    sprintf(code,"return %s",text);
    int error = luaL_loadbuffer(L,code,strlen(code),"=typed");
    if (error) { lua_settop(L,top);error = luaL_loadbuffer(L,text,strlen(text),"=typed"); }
    free(code);
    if (!error) {
        lua_newtable(L);                                                            // What it sees : the locals, and then the globals
        lua_Debug ar;
        if (_Level(L,0,&ar)) {
            lua_getinfo(L,"f",&ar);
            for (int i = 1;;i++) {
                const char *s = lua_getupvalue(L,-1,i);
                if (s == NULL) break;
                if (strcmp(s,"_ENV") != 0 && s[0] != '\0') lua_setfield(L,-3,s); else lua_pop(L,1);
            }
            lua_pop(L,1);
            for (int i = 1;;i++) {
                const char *s = lua_getlocal(L,&ar,i);
                if (s == NULL) break;
                if (s[0] != '(') lua_setfield(L,-2,s); else lua_pop(L,1);
            }
        }
        lua_newtable(L);
        lua_pushglobaltable(L);lua_setfield(L,-2,"__index");
        lua_pushglobaltable(L);lua_setfield(L,-2,"__newindex");
        lua_setmetatable(L,-2);
        lua_setupvalue(L,-2,1);
        const uint32_t cost = p8Cost;
        lua_sethook(L,_TooLong,LUA_MASKCOUNT,MOST_STEPS);
        error = lua_pcall(L,0,LUA_MULTRET,0);
        RUNHook(true);
        p8Cost = cost;
    }
    if (error) snprintf(result,size,"%s",lua_tostring(L,-1) ? lua_tostring(L,-1) : "It can't be done");
    else for (int i = top + 1,at = 0;i <= lua_gettop(L);i++) { if (i > top + 1) at = _Add(result,size,at,"  ");at = _Value(L,i,result,size,at,false); }
    lua_settop(L,top);
    return !error;
}
