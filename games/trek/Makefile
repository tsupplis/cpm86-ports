CC=aztec43_acc
LD=aztec43_acc
HOSTCC?=cc
HOSTFLAGS=-std=c99 -Wall -Wextra -Werror
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86 -lm
DOS_LDFLAGS=-target=dos1 -lm
# The game on the terminal, for both systems.
GAME=trkmain trek trkterm
# The graphics screen of the CP/M-86 build.
VIEW=trkview.o trkmsg.o board.o tube.o pace.o host.o option.o
CPM86_OBJS=$(GAME:=.o) $(VIEW)
# Objects of the DOS build have a d before their name.
DOS_OBJS=$(addprefix d,$(GAME:=.o))

all: binaries

binaries: trek.cmd trek.com

trek.com: $(DOS_OBJS)
	$(LD) -o $@ $(DOS_OBJS) $(DOS_LDFLAGS)

trek.cmd: $(CPM86_OBJS) util.lib
	$(LD) -o $@ $(CPM86_OBJS) util.lib $(CPM86_LDFLAGS)

trkmain.o: trkterm.h trkview.h trek.h option.h
dtrkmain.o: trkterm.h trek.h
trek.o dtrek.o: trek.h
trkterm.o dtrkterm.o: trkterm.h trek.h
trkview.o: trkview.h trkmsg.h trek.h board.h pace.h conio.h
trkmsg.o: trkmsg.h
board.o: board.h tube.h gfx.h
tube.o: tube.h host.h gfx.h conio.h
pace.o: pace.h host.h
host.o: host.h util.h
option.o: option.h
d%.o: %.c
	$(CC) -target=dos1 -I. $(CFLAGS) -c -o $@ $<
%.o: %.c
	$(CC) -target=cpm86 -I. $(CFLAGS) -c -o $@ $<

# The rule checks reach into trek.c, so they compile it themselves.
testtrek.cmd: testtrek.c trek.c trek.h
	$(CC) -target=cpm86 -I. $(CFLAGS) -o $@ $< -lm

testtrek.com: testtrek.c trek.c trek.h
	$(CC) -target=dos1 -I. $(CFLAGS) -o $@ $< -lm

test: binaries testtrek.cmd testtrek.com
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) trkmsgt.c trkmsg.c -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) testtrek.c -lm -o "$$testbin"; \
	"$$testbin"
	sh test.sh

clean:
	rm -rf *.o *.cmd *.com

.DELETE_ON_ERROR:
.PHONY: all binaries test clean
