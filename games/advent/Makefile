CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
CFLAGS=-I. -squeeze
LDFLAGS=-target=cpm86

all: advent.cmd advent.dat

OBJS=main.o wizard.o save.o subr.o vocab.o init.o io.o done.o

# Keep the original spellings beside the decoder for old data and saved games.
vocab.o: words.inc

words.inc: advent.msg
	awk '$$0 == "4" { vocab = 1; next } vocab && $$1 == -1 { exit } \
	     vocab { printf "{\"%s\", %d},\n", $$2, $$1 }' $< > $@.tmp
	mv $@.tmp $@

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

advent.cmd: $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)
	$(CMDINFO) $@

# The data file holds the game structures, so it must be built by this
# binary (the CCP upcases the argument; main.c compares ignoring case).
advent.dat: advent.cmd advent.msg
	emu2 advent.cmd advent.msg

test: test-keys

clean:
	rm -f *.o *.cmd words.inc words.inc.tmp

.PHONY: all clean test test-keys
test-keys: advent.cmd advent.dat
	python3 testkeys.py
