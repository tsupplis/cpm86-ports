CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-I. -squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: binaries

OBJS=grep.o

binaries: grep.cmd grep.com

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

grep.com: $(OBJS)
	$(LD) $(DOS_LDFLAGS) -o $@ $(OBJS)

grep.cmd: $(OBJS)
	$(LD) $(CPM86_LDFLAGS) -o $@ $(OBJS)
	$(CMDINFO) $@

# DOS 2 test build exposes process exit codes to the host.
grep2.com: $(OBJS)
	$(LD) -target=dos2 -o $@ $(OBJS)

test: binaries grep2.com
	sh test.sh
	python3 ../../tools/test-consistency.py grep

clean:
	rm -rf *.o *.cmd *.com
