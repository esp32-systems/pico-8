# components/lua

`src` and `include` are z8lua : Lua 5.2, with 16.16 fixed point numbers, and `+=`, `!=`, `if (x) y` and the rest of PICO-8's Lua. What was changed here :

- The table of sines is made when it starts.
- `tonum` and its kind follow the manual.
- A coroutine gets the hook of what started it, and gives back its count. Without that the debugger can't stop in one, and its time isn't counted.

`debugger` is the screen that Scroll Lock shows. All that it knows comes from `p8_debug.cpp`.
