#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to PICO-8 in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "PICO-8"
GREETING = "PICO8CONTROL"
HAS = "try sound network profile type joy"
FRAME_RATE = 60
JOYSTICK = { "left":1,"right":2,"up":4,"down":8,"o":16,"x":32 }
PLAYERS = { str(n + 1):str(n) for n in range(8) }
JOYSTICK_WORD = "BUTTONS"
START_DIRECTORY = "/software/pico-8"

ALIASES.update({ "buttons":"joy" }) # Old words for them

STATES = [ "nothing is in","running","it has ended","stopped by an error" ]

def Going(name,how,text):                                                       # step, over, out and go
    @Command(name,text,"memory")
    def Go(link,storage,words,args):
        link.Command("STEP",how)

Going("go","0","go on")
Going("step","1","go on for one line")
Going("over","2","go on for one line, over what it calls")
Going("out","3","go on until the function ends")

@Command("start [file]","what is in, or start a cartridge that is on the storage","media",words = (0,1))
def StartCommand(link,storage,words,args):
    if words: link.Command("START",Name(words[0]),timeout = 60)
    else: print(bytes.fromhex(link.Command("START")).decode("utf-8") or "nothing")

@Command("lua <text>","what this Lua is, or do it : lua score ; lua lives=9","memory",words = (1,MANY))
def LuaCommand(link,storage,words,args):
    reply = link.Command("LUA",Hex(" ".join(words).encode("latin-1")))
    text = bytes.fromhex(reply.lstrip("!")).decode("latin-1")
    if reply.startswith("!"): raise ControlError(text)
    print(text)

@Command("where","the state of the cartridge : its line, and any error","memory")
def WhereCommand(link,storage,words,args):
    state,stopped,line,name,message = (link.Command("WHERE") + "  ").split(" ")[:5]
    name,message = [ bytes.fromhex(t).decode("latin-1") for t in (name,message) ]
    print("{0} : line {1}, in {2}{3}".format("stopped" if state == "1" and stopped == "1" else STATES[int(state)],int(line,16),name," : " + message if message else ""))

@Command("break [line]","stop at the next line, or whenever it gets to this one","memory",words = (0,1))
def BreakCommand(link,storage,words,args):
    link.Command("BREAK",*[ "{0:X}".format(int(w)) for w in words ],*([ "1" ] if words else []))

@Command("unbreak <line>","not any more","memory",words = (1,1))
def UnbreakCommand(link,storage,words,args):
    link.Command("BREAK","{0:X}".format(int(words[0])),"0")
