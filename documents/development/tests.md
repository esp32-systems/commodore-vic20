# The tests

All run on the PC, and GitHub runs them too. None needs the ROMs.

| | Against | |
| --- | --- | --- |
| `python3 source/tests/vic/run.py` | What it drew when it was the same as VICE | The picture. It makes its own cartridges, KERNAL and characters. It needs `build/vic20` |
| `make -C source/components/vic20/test test` | Worked out | The sound, and tapes |
| `make -C source/components/cpu6502/test test` | Tests of each opcode | The 6502 |

`run.py --vice <xvic> <its data>` compares every pixel with VICE's again. It needs a display. If the picture is changed on purpose, do that, then `--write`.
