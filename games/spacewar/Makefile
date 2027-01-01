CC=aztec43_acc
HOSTCC?=cc
EMU2?=emu2
CFLAGS=-target=cpm86 -I. -squeeze
OBJS=swmain.o swview.o swstars.o swsky.o swshape.o swscreen.o swctl.o \
	spacewar.o sketch.o wrap.o tube.o pace.o sine.o keys.o lever.o host.o option.o dice.o part.o

all: spacewar.cmd

spacewar.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $(OBJS) util.lib

swmain.o: spacewar.h swctl.h swscreen.h swstars.h swview.h host.h keys.h option.h pace.h sine.h
option.o: option.h
swview.o: swview.h swscreen.h swshape.h spacewar.h sketch.h sine.h dice.h part.h
swstars.o: swstars.h swsky.h swscreen.h
swsky.o: swsky.h
swshape.o: swshape.h
swscreen.o: swscreen.h tube.h wrap.h gfx.h
wrap.o: wrap.h gfx.h
swctl.o: swctl.h spacewar.h keys.h lever.h sine.h
lever.o: lever.h
spacewar.o: spacewar.h sine.h dice.h part.h
dice.o: dice.h
part.o: part.h
swtest.o: spacewar.h sine.h
sketch.o: sketch.h
tube.o: tube.h host.h gfx.h conio.h
pace.o: pace.h host.h
sine.o: sine.h
keys.o: keys.h host.h conio.h
host.o: host.h util.h
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# The rule test again as the target computes it: 16-bit int, 32-bit long.
RULES=spacewar.o sine.o dice.o part.o
swrules.cmd: swtest.o $(RULES)
	$(CC) -target=cpm86 -o $@ swtest.o $(RULES) -lm

HOSTFLAGS=-std=c89 -Wall -Wextra -Werror

test: spacewar.cmd swrules.cmd
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) -I. swtest.c spacewar.c sine.c dice.c part.c -lm -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. swshptst.c swshape.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. swctltst.c swctl.c lever.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. swscrtst.c swscreen.c wrap.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. skttest.c sketch.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. levtest.c lever.c -o "$$testbin"; \
	"$$testbin"
	python3 swtest.py "$(EMU2)"

clean:
	$(RM) $(OBJS) spacewar.cmd swtest.o swrules.cmd

.DELETE_ON_ERROR:
.PHONY: all clean test
