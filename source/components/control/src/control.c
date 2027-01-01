// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the machine from the PC, over the serial link.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK PICO8CONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      PEEK <address> <n>          OK <data> : up to 4096 bytes, as the cartridge sees them
//      POKE <address> <data>
//      LUA <text>                  OK <text> : what this Lua is, or an error. (Locals can be seen)
//      BREAK [<line> <on>]         Stop at the next line ; or set (1) or take off (0) a breakpoint
//      STEP <n>                    Go on : 0 run, 1 a line, 2 over what it calls, 3 until the function ends
//      WHERE                       OK <state> <stopped> <line> <function> <message> : 0 none, 1 running, 2 ended, 3 an error
//      RESET                       Start the cartridge again
//      TYPE <text>                 Type it, for one that uses the keyboard
//      BUTTONS <player> <bits>     Hold them : 1 left, 2 right, 4 up, 8 down, 10 O, 20 X
//      START [<name>]              OK <name> : what is in, or start one that is on the storage
//      PAUSE, RESUME               Stop and start it
//      RUN <frames>                Run that many frames, then pause
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      NETWORK [<in>]              OK <state> <address> : 0 off, 1 broken, 2 no cable, 3 no address,
//                                  4 ready. <in> 0 pretends that the cable is out, 1 in
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <cycles> <us busy> <frames> <drawn> <free memory> <us in a frame>
//      SOUND                       OK <data> : the last 10ms played, 16 bit samples, left, right
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "p8_module.h"
#ifdef CPU_DEBUGGER
#include "lua_debugger.h"
#endif
#include "network_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static void (*holdButtons)(int player,uint8_t bits);                                // The application's
static void (*typeText)(const char *text);
void CTLSetInput(void (*hold)(int player,uint8_t bits),void (*type)(const char *text)) { holdButtons = hold;typeText = type; }
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[4];
static int argumentCount;

#define CTL_OWN_CTLSetWaiting
#define CTL_OWN_IsForFiles
#define CTL_NO_IsForFiles
static char startName[FS_MAXFILENAMESIZE+1];
static bool startWanted = false;
#include "control_shared.h"

// *******************************************************************************************
//
//                                      The machine's commands
//
// *******************************************************************************************

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = P8Peek(address + i);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) P8Poke(address + i,data[i]);
    _Reply("OK");
}

static void _Buttons(void) {
    uint32_t n,bits;
    if (!_Number(1,&n) || !_Number(2,&bits) || n > 7 || bits > 0x3F) { _Error("arguments",0);return; }
    holdButtons(n,bits);
    _Reply("OK");
}

const char *CTLStartWanted(void) { const bool was = startWanted;startWanted = false;return was ? startName : NULL; }

static void _Start(void) {
    if (argumentCount == 1) { _Reply("OK ");_AddHex((const uint8_t *)FILWhere(),strlen(FILWhere()));return; }
    if (!_Name(1,startName)) { _Error("name",0);return; }
    startWanted = true;_Reply("OK");
}

static bool _Text(int n) {
    const int count = _Bytes(n,data,MAX_DATA - 1);
    if (count < 0) { _Error("arguments",0);return false; }
    data[count] = '\0';
    return true;
}

static void _Type(void) { if (_Text(1)) { typeText((char *)data);_Reply("OK"); } }

static void _Lua(void) {
    static char result[1024];
    if (!_Text(1)) return;
    const bool ok = P8Evaluate((char *)data,result,sizeof(result));
    _Reply(ok ? "OK " : "OK !");_AddHex((const uint8_t *)result,strlen(result));
}

static void _Break(void) {
    uint32_t line,on;
    if (argumentCount == 1) P8Break();
    else if (_Number(1,&line) && _Number(2,&on)) P8SetBreakpoint(line,on != 0);
    else { _Error("arguments",0);return; }
    _Reply("OK");
}

static void _Step(void) {
    uint32_t kind;
    if (!_Number(1,&kind) || kind > P8_OUT) { _Error("arguments",0);return; }
    if (!P8IsStopped()) { _Error("it isn't stopped",0);return; }
    DBGGo(kind);
    _Reply("OK");
}

static void _Where(void) {
    char name[64];
    const int line = P8GetLevel(0,name,sizeof(name));
    _Reply("OK");_AddText(" %X",P8GetState());_AddText(" %X",P8IsStopped());_AddText(" %X ",line);
    _AddHex((const uint8_t *)name,strlen(name));strcat(reply," ");
    _AddHex((const uint8_t *)P8GetMessage(),strlen(P8GetMessage()));
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > MCH_MAX_SPEED) { _Error("arguments",0);return; }
        MCHSetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",MCHGetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    MCHRunFrames(frames);
    _Reply("OK");
}

static void _Reset(void) { P8Restart();_Reply("OK"); }

static void _Statistics(void) {
    const MCHSTATISTICS *s = MCHGetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)P8GetInstructions(),(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory(),MCH_FRAME_US);
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < 4) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK PICO8CONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",MCHIsPaused());_AddText(" %X",MCHFramesLeft());_AddText(" %X",MCHGetStatistics()->frames); }
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"BUTTONS") == 0) _Buttons();
    else if (strcmp(word,"LUA") == 0) _Lua();
    else if (strcmp(word,"BREAK") == 0) _Break();
    else if (strcmp(word,"STEP") == 0) _Step();
    else if (strcmp(word,"WHERE") == 0) _Where();
    else if (strcmp(word,"START") == 0) _Start();
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"PAUSE") == 0) { MCHPause(true);_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { MCHPause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (_SharedCommand(word)) { }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
