# Changes

## 29th December 2026 : version 1.2

- **On the SD card, everything is in `/pico-8`.** It was `/pico_8`. Move yours, or it won't find them.
- **The menu's lists start in `/pico-8`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.1

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `buttons` is `joy`, and players are numbered from 1, `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.

## 26th December 2026 : version 1.0

- **The first version.** It runs `.p8`, `.p8.png` and `.p8.rom` cartridges, with sound, saving, the mouse and keyboard, and up to 8 players. It has a menu, and a debugger for the cartridge's Lua.
