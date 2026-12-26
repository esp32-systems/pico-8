# Using it

It runs PICO-8's cartridges : 128 x 128 pixels in 16 colours, four channels of sound, and Lua.

## On a PC

```
make -C source/pico_8 emulator
build/pico_8 -load software/dodge.p8
```

It needs a C and C++ compiler, CMake and SDL3. `build/pico_8 --help` lists the options.

| | |
| --- | --- |
| `-start <file>` | A cartridge on the storage |
| `-load <file>` | The same, from anywhere on the PC |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-debug` | Start in the debugger |
| `-type <text>` | Type this, for a cartridge that uses the keyboard |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Starting a cartridge

Print Screen, then "Start a cartridge". A letter goes to the next name that starts with it. ESC closes the list.

The last one chosen starts by itself the next time, unless the menu says not to.

## The keys

| | Player 1 | Player 2 |
| --- | --- | --- |
| Moving | The arrow keys | S F E D |
| O | Z, C or N | Left Shift or Tab |
| X | X, V or M | A or Q |

Gamepads work too, for up to 8 players. The menu swaps their O and X.

| | |
| --- | --- |
| Return, P | The menu, unless the cartridge wants them |
| Print Screen | The menu |
| Scroll Lock | The debugger |
| Ctrl-Escape | Restart the cartridge |

A cartridge that asks for the keyboard and mouse gets them.

## The menu

Arrow keys move and change, and RETURN chooses. The cartridge stops while it is open. What you choose is kept in `pico_8.cfg`, which is in `/pico_8` on the board.

"Its own" are what the cartridge adds to the menu, with `menuitem()`.

What cartridges save, with `cartdata()`, is in `/pico_8/saves` on the board, and `saves` on the PC's storage.

## The debugger

Scroll Lock stops the cartridge where it is. If a cartridge fails, it says why, and Scroll Lock then shows where, with its variables as they were.

It has the program, the function's local variables, who called it, and the global variables or memory.

| | |
| --- | --- |
| F5, ESC, Scroll Lock | Run |
| F7 | Step to the next line, into what it calls |
| F8 | Step over what it calls |
| F6 | Run until this function ends |
| F9 | A breakpoint at the chosen line, or take it away |
| F2 | Run to the chosen line |
| F4 | Look at the caller, and its variables |
| F3 | The global variables, or memory. Typing 4 digits goes to an address |
| F1 | Restart the cartridge |
| TAB | The cartridge's picture |
| Arrow keys, Page Up, Page Down | Choose a line |

## From a script

`python3 source/scripts/control.py -h` lists what it does. `-r` is the PC's, started with `-control`, and without it the board's. For example :

```
control.py -r break 42
control.py -r where
control.py -r lua "lives"
control.py -r lua "lives=9"
control.py -r step
```

`lua` with a stopped cartridge uses the variables of the function it is in.
