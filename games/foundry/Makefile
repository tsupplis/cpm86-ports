CC = aztec43_acc
HOSTCC ?= cc
ASM86 = cpm86_asm86
GENCMD = cpm86_gencmd
EMU2 ?= emu2
CFLAGS = -target=cpm86 -squeeze

all: foundry.cmd

foundry.cmd: fdplay.o fdvideo.o fdadapt.o foundry.o fdtick.o util.lib
	$(CC) -target=cpm86 -o $@ $^

fdplay.o: fdplay.c foundry.h fdvideo.h conio.h
	$(CC) $(CFLAGS) -I. -c -o $@ $<

fdvideo.o: fdvideo.c fdvideo.h foundry.h gfx.h util.h
	$(CC) $(CFLAGS) -I. -c -o $@ $<

foundry.o: foundry.h

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

%.o: %.asm
	$(CC) $(CFLAGS) -c -o $@ $<

tetris.cmd: tetris.h86
	$(GENCMD) $< 8080

tetris.h86: tetris.a86
	$(ASM86) $<

test: foundry.cmd
	@check=$$(mktemp); trap 'rm -f "$$check"' EXIT; \
	    $(HOSTCC) -std=c89 -Wall -Wextra -Werror -o "$$check" fdtest.c foundry.c && "$$check"
	python3 fdtest.py "$(EMU2)"

clean:
	rm -f foundry.cmd fdplay.o fdvideo.o fdadapt.o foundry.o fdtick.o tetris.cmd tetris.h86 tetris.lst tetris.sym

.DELETE_ON_ERROR:
.PHONY: all test clean
