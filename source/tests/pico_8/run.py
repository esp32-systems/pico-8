# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check the Lua, memory, drawing, printing, sound, files, saving, the speed and the debugger.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py      It needs nothing else. Each test is a cartridge, made here. In it "is(name,a,b)" says that a should be b,
#                           with printh(), which goes to the log.
#
# *******************************************************************************************
# *******************************************************************************************

import os,socket,struct,subprocess,sys,tempfile,time,zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"../../../build/pico_8")
CONTROL = os.path.join(HERE,"../../scripts/control.py")
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<52} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why))

HEAD = "pico-8 cartridge // http://www.pico-8.com\nversion 41\n__lua__\n"
IS = 'function is(n,a,b) printh("@"..n.."|"..(a==b and "ok" or "WRONG").."|"..tostr(a).." not "..tostr(b)) end\n'

def Cart(work,name,code,more = ""):
    with open(os.path.join(work,name),"w",encoding = "utf-8") as f: f.write(HEAD + IS + code + "\n" + more)

def Run(work,name,frames = 10,*options):
    shot,sound = os.path.join(work,"shot"),os.path.join(work,"sound")
    r = subprocess.run([PROGRAM,"-storage",work,"-headless","-speed","0","-frames",str(frames),"-start","/" + name,"-screenshot",shot,"-samples",sound,*options],
                       capture_output = True,text = True,errors = "replace",timeout = 60)
    data = open(shot,"rb").read()
    raw = open(sound,"rb").read()
    return r.stdout,data[data.index(b"255\n") + 4:],struct.unpack("<{0}h".format(len(raw) // 2),raw)

def Said(out): return [ l[1:].split("|",2) for l in out.split("\n") if l.startswith("@") ]

def Checks(work,title,code,frames = 10,more = "",expected = None,*options):       # A cartridge that checks itself
    Cart(work,"t.p8",code,more)
    out = Run(work,"t.p8",frames,*options)[0]
    said = Said(out)
    bad = [ s for s in said if s[1] != "ok" ]
    count = code.count("is(") if expected is None else expected
    Check("{0} ({1})".format(title,count),not bad and len(said) == count,str(bad[:3]) if bad else "{0} of {1} ran : {2}".format(len(said),count,out[-200:]))

def Hertz(sound,start,count):
    s = sound[start:start + count]
    middle = (max(s) + min(s)) / 2
    ups = [ i for i in range(1,len(s)) if s[i - 1] < middle <= s[i] ]
    return 22050 * (len(ups) - 1) / (ups[-1] - ups[0]) if len(ups) > 1 else 0

# *******************************************************************************************
#
#                                        The cartridges
#
# *******************************************************************************************

LUA = r'''
is("wraps",32767+1,-32768) is("fraction",0x0.0001*2,0x0.0002) is("divide",1\3,0) is("mod",-5%3,1) is("over 0",1/0,0x7fff.ffff)
is("sin",sin(0.25),-1) is("cos",cos(0.5),-1) is("atan2",atan2(1,-1),0.125) is("sqrt",sqrt(16),4)
is("shl",1<<4,16) is("shr",-1>>1,-0.5) is("lshr",-1>>>16,0x0.ffff) is("rotl",rotl(0x1234.5678,8),0x3456.7812) is("xor",5^^3,6)
is("short if",(function() local r=0 if (true) r=1 return r end)(),1)
x=5 x+=2 x*=3 x\=2 is("assign",x,10) is("not equal",1!=2,true)
is("tostr",tostr(1.5),"1.5") is("tostr hex",tostr(17,true),"0x0011.0000") is("tostr nil",tostr(nil),"[nil]") is("tonum",tonum("0x10"),16) is("tonum bad",tonum("x"),nil)
is("flr",flr(-1.5),-2) is("ceil",ceil(1.2),2) is("mid",mid(5,1,3),3) is("sgn",sgn(0),1) is("abs",abs(-3),3) is("max",max(2,7),7)
is("chr",chr(65,66),"AB") is("ord",ord("abc",2),98) is("sub",sub("hello",2,3),"el") is("sub 1",sub("hello",-2),"lo") is("index",("abc")[2],"b") is("join","a".. 1,"a1")
s=split("1,2,x") is("split",s[1]+s[2],3) is("split 2",s[3],"x")
is("rnd",rnd(5)<5,true) srand(7) a=rnd() srand(7) is("srand",rnd(),a) is("peek @",@0x5f25,peek(0x5f25)) is("peek %",%0x5f3c,peek2(0x5f3c))
'''

TABLES = r'''
t={} add(t,5) add(t,6) add(t,7) add(t,4,1) is("add",#t,4) is("first",t[1],4) del(t,6) is("del",#t,3) is("deli",deli(t,1),4) is("count",count(t),2) is("count 1",count(t,7),1)
n=0 for v in all(t) do n+=v end is("all",n,12) n=0 foreach(t,function(v) n+=v end) is("foreach",n,12)
u={1,2,3,4,5,6} for v in all(u) do if (v%2==0) del(u,v) end is("del in all",#u,3)
n=0 for k,v in pairs({a=1,b=2}) do n+=v end is("pairs",n,3) for k in pairs(nil) do n=99 end is("pairs nil",n,3)
c=cocreate(function(a) local b=yield(a+1) yield(b*2) end) ok,v=coresume(c,1) is("yield",v,2) ok,v=coresume(c,10) is("resume",v,20) coresume(c) is("dead",costatus(c),"dead")
m=setmetatable({},{__index=function(t,k) return k.."!" end,__add=function(a,b) return 9 end}) is("index",m.x,"x!") is("meta add",m+1,9)
is("pack",select("#",unpack({1,2,3})),3) p=pack(1,nil,3) is("pack n",p.n,3)
'''

MEMORY = r'''
poke(0x4300,1,2,3) is("poke",peek(0x4302),3) poke2(0x4310,-2) is("poke2",peek2(0x4310),-2) poke4(0x4320,1.25) is("poke4",$0x4320,1.25)
memset(0x4400,7,16) is("memset",@0x440f,7) is("not past",@0x4410,0) memcpy(0x4401,0x4300,3) is("memcpy",@0x4402,2)
sset(3,4,9) is("sset",sget(3,4),9) is("sset in memory",@(4*64+1),0x90) mset(5,6,77) is("mset",mget(5,6),77) is("map in memory",@(0x2000+6*128+5),77) mset(5,40,8) is("shared",@(0x1000+8*128+5),8)
fset(3,2,true) is("fset",fget(3),4) is("fget",fget(3,2),true) is("cart",sget(0,0),7) sset(0,0,1) reload() is("reload",sget(0,0),7) is("reload map",mget(5,6),0)
poke(0x5f55,0) pset(0,0,12) poke(0x5f55,0x60) is("screen moved",sget(0,0),12)
dset(1,5) is("dset",dget(1),5)
'''

DRAW = r'''
function n(c) local k=0 for i=0,16383 do if (pget(i%128,i\128)==c) k+=1 end return k end
cls() pset(3,4,8) is("pset",pget(3,4),8) is("one",n(8),1) cls() rectfill(10,10,19,14,7) is("rectfill",n(7),50) cls() rect(10,10,19,14,7) is("rect",n(7),26)
cls() line(0,0,127,127,7) is("line",n(7),128) cls() line(0,5,9,5,7) line(9,14) is("line on",n(7),19) cls() circfill(64,64,10,7) a=n(7) is("circfill",a==349,true)
cls() circ(64,64,0,7) is("circ 0",n(7),1) cls() circ(64,64,1,7) is("circ 1",n(7),4) cls() oval(10,10,20,14,7) is("oval edge",pget(15,10),7) is("oval in",pget(15,12),0) is("oval out",pget(10,10),0)
cls() rrectfill(10,10,10,10,0,7) is("rrectfill",n(7),100) rrectfill(30,10,10,10,3,8) is("round",pget(30,10),0)
cls() camera(10,0) pset(10,0,7) is("camera",@0x6000,7) camera() clip(0,0,4,4) rectfill(0,0,9,9,8) is("clip",n(8),16) clip()
cls() fillp(0b0101101001011010) rectfill(0,0,3,3,0x18) is("fillp",n(1),8) fillp(0b0101101001011010.1) cls() rectfill(0,0,3,3,7) is("fillp hides",n(7),8) fillp()
cls() pal(7,9) pset(0,0,7) is("pal",pget(0,0),9) pal() spr(1,20,20) is("spr",pget(21,20),0) is("spr 1",pget(20,20),8) cls() spr(1,20,20,1,1,true) is("flipped",pget(27,20),8)
cls() palt(8,true) spr(1,0,0) is("palt",n(8),0) palt() sspr(8,0,1,1,0,0,16,16) is("sspr",n(8),256)
cls() mset(0,0,1) map(0,0,8,8,1,1) is("map",pget(8,8),8) cls() tline(0,0,7,0,0,0) is("tline",pget(0,0),8) is("tline 1",pget(1,0),0)
cls() poke(0x5f5e,0x11) rectfill(0,0,0,0,3) poke(0x5f5e,0xff) is("planes",pget(0,0),1)
'''
SPRITES = "__gfx__\n" + "7" + "0" * 7 + "8" + "0" * 119 + "\n"

PRINT = r'''
cls() is("width",print("hello",0,0,7),20) is("h",pget(0,0),7) is("gap",pget(3,0),0) print("next") is("cursor",peek(0x5f27),12)
cls() print("a",0,0,7) print("\^wa",0,20,7) is("wide",pget(1,20),7) is("ends",print("\^w\^ta",0,40),8)
cls() print("\#8 ",10,10,7) is("solid",pget(10,10),8) print("\f9a",0,30) is("ink",pget(0,30),9) is("icon",print("▒",0,0),8) is("colour",@0x5f25,9)
cls() print("\*5a",0,0,7) is("times",pget(16,0),7) is("after",pget(20,0),0)
cls() for i=1,30 do print(i) end is("scrolls",peek(0x5f27),122)
'''

def Main():
    with tempfile.TemporaryDirectory() as work:
        Checks(work,"Lua",LUA)
        Checks(work,"Tables and coroutines",TABLES)
        Checks(work,"Memory",MEMORY,more = SPRITES)
        Checks(work,"Drawing",DRAW,more = SPRITES,frames = 60)
        Checks(work,"Printing",PRINT)
        Time(work);Sound(work);Files(work);Saving(work);Keys(work);Control(work)
    print("{0} wrong".format(wrong))
    return 1 if wrong else 0

# *******************************************************************************************
#
#                                       The rest of it
#
# *******************************************************************************************

def Time(work):
    Checks(work,"30 a second",'n=0 function _update() n+=1 if (n==60) is("t",t(),2) is("rate",stat(7),30) end',130)
    Checks(work,"60 a second",'n=0 function _update60() n+=1 if (n==60) is("t",t(),1) is("rate",stat(7),60) end',70)
    Checks(work,"Too much for a frame : fewer pictures, the same time",
           'n=0 d=0 function _update() n+=1 end function _draw() d+=1 for j=1,8 do for i=1,25000 do end end if (d==20) is("updates",n>=38 and n<=42,true) is("load",stat(1)>1,true) end',200)
    Checks(work,"A loop of its own, with flip()",'for i=1,30 do cls(i) flip() end is("t",t()<=1,true) is("done",1,1)',90)
    Checks(work,"btn, held : btnp repeats",'n=0 k=0 poke(0x5f5c,2,2) function _update() n+=1 is("no button",btnp(4),false) if (n==3) stop() end',30,expected = 3)

def Sound(work):
    note = lambda key,instrument,volume,effect: "{0:02x}{1:x}{2:x}{3:x}".format(key,instrument,volume,effect)
    def SFX(notes,speed,loop = "0000",filters = "00"): return filters + "{0:02x}".format(speed) + loop + "".join(notes) + "0" * 5 * (32 - len(notes)) + "\n"
    data = "__sfx__\n" + SFX([ note(33,3,5,0),note(45,3,5,0) ],16) + SFX([ note(33,3,5,0) ] * 4,8,"0004")
    Cart(work,"s.p8","sfx(0) function _update() end",data)
    sound = Run(work,"s.p8",60)[2]
    a,b = Hertz(sound,1500,1200),Hertz(sound,4500,1200)
    Check("Two notes : 440Hz and 880Hz",abs(a - 440) < 8 and abs(b - 880) < 15,"{0:.0f} {1:.0f}".format(a,b))
    Check("It ends after them",max(map(abs,sound[8000:])) < 200,str(max(sound[8000:])))
    Cart(work,"s.p8","sfx(1) n=0 function _update() n+=1 if (n==30) sfx(-1)  end",data)
    sound = Run(work,"s.p8",120)[2]
    Check("A loop goes on, until it is stopped",max(sound[18000:21000]) > 1000 and max(map(abs,sound[26000:])) < 200)
    Cart(work,"s.p8","music(0) n=0 function _update() n+=1 if (n==3) is('music',stat(54),0)\n if (n==20) is('next',stat(54),1)\n end",
         "__sfx__\n" + SFX([ note(33,3,5,0) ] * 32,2) + SFX([ note(45,3,5,0) ] * 32,2) + "__music__\n01 00424344\n02 01424344\n")
    out,_,sound = Run(work,"s.p8",140)
    Check("Music : one pattern, then the next",[ s[1] for s in Said(out) ] == [ "ok","ok" ] and abs(Hertz(sound,3000,3000) - 440) < 8 and abs(Hertz(sound,16000,3000) - 880) < 15,out[-100:])
    Cart(work,"s.p8",'print("\\as9v7i3a2") function _update() end')
    sound = Run(work,"s.p8",30)[2]
    Check("A note in what is printed",max(sound) > 1000,str(max(sound)))

def PNG(rows):                                                                          # 160 x 205, 8 bits each of red, green, blue and alpha
    def Chunk(kind,data): return struct.pack(">I",len(data)) + kind + data + struct.pack(">I",zlib.crc32(kind + data))
    return b"\x89PNG\r\n\x1a\n" + Chunk(b"IHDR",struct.pack(">IIBBBBB",160,205,8,6,0,0,0)) + Chunk(b"IDAT",zlib.compress(b"".join(b"\0" + r for r in rows))) + Chunk(b"IEND",b"")

def Files(work):
    code = (IS + 'is("in it",1,1) is("sprites",sget(1,0),5)').encode()
    rom = bytearray(0x8000)
    rom[0] = 0x50;rom[0x4300:0x4300 + len(code)] = code
    open(os.path.join(work,"r.p8.rom"),"wb").write(rom)
    Check("A .p8.rom",[ s[1] for s in Said(Run(work,"r.p8.rom")[0]) ] == [ "ok","ok" ])
    rom += bytes(160 * 205 - len(rom))
    rows = [ b"".join(bytes([ 0x40 | (d >> 4 & 3),0x80 | (d >> 2 & 3),0xC0 | (d & 3),0xFC | (d >> 6) ]) for d in rom[y * 160:y * 160 + 160]) for y in range(205) ]
    open(os.path.join(work,"r.p8.png"),"wb").write(PNG(rows))
    Check("A .p8.png",[ s[1] for s in Said(Run(work,"r.p8.png")[0]) ] == [ "ok","ok" ])
    open(os.path.join(work,"more.lua"),"w").write("function more() return 42 end")
    Cart(work,"two.p8","function tab0() return 1 end\n-->8\nfunction tab1() return 2 end")
    Checks(work,"#include","#include more.lua\n#include two.p8:1\nis('lua',more(),42) is('tab',tab1(),2) is('not the other',tab0,nil)")
    Cart(work,"two.p8","is('parameter',stat(6),'hello')")
    Checks(work,"load() another, with a parameter","load('two','','hello')",expected = 1)
    Checks(work,"reload() from another",'reload(0,0,0x2000,"three.p8") is("sprite",sget(0,0),0)') if os.path.exists(os.path.join(work,"three.p8")) else None
    open(os.path.join(work,"bad.p8"),"wb").write(b"\x89PNG\r\n\x1a\n" + bytes(100))
    r = subprocess.run([PROGRAM,"-storage",work,"-headless","-frames","5","-load",os.path.join(work,"bad.p8")],capture_output = True)
    Check("A damaged one is refused",r.returncode == 1,str(r.returncode))

def Saving(work):
    Checks(work,"cartdata() : nothing the first time",'is("new",cartdata("pico_8_test"),false) is("none",dget(3),0) dset(3,12.5) function _update() end',60)
    Check("It is in /saves",os.path.exists(os.path.join(work,"saves/pico_8_test.dat")))
    Checks(work,"and there the next time",'is("old",cartdata("pico_8_test"),true) is("kept",dget(3),12.5)')

def Keys(work):
    Checks(work,"The keyboard",'s="" poke(0x5f2d,1) function _update() while (stat(30)) s..=stat(31) if (#s==3) is("typed",s,"hi\\r") s="" end',60,"",1,"-type","hi\\n")

def Control(work):
    with socket.socket() as s: s.bind(("localhost",0));port = s.getsockname()[1]
    Cart(work,"d.p8","y=0\nfunction _update()\n y+=1\n if (btn(4)) held=true\n double(y)\nend\nfunction double(n)\n local q=n*2\n return q\nend\nfunction _draw() cls(2) end")
    p = subprocess.Popen([PROGRAM,"-storage",work,"-headless","-start","/d.p8","-control",str(port)],stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL)
    def Do(*words):
        r = subprocess.run([sys.executable,CONTROL,"--port","tcp:localhost:{0}".format(port),*words],capture_output = True,text = True,timeout = 30)
        time.sleep(0.1)
        return (r.stdout + r.stderr).strip()
    try:
        time.sleep(1)
        line = 10                                                                       # "double" is on the 8th line, after the test's own first
        Do("buttons","0","o=20")
        Check("A button, held by control.py",Do("lua","held") == "true",Do("lua","held"))
        Do("break",str(line - 1))
        Check("A breakpoint",Do("where") == "stopped : line 9, in double",Do("where"))
        a,b = Do("lua","n"),Do("lua","y")
        Check("A local, and a global",a == b and int(a) > 10,a + " " + b)
        Do("step")
        Check("A step",Do("where") == "stopped : line 10, in double",Do("where"))
        Check("What it has worked out",Do("lua","q==n*2") == "true")
        Do("unbreak","9");Do("out")
        Check("Out of it",Do("where").startswith("stopped : line 7, in _update"),Do("where"))
        Do("lua","y=1000");Do("go")
        time.sleep(0.2)
        Check("A variable changed, and it goes on",Do("where").startswith("running") and int(Do("lua","y")) > 1000,Do("where") + Do("lua","y"))
        Do("lua","double=nil")
        time.sleep(0.2)
        Check("An error says where","line 6, in _update" in Do("where") and "attempt to call global 'double'" in Do("where"),Do("where"))
        Do("reset")
        Check("Started again",Do("where").startswith("running"))
        shot = os.path.join(work,"s.png")
        Do("key","scroll");Do("shot",shot)
        Check("The debugger's screen",os.path.getsize(shot) > 3000)
        Do("key","scroll");Do("key","print");Do("shot",shot)
        Check("The menu",os.path.getsize(shot) > 3000)
    finally:
        p.terminate();p.wait()

sys.exit(Main())
