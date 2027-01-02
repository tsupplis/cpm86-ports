CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: binaries

binaries: uuencode.cmd uudecode.cmd uuencode.com uudecode.com

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

uuencode.cmd: uuencode.o
	$(LD) $(CPM86_LDFLAGS) -o $@ uuencode.o

uudecode.cmd: uudecode.o stored.o
	$(LD) $(CPM86_LDFLAGS) -o $@ $^

uuencode.com: uuencode.o
	$(LD) $(DOS_LDFLAGS) -o $@ uuencode.o

uudecode.com: uudecode.o stored.o
	$(LD) $(DOS_LDFLAGS) -o $@ $^

uudecode.o stored.o: stored.h

test: binaries
	sh test.sh

clean:
	rm -rf *.o *.cmd *.com
