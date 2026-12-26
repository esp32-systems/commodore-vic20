# components/vic20 : the VIC-20

`vic20_machine.c` has the memory, the two VIAs' wires and the frame. All 64K is one array, and `canWrite` has which 1K pieces are RAM. The ROMs and a cartridge are copied into it at a reset.

## The picture : `vic20_vic.c`

Nothing is worked out until it has to be : when a register is written, and at the end of a line. Then `VICRunTo` does each cycle up to that, as the VIC would. A register that is written counts from the next cycle. Memory that is changed while a line is drawn is seen as it is when that is worked out.

`_Characters` does whole characters at once, while nothing changes. It halves the time.

The lines go in a queue to core 1, which makes them pixels (`vic20_video.c`). Only lines that have changed are queued : a checksum of each is kept, in memory on the chip.

An NTSC VIC's line counter isn't in step with where its lines begin : it changes 37 cycles before.

## The sound : `vic20_sound.c`

Each write goes in a queue, with its time, to core 1, which is 40ms behind. Each voice is an 8 bit ring that shifts. The three that sound square have the top bit put back in upside down, and the noise has another ring to say when.

A write that changes nothing isn't queued. If the queue is full, core 0 waits, and **has to say what time it is** : core 1 plays only up to that, and it isn't told until the end of the frame. A game that writes the volume all the time stopped the board for that reason.

## Tapes : `vic20_tape.c`

A `.tap` is lengths of pulses, and VIA 2's CA1 is given each one's edge. So any loader works.

What is saved comes out of VIA 2's PB3, one of the keyboard's lines too. `TAPWrite()` times its rises, and records when 64 in a row are as far apart as a tape's. So looking at the keys doesn't record. The file is closed when the motor stops, and opened again.

## Starting a file : `vic20_program.c`

It chooses the memory from the name or the address, restarts, waits until BASIC wants a key, and types. A program is put in memory itself, with each line's link worked out as `LOAD` does : many files have them wrong. It must also set where the program ends, and the last drive used.

`vic20_run.c` keeps it in time, and in step with the display.
