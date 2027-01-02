CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -Osize -squeeze
OBJS = agenda.o calendar.o entries.o files.o fsave.o fstemp.o filename.o crc32.o screen.o editor.o keys.o paint.o clock.o

all: agenda.cmd

agenda.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^

util.lib: ../../util/util.lib
	ln -sf $< $@

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

crc32.o: crc32.asm
	$(CC) -c -o $@ $<

agenda.o calendar.o entries.o clock.o files.o screen.o: calendar.h
agenda.o entries.o files.o screen.o: entries.h
agenda.o files.o: files.h
files.o fsave.o: fsave.h
files.o fsave.o fstemp.o filename.o: filename.h
files.o fsave.o fstemp.o: fstemp.h
fsave.o: crc32.h
agenda.o screen.o: screen.h
agenda.o editor.o: editor.h
screen.o editor.o paint.o: paint.h
agenda.o screen.o editor.o keys.o: keys.h
editor.o keys.o paint.o: conio.h
paint.o: colors.h
keys.o filename.o clock.o: util.h
agenda.o clock.o: clock.h

test: agenda.cmd
	python3 -B test.py

test-pce: agenda.cmd
	python3 -B testpce.py

clean:
	rm -f $(OBJS) agenda.cmd util.lib

.PHONY: all clean test test-pce
