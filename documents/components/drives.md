# components/drives and drive1541 : the disks

From `commodore-128`, whose document says more.

- `drives` catches the KERNAL's serial routines : each begins with an instruction that stops the CPU, and `DRVTrap` does its work. Drives 8 to 11 can be an image or a directory.
- `drive1541` is a whole 1541 for drive 8, with its own 6502 and the disk's real bits. It is on core 1, up to 400 cycles ahead of the VIC-20. When either looks at the serial bus, it waits for the other.

The VIC-20's joystick is on the same port as the serial bus. So a game that reads one makes core 0 wait for the 1541, though it has nothing to do with it.
