// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      p8_files.c
//      Purpose :   Cartridges on the storage, and what they save
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A cartridge is a .p8, .p8.png or .p8.rom. A line "#include <file>" in a .p8 is replaced by that file, or by another
//      cartridge's program. What cartdata() keeps is 256 bytes for each name, in SAVES. PICO-8's own directories aren't touched.
//

#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <time.h>
#include "storage_module.h"
#include "keyboard_module.h"
#include "p8_module.h"

#ifdef RUNTIME
#define HOME            ""
#else
#define HOME            "/software/pico-8"
#endif
#define SAVES           HOME "/saves"
#define MOST_FILE       (4 * 1024 * 1024)
#define MOST_CODE       (1024 * 1024)
#define BLOCK           (32 * 1024)

static char where[FS_MAXFILENAMESIZE+1] = "";                                       // The one that is in
static char last[FS_MAXFILENAMESIZE+1] = "";                                        // Whose directory load() and #include look in

const char *FILWhere(void) { return where; }

bool FILIsCart(const char *name) {
    const char *type = strrchr(name,'.');
    if (type == NULL) return false;
    if (strcasecmp(type,".p8") == 0) return true;
    return type - name >= 3 && strncasecmp(type - 3,".p8",3) == 0 && (strcasecmp(type,".png") == 0 || strcasecmp(type,".rom") == 0);
}

static uint8_t *_ReadFile(const char *name,int *size) {                             // With a zero after it. NULL if it can't be
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return NULL;
    const int32_t total = FSSize(h);
    uint8_t *data = (total < 0 || total > MOST_FILE) ? NULL : malloc(total + 1);
    int32_t at = 0;
    while (data != NULL && at < total) {
        const int32_t got = FSRead(h,data + at,(total - at > BLOCK) ? BLOCK : total - at);
        if (got <= 0) break;
        at += got;
        STGLoading();
    }
    FSClose(h);
    if (data != NULL && at != total) { free(data);return NULL; }
    if (data != NULL) data[total] = '\0';
    *size = total;
    return data;
}

static uint8_t *_ReadBeside(const char *name,char *found,int *size) {               // From the cartridge's own directory, and perhaps without .p8
    static const char *types[] = { "",".p8",".p8.png" };
    const char *slash = strrchr(last,'/');
    const int directory = (name[0] == '/' || slash == NULL) ? 0 : (int)(slash - last) + 1;
    for (int i = 0;i < 3;i++) {
        if (directory + strlen(name) + 8 > FS_MAXFILENAMESIZE) return NULL;
        snprintf(found,FS_MAXFILENAMESIZE+1,"%.*s%s%s",directory,last,name,types[i]);
        uint8_t *data = _ReadFile(found,size);
        if (data != NULL) return data;
    }
    return NULL;
}

// *******************************************************************************************
//
//      #include
//
// *******************************************************************************************

static const uint8_t *_Tab(const uint8_t *code,int *size,int tab) {                 // Tabs are divided by a line of "-->8"
    const uint8_t *end = code + *size,*start = code;
    for (const uint8_t *p = code;p < end;) {
        const uint8_t *next = memchr(p,'\n',end - p);
        next = (next == NULL) ? end : next + 1;
        if (next - p >= 4 && memcmp(p,"-->8",4) == 0) { if (tab-- == 0) { *size = (int)(p - start);return start; } start = next; }
        p = next;
    }
    *size = (tab == 0) ? (int)(end - start) : 0;
    return start;
}

static bool _Include(P8CART *cart) {
    const char *code = (const char *)cart->code;
    if (code == NULL || strstr(code,"#include") == NULL) return true;
    char *out = malloc(MOST_CODE);
    size_t at = 0;
    if (out == NULL) return false;
    for (const char *p = code,*end = code + cart->codeSize;p < end;) {
        const char *next = memchr(p,'\n',end - p),*s = p;
        next = (next == NULL) ? end : next + 1;
        while (*s == ' ' || *s == '\t') s++;
        if (strncmp(s,"#include",8) == 0 && (s[8] == ' ' || s[8] == '\t')) {
            char name[FS_MAXFILENAMESIZE+1],found[FS_MAXFILENAMESIZE+1];
            int n = 0,size = 0,tab = -1;
            for (s += 8;*s == ' ' || *s == '\t';s++) {}
            while (s < next && *s != '\r' && *s != '\n' && n < FS_MAXFILENAMESIZE) name[n++] = *s++;
            while (n > 0 && name[n - 1] == ' ') n--;
            name[n] = '\0';
            char *colon = strrchr(name,':');
            if (colon != NULL) { *colon = '\0';tab = atoi(colon + 1); }
            uint8_t *file = _ReadBeside(name,found,&size);
            if (file == NULL) { LOG("There is no %s to include",name);free(out);return false; }
            P8CART *other = NULL;
            const uint8_t *text = file;
            uint8_t *made = NULL;
            if (FILIsCart(found)) {
                other = P8NewCart();
                if (other != NULL && P8LoadCart(other,file,size)) { text = (const uint8_t *)other->code;size = (int)other->codeSize; } else size = 0;
            }
            else { made = malloc(size + 1);if (made != NULL) { size = (int)P8FromUTF8((const char *)file,size,(char *)made);text = made; } }
            if (tab >= 0) text = _Tab(text,&size,tab);
            if (at + size + 2 < MOST_CODE) { memcpy(out + at,text,size);at += size;out[at++] = '\n'; }
            free(made);free(file);P8DeleteCart(other);
        } else if (at + (next - p) < MOST_CODE) { memcpy(out + at,p,next - p);at += next - p; }
        p = next;
    }
    out[at] = '\0';
    free(cart->code);
    cart->code = realloc(out,at + 1);cart->codeSize = at;
    return cart->code != NULL;
}

