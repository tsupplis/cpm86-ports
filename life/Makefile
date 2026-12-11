CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-I. -squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1
RM=rm -rf

all: binaries

OBJS=life.o

binaries: life.cmd life.com

life.o: lifedly.asm

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

life.com: $(OBJS)
	$(LD) $(DOS_LDFLAGS) -o $@ $(OBJS)

life.cmd: $(OBJS)
	$(LD) $(CPM86_LDFLAGS) -o $@ $(OBJS)
	$(CMDINFO) $@

clean:
	$(RM) *.o *.cmd *.com

test: binaries testlife.cmd testlife.com
	timeout 10 emu2 testlife.cmd | grep -a 'Life checks passed' >/dev/null
	timeout 10 emu2 testlife.com | grep -a 'Life checks passed' >/dev/null

testlife.cmd: testlife.c life.c lifedly.asm
	$(CC) -target=cpm86 $(CFLAGS) -o $@ $<

testlife.com: testlife.c life.c lifedly.asm
	$(CC) -target=dos1 $(CFLAGS) -o $@ $<
