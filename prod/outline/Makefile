CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -Osize -squeeze
OBJS = outline.o tree.o change.o files.o fsave.o fstemp.o filename.o crc32.o screen.o editor.o keys.o paint.o

all: outline.cmd

outline.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

crc32.o: crc32.asm
	$(CC) -c -o $@ $<

outline.o tree.o change.o files.o screen.o: tree.h
outline.o change.o: change.h
outline.o files.o: files.h
files.o fsave.o: fsave.h
files.o fsave.o fstemp.o filename.o: filename.h
files.o fsave.o fstemp.o: fstemp.h
fsave.o: crc32.h
outline.o screen.o: screen.h
outline.o editor.o: editor.h
screen.o editor.o paint.o: paint.h
outline.o screen.o editor.o keys.o: keys.h
editor.o keys.o paint.o: conio.h
paint.o: colors.h
keys.o filename.o: util.h

test: outline.cmd
	python3 test.py

clean:
	rm -f $(OBJS) outline.cmd

.PHONY: all clean test
