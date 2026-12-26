# What was tried

On the PC, 26th December 2026, unless it says otherwise. Nobody has listened to it.

## Against VICE 3.11

| | |
| --- | --- |
| The picture : 14 tests that change the VIC in the middle of lines, PAL and NTSC | Every pixel is the same |
| The voices' notes | Within 0.3% |
| How loud they are | The same but for one number, the volume |

## The 6502

| | |
| --- | --- |
| 186,544 tests of each opcode | None wrong |

## Programs

From a collection, each was started by a script, which looked for a blank screen or an error.

| | Tried | Run | |
| --- | --- | --- | --- |
| Cartridges | 249 | 218 | Most of the rest are one piece of several, on its own |
| Disks | 110 | 89 | Some of the rest only wait for an answer |
| Programs | 1407 | 1099 | Many of the rest are the second part of something, or wait for an answer |

Pictures of about 150 of them, and 56 tapes, were looked at. These are some that work :

Radar Rat Race, Omega Race, Gorf, Matrix, Laser Zone, Traxx, Ms. Pac-Man, Centipede, Moon Patrol, Battlezone, Lode Runner, Buck Rogers, Punchy and Minitron.

## On the board

At full speed, 50 frames a second, or 60 for NTSC.

| | Core 0 |
| --- | --- |
| BASIC (version 1.1) | 22% |
| Radar Rat Race | 20% |
| Matrix | 22% |
| Omega Race | 28% |
| Punchy, loading from tape | 26% |
| Minitron, with the 1541 | 73% |

## Version 1.1

Two programs saved to a new tape were loaded again, by the PC, PAL and NTSC, and one by the board. A tape made by either is read by the other, and by version 1.0. 76 programs end with the same picture as in version 1.0.

## Version 1.2

On the PC, 26th December 2026. Astroblitz's NTSC and PAL versions were run in VICE 3.11 and here, for 6, 20 and 33 seconds of the VIC-20's time : the line of text that moves was in the same place, or within a letter or two. VICE's lines along the top are what its memory starts with. Twister loads from its tape and asks how many columns, as in VICE. The tests in `source/components/vic20/test` have nothing wrong.
