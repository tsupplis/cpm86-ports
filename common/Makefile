# Sources here are linked into each program that uses them and built there.
CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze

test: crctest.cmd
	python3 test.py

crctest.cmd: crctest.o crc32.o
	$(CC) -target=cpm86 -o $@ $^

crctest.o: crctest.c crc32.h
	$(CC) $(CFLAGS) -c -o $@ $<

crc32.o: crc32.asm
	$(CC) -c -o $@ $<

clean:
	rm -f crctest.o crc32.o crctest.cmd

.PHONY: test clean
