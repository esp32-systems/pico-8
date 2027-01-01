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
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | A cartridge on the storage |
| `-load <file>` | The same, from anywhere on the PC |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-debug` | Start in the debugger |
| `-type <text>` | Type this, for a cartridge that uses the keyboard |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Getting cartridges

Most are on PICO-8's own site, https://www.lexaloffle.com/pico-8.php, under "Cartridges". There is no link called "download" :

1. Open the game's own page, not the list of games.
2. By the player is "Cart #", and a number. Right-click "Cart", and save the link.
3. What you have ends in `.p8.png`. It looks like a picture of a cartridge, and it is the cartridge : the game is hidden in the picture's colours.

Don't change its size, convert it, or take a screenshot of it instead, as the game is then lost. `.p8` files work too.

Copy it anywhere on the SD card, or send it to the board with `control.py put`. The board has no browser, and no `splore`, so it can't fetch them itself.

## Starting a cartridge

Ctrl-F11, then "Start a cartridge". A letter goes to the next name that starts with it. ESC closes the list.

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
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Restart the cartridge |

A cartridge that asks for the keyboard and mouse gets them.

## The menu

Arrow keys move and change, and RETURN chooses. The cartridge stops while it is open. What you choose is kept in `pico_8.cfg`, which is in `/software/pico-8` on the board.

"Its own" are what the cartridge adds to the menu, with `menuitem()`.

What cartridges save, with `cartdata()`, is in `/software/pico-8/saves` on the board, and `saves` on the PC's storage.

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

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py start /game.p8   start a cartridge
control.py break 42         stop at that line
control.py lua "lives"      the value of a variable
control.py lua "lives=9"    and change it
control.py step             one more line
control.py shot             save the display, as shot.png
```

`lua` with a stopped cartridge uses the variables of the function it is in.

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
