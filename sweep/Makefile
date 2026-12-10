CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze
OBJS = sweep.o names.o browse.o console.o display.o disk.o attrs.o copy.o fsave.o filelen.o bdosver.o

all: sweep.cmd

sweep.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^
	pcdev_cmdinfo $@

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

bdosver.o: bdosver.asm
	$(CC) -c -o $@ $<

sweep.o browse.o console.o display.o disk.o copy.o: sweep.h
fsave.o filelen.o copy.o disk.o: fsave.h
disk.o attrs.o: util.h dirent.h
copy.o attrs.o disk.o fsave.o: attrs.h
sweep.o browse.o names.o console.o display.o disk.o copy.o fsave.o filelen.o: names.h
sweep.o browse.o console.o display.o disk.o copy.o fsave.o filelen.o: copy.h

test: sweep.cmd
	python3 test.py

clean:
	rm -f $(OBJS) sweep.cmd

.PHONY: all clean test
