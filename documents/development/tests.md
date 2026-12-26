# The tests

`python3 source/tests/pico_8/run.py` needs `build/pico_8`, and nothing else. It runs on the PC, and GitHub runs it too. It makes cartridges that check themselves, and it checks :

- Lua : its numbers, shorthand, tables, coroutines and strings.
- Memory, and the parts of it that can be moved or are shared.
- Drawing and printing, by counting pixels.
- 30 and 60 updates a second, and that a cartridge with too much to do draws less and still keeps its time.
- The pitch of notes, loops, and music.
- The three kinds of cartridge, `#include`, `load()`, and a damaged file.
- Saving, and typing.
- The debugger, through `control.py` : a breakpoint, variables, stepping, changing one, and an error.
