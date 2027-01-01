CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: binaries

OBJS=join.o

binaries: join.cmd join.com

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

join.com: $(OBJS)
	$(LD) $(DOS_LDFLAGS) -o $@ $(OBJS)

join.cmd: $(OBJS)
	$(LD) $(CPM86_LDFLAGS) -o $@ $(OBJS)

# DOS 2 test build exposes process exit codes to the host.
join2.com: $(OBJS)
	$(LD) -target=dos2 -o $@ $(OBJS)

test: binaries join2.com
	sh test.sh
	python3 ../../tools/test-consistency.py join

clean:
	rm -rf *.o *.cmd *.com
