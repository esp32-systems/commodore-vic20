# Changes

## 1st January 2027 : version 1.6

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.
- **Closing the menu with Escape doesn't stop a BASIC program.** The VIC-20 saw the key too, as RUN/STOP.
- **It starts without the NTSC KERNAL or the 1541's ROM**, which are only for some things. It waited for them for ever.
- **"Memory added" is yours again after a game** : what each game was given was kept as if you had set it. The same file started again keeps what the menu has, so a game that needs more can be given it.
- **"Start a file" takes every kind of cartridge's file**, such as `.bin`.
- The menu's list of cartridges or tapes doesn't close the emulator after `-cart` or `-tape` with no `/`, nor does `-memory` with nothing after it.
- A program that goes at `$2000` or above has memory there.
- **16K cartridges in one file for `$2000` and `$A000` start** : Centipede, Dig Dug, Donkey Kong and Dancing Bear. The second half went to `$4000`.
- **`[8k]` or `[16k]` in a file's name gives it just that much.** It was 24K for either, and Strategic Advance won't start with more than 16K. `[use memory-settings block 1,5]` gives it block 5 too.
- `+` is on both of the keys that only keyboards such as British ones have.
- `-tape` says if it can't be used, and so does `-load` with a tape, which it ran as a program.

## 1st January 2027 : version 1.5

- **On the SD card, everything but the ROMs is in `/software/commodore-vic20`**, which was `/commodore-vic20`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/commodore-vic20`.
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.4

- **On the SD card, the ROMs go in `/systems/roms/commodore-vic20`**, which were in `/roms`. **Everything else is in `/commodore-vic20`**, which was `/vic20`. Move yours, or it won't find them.
- **A program with a tape loader of its own finds its waves the right way up** after the quick LOAD that brought it in. For about half of tapes they were upside down, so what it measured was the end of one wave and the start of the next.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/commodore-vic20`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.3

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- The mouse's right button is the right one. It was the middle one.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.

## 26th December 2026 : version 1.2

- **A game whose file name has `(NTSC)` or `(PAL)` in it gets that machine**, and the next one the one that was set. Astroblitz's NTSC cartridge was slow, and in the corner of the picture, on a PAL machine. It is in VICE too.
- **Twister's tape loads** : PLAY comes up for a second at the end of a tape, which its loader waits for.
- `-memory` works with `-start` and `-load`.
- **The board's green LED flashes while something loads.**
- **The VIA's timer 1 doesn't go off again after a one shot** if free running is turned on later, until the timer is written. The Oric's ROM showed it.
- **LOAD from the 1541 is quick** : the drive finds the file and opens it, and the rest is copied from the D64 in no time. "The 1541 loads" in the menu, and `-slowdrive`, make it a real one's speed.
- **Everything can run flat out while the 1541 is used** ("Quick, flat out"), for games with their own loaders.
- **LOAD from a tape takes seconds**, as the KERNAL is given its blocks straight from the `.tap`. For games with loaders of their own, everything goes flat out while the tape turns. "Tapes load" in the menu has "Real" too. With PLAY down and nothing loading, the tape turns at its own speed.
- **`control.py tape <file>` puts the tape in** : it took every name for a number, and did nothing.
- **What the menu types waits until RETURN is let go.** Held a moment too long, it came after each letter.
- **"Load and run the tape" in the menu** runs the one that is in, and only asks for one if there is none.
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 26th December 2026 : version 1.1

- **Version 1.1.**
- Programs can be saved on a tape, and empty tapes made from the menu.
- Interlace : an NTSC frame is half a line longer.
- Lines that have not changed are not queued on the board.

## 26th December 2026 : version 1.0

- **Version 1.0 is released.**

## 25th and 26th December 2026 : the first version

| | |
| --- | --- |
| 26th December 2026 | Begun, and it works |
