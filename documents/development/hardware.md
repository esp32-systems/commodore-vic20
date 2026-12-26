# The hardware

What the emulator needs to know. All of it was read in VICE 3.11, or measured with it.

## Timing

| | PAL (6561) | NTSC (6560) |
| --- | --- | --- |
| The clock | 1,108,405Hz | 1,022,727Hz |
| A line | 71 cycles | 65 |
| A frame | 312 lines | 261 |
| Frames a second | 50.04 | 60.28 |

The 6502 and the VIC take turns, so nothing slows the CPU. A cycle is four pixels.

## Memory

| | |
| --- | --- |
| `$0000` | 1K |
| `$0400` | 3K, if added (block 0) |
| `$1000` | 4K. With no memory added, or 3K, the screen is `$1E00` and BASIC `$1001` or `$0401` |
| `$2000` `$4000` `$6000` | 8K each, if added (blocks 1 to 3). Then the screen is `$1000` and BASIC `$1201` |
| `$8000` | The characters |
| `$9000` | The VIC, to `$900F`. `$9110` is VIA 1, `$9120` VIA 2 |
| `$9400` | 1K of 4 bits, the colours. `$9400` or `$9600` is used, as the screen's bit 9 says |
| `$A000` | 8K : a cartridge, or RAM (block 5). `A0CBM` at `$A004` starts it |
| `$C000` `$E000` | BASIC and the KERNAL |

The VIC sees only `$8000-$9FFF` and `$0000-$1FFF`, as its own `$0000` and `$2000`.

## The VIC

| | |
| --- | --- |
| `$9000` | Where the picture begins across, in cycles. Bit 7 : interlace, on NTSC |
| `$9001` | Down, in pairs of lines |
| `$9002` | Columns. Bit 7 is the screen's bit 9 |
| `$9003` | Rows, times 2. Bit 0 : characters of 16 lines. Bit 7 is the line's lowest bit |
| `$9004` | The line, divided by 2 |
| `$9005` | Where the screen and characters are |
| `$9006` `$9007` | The light pen |
| `$9008` `$9009` | The paddles |
| `$900A` to `$900D` | The voices : low, middle, high and noise. Bit 7 is on |
| `$900E` | The volume, and the high half is the fourth colour |
| `$900F` | The background, bit 3 is "not reversed", and the border |

A write counts from the cycle after it. A colour with bit 3 makes that character multicolour : half the pixels, and four colours.

An NTSC VIC's line counter changes 37 cycles before the line does.

## The sound

Each voice is a ring of 8 bits, moved on every 16, 8, 4 or 2 cycles times 127 less its register's low 7 bits (or 128, if that is 0). It takes 16 moves for one wave, as the bit goes back in upside down.

## The VIAs

| | |
| --- | --- |
| VIA 1 | It interrupts by NMI. CA1 is RESTORE and CA2 the tape's motor |
| Its port A | 0 and 1 : the serial clock and data, in. 2 to 5 : the joystick's up, down, left and fire. 6 : a button on the tape is down. 7 : ATN, out, upside down |
| VIA 2 | It interrupts by IRQ. CA1 is the tape's data. CA2 and CB2 are the serial clock and data, out, upside down |
| Its ports | The keyboard : B chooses columns, and A is read. B's bit 7 is also the joystick's right |

## Tapes

A `.tap` has a header of 20 bytes : `C64-TAPE-RAW`, the version, the machine, 50Hz or 60Hz, and the size. Then a byte for each pulse, in 8 cycles. In version 1 a 0 is followed by three bytes that have its length in cycles.
