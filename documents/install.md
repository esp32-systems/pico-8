# Installing PICO-8

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. It needs no ROMs.

## Installing it on the board

You need the file `pico_8-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `pico_8-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 pico_8-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 pico_8-board.bin
   ```

When it has finished, the board restarts and runs the emulator.

If you build it yourself, the file is `source/pico_8/build/board/p4/firmware.factory.bin`.

### Adding cartridges

Put the board's SD card in your PC, and copy your cartridges onto it, into any folder. Put the card back in the board and restart it. `usage.md` says how to start something.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\pico_8`. Keep `pico_8.exe` and `SDL3.dll` together.
2. Double-click `pico_8.exe`. It shows a ring of coloured dots, until a cartridge is started.

### Starting a cartridge

Press Print Screen to open the menu, choose "Start a cartridge", then `software`, and then one of them. Your own can be copied into the same folder as `pico_8.exe`. `usage.md` has more.
