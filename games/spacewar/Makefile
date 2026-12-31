CC=aztec43_acc
HOSTCC?=cc
EMU2?=emu2
CFLAGS=-target=cpm86 -I. -squeeze
OBJS=swmain.o swview.o swstars.o swsky.o swshape.o swscreen.o swctl.o \
	swclock.o spacewar.o swsine.o keys.o host.o

all: spacewar.cmd

spacewar.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $(OBJS) util.lib

swmain.o: spacewar.h swclock.h swctl.h swscreen.h swstars.h swview.h host.h keys.h
swview.o: swview.h swscreen.h swshape.h spacewar.h
swstars.o: swstars.h swsky.h swscreen.h
swsky.o: swsky.h
swshape.o: swshape.h
swscreen.o: swscreen.h host.h gfx.h conio.h
swctl.o: swctl.h spacewar.h keys.h
swclock.o: swclock.h host.h
spacewar.o swsine.o: spacewar.h
keys.o: keys.h host.h conio.h
host.o: host.h util.h
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

HOSTFLAGS=-std=c89 -Wall -Wextra -Werror

test: spacewar.cmd
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) swtest.c spacewar.c swsine.c -lm -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. swshptst.c swshape.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. swctltst.c swctl.c -o "$$testbin"; \
	"$$testbin"
	python3 swtest.py "$(EMU2)"

clean:
	$(RM) $(OBJS) spacewar.cmd

.DELETE_ON_ERROR:
.PHONY: all clean test
