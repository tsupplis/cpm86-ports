CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -Osize -squeeze
OBJS = outline.o tree.o change.o files.o fsave.o screen.o editor.o keys.o

all: outline.cmd

outline.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

outline.o tree.o change.o files.o screen.o editor.o: tree.h
outline.o change.o: change.h
outline.o files.o: files.h
files.o fsave.o: fsave.h
outline.o screen.o editor.o: screen.h
outline.o screen.o editor.o keys.o: keys.h
screen.o editor.o keys.o: conio.h
keys.o fsave.o: util.h

test: outline.cmd
	python3 test.py

clean:
	rm -f $(OBJS) outline.cmd

.PHONY: all clean test
