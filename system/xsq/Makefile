CC=aztec43_acc
LD=aztec43_acc
CFLAGS=-target=cpm86 -I. -squeeze
LDFLAGS=-target=cpm86 -lm

all: sq.cmd usq.cmd sqtype.cmd

sq.cmd: xsq.o stored.o
	$(LD) $(LDFLAGS) -o $@ $^

usq.cmd: xusq.o unsq.o getuhuff.o filename.o stored.o util.lib
	$(LD) $(LDFLAGS) -o $@ $^

sqtype.cmd: xtype.o unsq.o getuhuff.o
	$(LD) $(LDFLAGS) -o $@ $^

util.lib: ../../util/util.lib
	ln -sf $< $@

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

getuhuff.o: getuhuff.asm
	$(CC) -c -o $@ $<

xusq.o xtype.o unsq.o: unsq.h
xsq.o xusq.o stored.o: stored.h
xusq.o filename.o: filename.h
filename.o: util.h

clean:
	$(RM) *.o *.h86 *.log *.sym *.prn *.lst *.obj *.cmd util.lib

test: all
	python3 test.py
	python3 test-io.py

.PHONY: all test clean
