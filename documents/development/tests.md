# The tests

All run on the PC. GitHub runs them too, but for the one that needs the ROMs.

| | Against | |
| --- | --- | --- |
| `python3 source/tests/vic/run.py` | What it drew when it was the same as VICE | The picture. It makes its own cartridges, KERNAL and characters. It needs `build/vic20` |
| `python3 source/tests/use/run.py` | What should happen | Using it : the menu, starting files, the memory, and the settings. It needs `build/vic20`, and the ROMs in `build/roms` |
| `make -C source/components/vic20/test test` | Worked out | The sound, and tapes |
| `make -C source/shared/parts/6502/test test` | Tests of each opcode | The 6502 |

`run.py --vice <xvic> <its data>` compares every pixel with VICE's again. It needs a display. If the picture is changed on purpose, do that, then `--write`.
