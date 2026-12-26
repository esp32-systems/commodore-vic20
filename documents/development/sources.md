# Sources

| Source | |
| --- | --- |
| VICE 3.11 (`/aux/builds/svn-mirror/vice`) | What the VIC does in each cycle, and how its sound works. Read, and run to compare with. None of it is used |
| The KERNAL and BASIC, disassembled | How to start a program |

`hardware.md` has what they said.

## Code from the owner's other projects

Everything but `vic20` is from `commodore-128`, with small changes : the names, how fast the 1541's computer goes, and which KERNAL routines `drives` catches.

`vic20` is new. `vic20_run.c`, `vic20_keyboard.c` and `vic20_program.c` started from the C128's.

## Code by others

| | |
| --- | --- |
| `cpu6502` (`m65_execute.h`, `m65_state.c`), `vic20_keyboard.c` | Partly from xemu, by LGB, by way of `commodore-128`. **GPL v2 or later**, so the whole program is GPL |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | From the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is GPL version 3** (`LICENSE`), with the parts by others in `NOTICE`.
