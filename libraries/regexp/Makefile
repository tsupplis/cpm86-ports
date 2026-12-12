CC=aztec43_acc
LD=aztec43_acc
LIB=aztec43_lib
CMDINFO=pcdev_cmdinfo
CFLAGS=-I. -Ospeed -squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: regexp.lib binaries

OBJS=regexp.o

binaries: redemo.cmd redemo.com

%.o: %.c regexp.h Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

regexp.lib: $(OBJS)
	$(RM) newre.lib
	$(LIB) newre.lib $(OBJS)
	mv newre.lib $@

redemo.cmd retest.cmd: %.cmd: %.o regexp.lib
	$(LD) $(CPM86_LDFLAGS) -o $@ $^
	$(CMDINFO) $@

redemo.com retest.com: %.com: %.o regexp.lib
	$(LD) $(DOS_LDFLAGS) -o $@ $^

test: binaries retest.cmd retest.com
	sh test.sh

clean:
	$(RM) $(OBJS) redemo.o retest.o regexp.lib newre.lib redemo.cmd retest.cmd redemo.com retest.com

.PHONY: all binaries test clean
