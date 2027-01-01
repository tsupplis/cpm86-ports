CC=aztec43_acc
HOSTCC?=cc
EMU2?=emu2
CFLAGS=-target=cpm86 -I. -squeeze
OBJS=rbmain.o rbview.o rbctl.o rubble.o sketch.o wrap.o tube.o pace.o sine.o keys.o lever.o host.o option.o dice.o part.o

all: rubble.cmd

rubble.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $(OBJS) util.lib

rbmain.o: rubble.h rbctl.h rbview.h host.h keys.h option.h pace.h tube.h
option.o: option.h
rbview.o: rbview.h rubble.h sketch.h sine.h tube.h wrap.h gfx.h dice.h part.h
wrap.o: wrap.h gfx.h
rbctl.o: rbctl.h rubble.h keys.h lever.h
lever.o: lever.h
rubble.o: rubble.h sine.h dice.h part.h
dice.o: dice.h
part.o: part.h
rbtest.o: rubble.h
sketch.o: sketch.h
tube.o: tube.h host.h gfx.h conio.h
pace.o: pace.h host.h
sine.o: sine.h
keys.o: keys.h host.h conio.h
host.o: host.h util.h
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# The rule test again as the target computes it: 16-bit int, 32-bit long.
RULES=rubble.o sine.o dice.o part.o
rbrules.cmd: rbtest.o $(RULES)
	$(CC) -target=cpm86 -o $@ rbtest.o $(RULES)

HOSTFLAGS=-std=c89 -Wall -Wextra -Werror

test: rubble.cmd rbrules.cmd
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) -I. rbtest.c rubble.c sine.c dice.c part.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. rbctltst.c rbctl.c lever.c -o "$$testbin"; \
	"$$testbin"
	python3 rbtest.py "$(EMU2)"

clean:
	$(RM) $(OBJS) rubble.cmd rbtest.o rbrules.cmd

.DELETE_ON_ERROR:
.PHONY: all clean test
