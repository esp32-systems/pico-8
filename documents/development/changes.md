# Changes

## Not released yet

- **Its directories on the SD card have the same name as the project** : `/pico_8` is now `/pico-8`. Rename yours, or it won't find your files.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `buttons` is `joy`, and players are numbered from 1, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.

## 26th December 2026 : version 1.0

- **The first version.** It runs `.p8`, `.p8.png` and `.p8.rom` cartridges, with sound, saving, the mouse and keyboard, and up to 8 players. It has a menu, and a debugger for the cartridge's Lua.
