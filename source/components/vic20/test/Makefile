# make test
B = ../../../../build
test:
	mkdir -p $(B)
	gcc -O2 -Wall -Wextra -Wno-unused-parameter -DRUNTIME $(addprefix -I../../,vic20/include cpu6502/include) $(addprefix -I../../../shared/,systems/common/include systems/storage/include systems/roms/include parts/6522/include) -I../../include -o $(B)/vic20_test vic20_test.c ../src/vic20_sound.c ../src/vic20_tape.c ../src/cbmtape.c -lm
	$(B)/vic20_test
