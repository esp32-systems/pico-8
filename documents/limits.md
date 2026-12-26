# What it doesn't do

## What it hasn't got

- Anything to write cartridges with. The editors, the command line and `export` are PICO-8's own.
- Lexaloffle's site, inside it (`splore`, and `load("#name")`). Copy cartridges to the storage.
- `extcmd()`, but for restarting, and serial lines, but for playing samples.

## What differs

- **Time is counted roughly.** PICO-8 says exactly how long each command takes. Here Lua's instructions are counted as it does, and drawing is only estimated, so `stat(1)` is near, and not the same.
- **On the board, a cartridge that needs all of PICO-8's time runs with fewer pictures a second.** The game keeps its speed. `validation.md` has what was measured.
- The sound is our own, worked out from the manual. The notes are right, and the tone is near.
- It takes any size of program. PICO-8 stops at 8192 tokens.
