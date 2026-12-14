CC=aztec43_acc
CFLAGS=-target=cpm86 -I. -Osize -squeeze
OBJS=confview.o system.o memory.o identity.o machine.o bios.o probe.o

all: confview.cmd

confview.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^

util.lib: ../../util/util.lib
	ln -sf $< $@

confview.o system.o memory.o identity.o machine.o bios.o: config.h
system.o memory.o identity.o: util.h
system.o: gfx.h

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

probe.o: probe.asm Makefile
	$(CC) -target=cpm86 -c -o $@ $<

test: all
	python3 -B test.py

test-pce: all
	python3 -B testpce.py

clean:
	$(RM) $(OBJS) confview.cmd util.lib

.DELETE_ON_ERROR:
.PHONY: all clean test test-pce
