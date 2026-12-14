CC=aztec43_acc
CFLAGS=-target=cpm86 -I. -Osize -squeeze
OBJS=imgview.o pcx.o bmp.o palette.o video.o

all: imgview.cmd

imgview.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^

# Aztec resolves archive members through a local 8.3 name.
util.lib: ../../util/util.lib
	ln -sf $< $@

$(OBJS): image.h
imgview.o bmp.o: bmp.h
imgview.o pcx.o: pcx.h
imgview.o video.o: video.h
video.o palette.o: palette.h
video.o: gfx.h conio.h

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

# Link the production reader to a text display for exact pixel checks.
check.o: video.h image.h
ivtest.cmd: imgview.o pcx.o bmp.o check.o
	$(CC) -target=cpm86 -o $@ $^

test: all ivtest.cmd
	python3 -B test.py

test-pce: all
	python3 -B testpce.py

clean:
	$(RM) $(OBJS) check.o ivtest.cmd imgview.cmd util.lib

.DELETE_ON_ERROR:
.PHONY: all test test-pce clean
