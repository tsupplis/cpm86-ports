# Sources here are linked into each program that uses them and built there.
CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze
PROGRAMS = crctest.cmd nametest.cmd testsave.cmd

test: $(PROGRAMS)
	python3 test.py
	python3 test-save.py

crctest.cmd: crctest.o crc32.o
	$(CC) -target=cpm86 -o $@ $^

util.lib: ../util/util.lib
	ln -sf $< $@

nametest.cmd: nametest.o filename.o stored.o util.lib
	$(CC) -target=cpm86 -o $@ $^

testsave.cmd: testsave.o fstemp.o filename.o util.lib
	$(CC) -target=cpm86 -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

crc32.o: crc32.asm
	$(CC) -c -o $@ $<

crctest.o: crc32.h
nametest.o filename.o fstemp.o testsave.o: filename.h
fstemp.o testsave.o: fstemp.h
nametest.o stored.o: stored.h
testsave.o: fsave.h
filename.o: util.h

clean:
	rm -f *.o $(PROGRAMS) util.lib

.PHONY: test clean
