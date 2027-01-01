CC=aztec43_acc
LD=aztec43_acc
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86 -lm
DOS_LDFLAGS=-target=dos1 -lm
# The graphics screen of the CP/M-86 build.
VIEW=trkview.o board.o tube.o pace.o host.o

all: binaries

binaries: trek.cmd trek.com

trek.com: trek.o
	$(LD) -o $@ trek.o $(DOS_LDFLAGS)

trek.cmd: trekcp.o $(VIEW) util.lib
	$(LD) -o $@ trekcp.o $(VIEW) util.lib $(CPM86_LDFLAGS)

test: binaries testtrek.cmd testtrek.com
	sh test.sh

trekcp.o: trek.c trek.h trkview.h
	$(CC) -target=cpm86 -I. $(CFLAGS) -c -o $@ $<

trek.o: trek.c trek.h
	$(CC) -target=dos1 -I. $(CFLAGS) -c -o $@ $<

trkview.o: trkview.h trek.h board.h pace.h conio.h
board.o: board.h tube.h gfx.h
tube.o: tube.h host.h gfx.h conio.h
pace.o: pace.h host.h
host.o: host.h util.h
trkview.o board.o tube.o pace.o host.o: %.o: %.c
	$(CC) -target=cpm86 -I. $(CFLAGS) -c -o $@ $<

clean:
	rm -rf *.o *.cmd *.com

testcp.o: testtrek.c trek.c trek.h trkview.h
	$(CC) -target=cpm86 -I. $(CFLAGS) -c -o $@ $<

testtrek.cmd: testcp.o $(VIEW) util.lib
	$(LD) -o $@ testcp.o $(VIEW) util.lib $(CPM86_LDFLAGS)

testtrek.com: testtrek.c trek.c trek.h
	$(CC) -target=dos1 -I. $(CFLAGS) -o $@ $< -lm

.DELETE_ON_ERROR:
.PHONY: all binaries test clean
