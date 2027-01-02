CC=aztec43_acc
HOSTCC?=cc
CMDMOD=cmdmod
EMU2?=emu2
CFLAGS=-target=cpm86 -I. -squeeze
OBJS=slmain.o slplay.o slpanel.o slgfx.o slart.o sltext.o sllevels.o sluice.o \
	group.o file.o keys.o pace.o host.o option.o dice.o tube.o

all: sluice.cmd

# The levels travel in the EXTRA group of the program.
sluice.cmd: $(OBJS) util.lib sluice.lvl
	$(CC) -target=cpm86 -o slnew.cmd $(OBJS) util.lib
	$(CMDMOD) -t EXTRA -s sluice.lvl slnew.cmd 2
	mv slnew.cmd $@

slmain.o: slplay.h sllevels.h sldisp.h slscreen.h sluice.h source.h host.h keys.h \
	option.h pace.h
slplay.o: slplay.h sllevels.h sldisp.h slpanel.h sluice.h
slpanel.o: slpanel.h sldisp.h sluice.h
slgfx.o: slart.h sldisp.h slscreen.h sluice.h gfx.h host.h tube.h
slart.o: slart.h sluice.h
sltext.o: sldisp.h slscreen.h sluice.h conio.h
sllevels.o: sllevels.h sluice.h
sluice.o sltest.o: sluice.h dice.h
group.o file.o: source.h
keys.o: keys.h host.h conio.h
pace.o: pace.h host.h
host.o: host.h util.h
option.o: option.h
dice.o: dice.h
tube.o: tube.h host.h gfx.h conio.h
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# The rule test again as the target computes it.
RULES=sluice.o dice.o
slrules.cmd: sltest.o $(RULES)
	$(CC) -target=cpm86 -o $@ sltest.o $(RULES)

HOSTFLAGS=-std=c89 -Wall -Wextra -Werror -I.

test: sluice.cmd slrules.cmd
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) sltest.c sluice.c dice.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) sllvtest.c sllevels.c sluice.c dice.c file.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) slartest.c slart.c sluice.c dice.c -o "$$testbin"; \
	"$$testbin"
	python3 sltest.py "$(EMU2)"

clean:
	$(RM) $(OBJS) sluice.cmd slnew.cmd sltest.o slrules.cmd

.DELETE_ON_ERROR:
.PHONY: all clean test
