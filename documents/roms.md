# The ROMs

They aren't included, as they are copyright.

**Put them in `/systems/roms/commodore-vic20` on the SD card.** On a PC that is `roms/commodore-vic20`, in the directory that the program is in, or `build/roms/commodore-vic20` if you built it yourself.

It starts without the two that are "only" for something.

| File | Size | | SHA-256 |
| --- | --- | --- | --- |
| `basic-901486-01.bin` | 8192 | BASIC | `8be2d882e0eeb1c6923a43660236ea69d43ca8a3bd0613b1b6c910601584fbed` |
| `kernal.901486-07.bin` | 8192 | The KERNAL, PAL | `ff6d1416b91a71f5240a5bb8adc9fdc1b955374c48322ca47b3e436334f168fb` |
| `kernal.901486-06.bin` | 8192 | The KERNAL, NTSC. Only for 60Hz, which has the PAL one without it | `8fc94bd895f488ac0ae1a52abdc32988cd63c777770b89a9d415513098535cc2` |
| `chargen-901460-03.bin` | 4096 | The characters | `bda280726cfe069ca70ef5e2f2d95a29f69d3950c859a12e6979464963fcf502` |
| `dos1541-325302-01+901229-05.bin` | 16384 | The 1541's. Only for a real drive 8 : without it, disks still work, but not games with their own loaders | `d1d45afb46fd4e2b48d93ca367b889d75654a3b7acf73044e51f6d880c09369e` |

They can be read from the chips of a real VIC-20 and 1541. C64 Forever, sold by Cloanto, https://www.c64forever.com/, says that it emulates the VIC-20 and has its ROMs. It hasn't been tried here, so its files may have other names. `sha256sum <file>` shows if one is the same.
