CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze
OBJS = sweep.o names.o browse.o console.o display.o disk.o attrs.o copy.o fsave.o fstemp.o filename.o crc32.o filelen.o bdosver.o

all: sweep.cmd

sweep.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^
	pcdev_cmdinfo $@

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

bdosver.o crc32.o: %.o: %.asm
	$(CC) -c -o $@ $<

sweep.o browse.o console.o display.o disk.o copy.o: sweep.h
fsave.o filelen.o copy.o disk.o: fsave.h
fsave.o filelen.o copy.o disk.o fstemp.o: fstemp.h
fstemp.o filename.o: filename.h
filename.o: util.h
fsave.o: crc32.h
disk.o attrs.o: util.h dirent.h
copy.o attrs.o disk.o fsave.o: attrs.h
sweep.o browse.o names.o console.o display.o disk.o copy.o fsave.o filelen.o: names.h
sweep.o browse.o console.o display.o disk.o copy.o fsave.o filelen.o: copy.h

test: sweep.cmd
	python3 test.py

clean:
	rm -f $(OBJS) sweep.cmd

.PHONY: all clean test
