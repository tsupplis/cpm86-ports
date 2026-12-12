CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: binaries

OBJS=uniq.o

binaries: uniq.cmd uniq.com

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

uniq.com: $(OBJS)
	$(LD) $(DOS_LDFLAGS) -o $@ $(OBJS)

uniq.cmd: $(OBJS)
	$(LD) $(CPM86_LDFLAGS) -o $@ $(OBJS)

# DOS 2 test build exposes process exit codes to the host.
uniq2.com: $(OBJS)
	$(LD) -target=dos2 -o $@ $(OBJS)

test: binaries uniq2.com
	sh test.sh
	python3 ../../tools/test-consistency.py uniq

clean:
	rm -rf *.o *.cmd *.com
