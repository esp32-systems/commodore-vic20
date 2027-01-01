# Using it

It is a Commodore VIC-20 : a 6502 at 1.1MHz, 5K of memory or more, and the VIC chip's 22 columns, 16 colours and four voices. PAL or NTSC.

## On a PC

```
make -C source/vic20 emulator
build/vic20 -start game.prg
```

It needs a C compiler, CMake and SDL3. `build/vic20 --help` lists the options.

| | |
| --- | --- |
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | A program, cartridge, tape or disk on the storage : start it |
| `-load <file>` | The same, from anywhere on the PC. A program or a cartridge |
| `-pal` `-ntsc` | 50Hz or 60Hz |
| `-memory <n>` | Memory added : 0, 3, 8, 16, 24 or 32K (24 and 3) |
| `-cart <file>` | A cartridge. Give it more than once for one in pieces |
| `-tape <file>` | A tape |
| `-8` to `-11 <what>` | What is in that drive : a D64, D71, D81 or G64, or a directory |
| `-slowdrive` | The 1541 loads as slowly as a real one |
| `-fastdrive` | Drive 8 isn't a 1541, so is faster |
| `-turbo` | The CPU as fast as there is time for |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type this once BASIC is ready. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` | Run for so long, then save the picture, or the memory |
| `-debug` | Start stopped, in the debugger |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Starting a game

Ctrl-F11 opens the menu. "Start a file" takes any of these :

| | |
| --- | --- |
| `.prg` | A program. A cartridge that was saved as one is known by where it goes |
| `.crt` `.bin` `.rom` `.20` `.40` `.60` `.a0` `.b0` | A cartridge. The last five say where it goes |
| `.tap` | A tape, to load from or save on. While it turns everything is as fast as it can be |
| `.d64` `.g64` `.d71` `.d81` | A disk. Its first program is started |

**PAL or NTSC.** If the file's name has `(NTSC)` or `(PAL)` in it, it gets that one. The next game gets what the menu has. A game for the other one runs at the wrong speed, and its picture isn't in the middle.

**Memory.** Many games want some added, and others don't work with it. If the file's name has `[8k]` in it, or 3, 16, 24, 32 or 35, that much is given. `[use memory-settings block 5]` adds the 8K at `$A000`. If not, it is worked out from where the program goes. Only the program knows if it needs more, so if a game doesn't start, change "Memory added" in the menu and start the same file again, which keeps it, or put it in the name. Any other file has what it needs worked out again. What a game was given isn't kept : the next time, BASIC has what you set in the menu.

`[sys 8192]` in the name starts it with that instead of `RUN`.

**A cartridge in pieces** is two or more files, whose names are the same but for the address, such as `[2000]` and `[A000]`. Keep them in one directory. Starting one brings in the others.

**A program in pieces** loads the rest from drive 8, which is made the directory that it is in, unless a disk's file is in the drive. Choose "(this directory)" for drive 8 then.

**50Hz or 60Hz.** A game made for one may be off the centre of the screen with the other. Some have their own keys for that.

## The emulator's own keys

| | |
| --- | --- |
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo |
| Ctrl-Escape | Restart, as if it was turned off and on |

## The debugger

| | |
| --- | --- |
| Scroll Lock | Stop, and run again |
| F5, Escape | Run |
| F7, F8 | One instruction, or over a call |
| F9 | A breakpoint at the top line, or none |
| F2 | Back to where it is |
| F1 | Restart |
| F3, then F4 and F6 | The memory is a page of the RAM, and the one before or after |
| 0-9, A-F | The code's address. With Shift, the memory's |
| Up, Down | The memory, a screenful back or on |
| Tab, held | The picture |

## The VIC-20's keys

F1 to F8 and the letters are where you expect. These are different :

| PC | VIC-20 | PC | VIC-20 |
| --- | --- | --- | --- |
| Backspace | INST/DEL | Left Alt | Commodore |
| Home | CLR/HOME | End, Escape | RUN/STOP |
| Insert | Pound | Page Down | RESTORE |
| Delete | Up arrow | `` ` `` | Left arrow |
| `[` `]` | `@` `*` | `'` `=` | `:` `=` |
| `-` | `-` | `\`, or `#` by RETURN | `+` |

**The joystick** is the numeric keypad : 8, 2, 4 and 6 move, and 0, 5 or Enter fires. A gamepad works too.

**The mouse** is the two paddles : across for one, up and down for the other, with its buttons. The menu can turn that off.

## The menu

Arrow keys move and change, and RETURN chooses. What you choose is kept in `vic20.cfg`, which is in `/software/commodore-vic20` on the board.

- **RESTORE key** presses it, for a keyboard that hasn't got a Page Down.
- **Load and run the tape** restarts, and types what the tape needs. If there isn't one in, it asks for a file. "Memory added" stays as you set it, unless the tape's name says.
- **Tapes load** : "Fast" gives LOAD what it wants at once, and is as fast as it can be for a game with its own loader. "Real" is as slow as one.
- **Player** is the tape's PLAY button. Left rewinds it.
- **Drive 8 is** a 1541, as slow as one, or "Fast". Games with their own loaders need the 1541. It is only for a D64 or G64.
- **The 1541 loads** : "Quick LOAD" is as it starts. The 1541 opens the file, and the rest comes straight from the D64. Games' own loaders are still as slow as they were : "Quick, flat out" makes everything as fast as it can be while the drive is in use, music too. "As a real one" changes nothing.
- **Display** (the board) is 50Hz or 60Hz. A PAL VIC-20 scrolls smoothly only at 50Hz, but not every monitor shows it. If you don't press RETURN when it asks, it goes back after 15 seconds.
- **CPU** : "Turbo" gives it all the time that there is. The picture and sound stay as they were. It waits while a tape or the 1541 is turning.

## Saving

`SAVE"NAME",8` saves to the disk or directory in drive 8. `SAVE"NAME"` saves to the tape, and always goes on its end. The player's button must be down, and it is unless you stopped it. "(make an empty one here)", in the menu's list of tapes, makes a new one. Rewind it to load from it.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.
