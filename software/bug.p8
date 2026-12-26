pico-8 cartridge // http://www.pico-8.com
version 41
__lua__
-- something to try the debugger on
-- by paul robson and claude.ai. mit licence
--
-- it fails after five seconds. press scroll lock
-- then to see where, and what t and name were. f4
-- looks at what called it.

function _init()
 box={x=20,y=60,dx=1}
 names={"red","green","blue"}
end

function move(b)
 b.x+=b.dx
 if (b.x<0 or b.x>118) b.dx=-b.dx
end

function longest(t)
 local most=0
 for i=1,#names+t do
  local name=names[i]
  most=max(most,#name)
 end
 return most
end

function _update()
 move(box)
 size=longest(t()>5 and 1 or 0)
end

function _draw()
 cls(1)
 rectfill(box.x,box.y,box.x+8,box.y+8,8)
 print("the longest has "..size,20,30,7)
 print("it fails in "..max(0,5-flr(t())),20,40,6)
end
