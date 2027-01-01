# What it doesn't do

## What it hasn't got

- The user port, so no RS-232 or modem, and no printer.
- Interlace on the display. An NTSC frame has its half a line more, but the two fields are drawn on the same lines.
- Cartridges with their own hardware, such as the Mega-Cart, Final Expansion or Vic Rabbit. Only ones that are plain memory work.
- A 1540, or CPUs in drives 9 to 11.

## What differs

- **A cartridge is ROM, always.** Some that were changed to run from an SD card's memory need it to be RAM.
- Memory that isn't there reads as its address's high byte, which is what is mostly left on the bus. A real one can differ.
- The paddles are the mouse, so are quicker than real ones.
- The disk drive and tape make no noise.
- LOAD from a tape takes seconds : the KERNAL is given its blocks at once (Punchy, 730K : 3 seconds on the board). **A game with a tape loader of its own** still takes minutes there. Everything goes flat out while the tape turns, but that is only about 4 times real speed. On the PC it takes seconds.
- LOAD from a D64 is quick. Games' own loaders are as slow as they were, or with "Quick, flat out" a little faster.
- How loud each voice is, is a curve like what was measured from a real one, and not the same.

These don't start here, and haven't been tried in VICE : Gunslinger's tape stops at `LOADING`, Clear Round's stops at `READY.` after its second part, and E.T.'s cartridge shows only a colour.

These show nothing, and are the same in VICE : Scram 20, Flipper 1.0, Submarine Commander and Arachnoid's cartridges as the files that were tried.

## On the board

It keeps to full speed. While there is a 1541, a game that looks at the joystick has to wait for it, and takes about 70% of a core, not 25%. "Fast" makes that go away.
