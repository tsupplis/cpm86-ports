CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: binaries

OBJS=comm.o

binaries: comm.cmd comm.com

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

comm.com: $(OBJS)
	$(LD) $(DOS_LDFLAGS) -o $@ $(OBJS)

comm.cmd: $(OBJS)
	$(LD) $(CPM86_LDFLAGS) -o $@ $(OBJS)

# DOS 2 test build exposes process exit codes to the host.
comm2.com: $(OBJS)
	$(LD) -target=dos2 -o $@ $(OBJS)

test: binaries comm2.com
	sh test.sh
	python3 ../../tools/test-consistency.py comm

clean:
	rm -rf *.o *.cmd *.com