// *******************************************************************************************
//
//      What the machine asks for
//
// *******************************************************************************************

static bool _LoadCart(const char *name,P8CART *cart) {
    char found[FS_MAXFILENAMESIZE+1];
    int size = 0;
    uint8_t *data = _ReadBeside(name,found,&size);
    if (data == NULL) return false;
    const bool ok = P8LoadCart(cart,data,size);
    free(data);
    if (!ok) return false;
    return _Include(cart);
}

static bool _Saved(const char *id,uint8_t *data,bool writes) {
    char name[FS_MAXFILENAMESIZE+1];
    snprintf(name,sizeof(name),"%s/%s.dat",SAVES,id);
    if (!STGIsAvailable()) return false;
    if (writes) { if (HOME[0]) FSCreateDirectory("/software"),FSCreateDirectory(HOME); FSCreateDirectory(SAVES); }
    const int32_t h = FSOpenMode(name,writes ? FSMODE_WRITE | FSMODE_CREATE : FSMODE_READ);
    if (h < 0) return false;
    const bool ok = (writes ? FSWrite(h,data,256) : FSRead(h,data,256)) == 256;
    FSClose(h);
    return ok;
}

static void _Log(const char *text) { LOG("%s",text); }
static bool _IsKeyDown(int code) { return code >= 0 && code < 256 && KBDIsUSBKeyDown(code); }

static void _Clock(int *six,bool isLocal) {
    const time_t now = time(NULL);
    const struct tm *t = isLocal ? localtime(&now) : gmtime(&now);
    if (t == NULL) return;
    six[0] = t->tm_year + 1900;six[1] = t->tm_mon + 1;six[2] = t->tm_mday;six[3] = t->tm_hour;six[4] = t->tm_min;six[5] = t->tm_sec;
}

void FILInitialise(void) { p8Host = (P8HOST){ _LoadCart,_Saved,_Log,_IsKeyDown,_Clock }; }

bool FILStartData(const char *name,const uint8_t *data,int size) {
    char was[sizeof(last)];
    P8CART *cart = P8NewCart();
    bool ok = cart != NULL && P8LoadCart(cart,data,size);
    strcpy(was,last);
    if (ok) {
        snprintf(last,sizeof(last),"%s",name);
        ok = _Include(cart);
        if (!ok) strcpy(last,was);
    }
    if (ok) { snprintf(where,sizeof(where),"%s",name);ok = P8Start(cart,""); }
    P8DeleteCart(cart);
    return ok;
}

bool FILStart(const char *name,const char *parameter) {
    int size;
    char full[FS_MAXFILENAMESIZE+1];
    snprintf(full,sizeof(full),"%s%s",(name[0] == '/') ? "" : "/",name);
    uint8_t *data = _ReadFile(full,&size);
    if (data == NULL) return false;
    const bool ok = FILStartData(full,data,size);
    free(data);
    return ok;
}

void FILStartOwn(void) {
    static const char own[] =
        "pico-8 cartridge // http://www.pico-8.com\nversion 41\n__lua__\n"
        "n=0\nfunction _update() n+=1 end\n"
        "function _draw()\ncls(1)\n"
        "for i=0,31 do local a=i/32+n/600 local z=1+sin(n/300+i/16)/3\n"
        "circfill(64+cos(a)*50*z,40+sin(a)*20*z,1+z,8+i%8) end\n"
        "print('\\^w\\^tpico-8',40,34,7)\n"
        "print('print screen is the menu.',14,84,6)\nprint('start a cartridge from there.',6,92,6)\n"
        "print('.p8  .p8.png  .p8.rom',22,106,13)\nend\n";
    FILStartData("",(const uint8_t *)own,sizeof(own) - 1);
    where[0] = '\0';
}
