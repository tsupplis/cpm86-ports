CC=aztec43_acc
CFLAGS=-target=cpm86 -I. -Ospeed -squeeze
CMDINFO=pcdev_cmdinfo
CMDMOD=pcdev_cmdmod
PDC_DIR=../../libraries/curses

OBJS=apple1.o console.o cpu.o machine.o tape.o
TEST_OBJS=cputest.o cpu.o tape.o

all: apple1.cmd

apple1.o: console.h machine.h tape.h
console.o: console.h machine.h curses.h
cputest.o: cpu.h bus.h tape.h
machine.o: machine.h bus.h cpu.h
tape.o: tape.h bus.h

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

cpu.o: cpu.asm Makefile
	$(CC) -target=cpm86 -c -o $@ $<

# The Aztec linker reads libraries by local 8.3 name.
pdcurses.lib: $(PDC_DIR)/pdcurses.lib
	ln -sf $< $@

# Runs only when the library is missing.
$(PDC_DIR)/pdcurses.lib:
	@echo "$@ is missing. Run make libraries in the repository root." >&2; exit 1

rom.bin: basic.rom wozmon.rom
	cat $^ > $@

# The EXTRA group is the 64K that the 6502 sees. It arrives with the ROMs.
# Aztec scans each archive once. PDCurses needs a second pass.
apple1.cmd: $(OBJS) pdcurses.lib rom.bin
	$(CC) -target=cpm86 -o apple1nw.cmd $(OBJS) pdcurses.lib pdcurses.lib
	$(CMDMOD) -t EXTRA -s rom.bin -n 10000 -m 10000 apple1nw.cmd 2
	mv apple1nw.cmd $@
	$(CMDINFO) $@

cputest.cmd: $(TEST_OBJS)
	$(CC) -target=cpm86 -o $@ $^
	$(CMDMOD) -t EXTRA -n 10000 -m 10000 $@ 2

test: apple1.cmd cputest.cmd
	python3 test.py

test-pce: apple1.cmd
	python3 -B testpce.py

clean:
	rm -f $(OBJS) cputest.o apple1.cmd cputest.cmd apple1nw.cmd rom.bin pdcurses.lib

.DELETE_ON_ERROR:
.PHONY: all test test-pce clean
.NOTPARALLEL:
