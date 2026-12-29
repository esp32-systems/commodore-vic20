# Installing the VIC-20 emulator

The emulator runs on the Olimex ESP32-P4-PC board, or on a Windows or Linux PC. It needs the VIC-20's ROMs, which aren't included: `roms.md` says which.

## Installing it on the board

You need the file `vic20-board.bin`. You copy it to the board over USB with a program called esptool.

1. Go to https://github.com/espressif/esptool/releases and download the file for your computer. Its name includes `windows`, `linux` or `macos`.
2. Unpack it into a folder, and copy `vic20-board.bin` into the folder that contains the esptool program.
3. Plug a USB cable into your PC and the board's USB-C socket.
4. Open a terminal in that folder. On Windows, open the folder in Explorer, type `cmd` in the address bar and press Enter.
5. On Windows, type:

   ```
   esptool.exe write-flash 0 vic20-board.bin
   ```

   On Linux or a Mac, type:

   ```
   ./esptool write-flash 0 vic20-board.bin
   ```

When it has finished, the board restarts and runs the emulator.

If you build it yourself, the file is `source/vic20/build/board/p4/firmware.factory.bin`.

### Adding the ROMs

Put the board's SD card in your PC. Create a folder on it called `systems`, inside that one called `roms`, and inside that one called `commodore-vic20`. Copy the ROM files into the `commodore-vic20` folder, then put the card back in the board and restart it.

If one is missing, the screen says which, and the emulator starts when it is there.

### If it doesn't work

**esptool can't find the board.** Check that the cable is in the USB-C socket, and that it isn't a cable that only charges. If it still fails, tell esptool which port to use, by putting `--port COM3` (or whichever it is) before `write-flash`. On Windows, Device Manager shows this under "Ports".

**Linux says "Permission denied".** Type the command below, then log out and log in again:

```
sudo usermod -aG dialout $USER
```

**The port is busy.** Close any other program that is using the board, such as a serial terminal.

## Installing it on Windows

There is nothing to install: the emulator runs from its own folder.

1. Unpack the Windows download into a folder, such as `C:\vic20`. Keep `vic20.exe` and `SDL3.dll` together.
2. In that folder, create a folder called `roms`, and inside that a folder called `commodore-vic20`.
3. Copy the ROM files into it.
4. Double-click `vic20.exe`. BASIC appears in a few seconds.

If the window names a ROM instead, that file is missing or has the wrong name. Check it against `roms.md`.

### Starting a game

Copy the game into the same folder as `vic20.exe`. Press Print Screen to open the menu, choose "Start a file", and choose the game. `usage.md` has more.
