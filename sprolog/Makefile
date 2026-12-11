CC = aztec43_acc
CFLAGS = -DCPM86=1 -target=cpm86 -I. -squeeze
OBJECTS = prmain.o pralloc.o prassert.o prbltin.o prcnsult.o prdebug.o \
          prerror.o prhash.o prlush.o prparse.o prprint.o prscan.o prunify.o prcpm.o

all: sprolog.cmd

sprolog.cmd: $(OBJECTS)
	$(CC) -target=cpm86 -o $@ $(OBJECTS) -lm

%.o: %.c prolog.h prtypes.h prlex.h prlush.h prbltin.h
	$(CC) $(CFLAGS) -c -o $@ $<

test: sprolog.cmd
	python3 test.py

clean:
	rm -f $(OBJECTS) sprolog.cmd

.PHONY: all test clean
.NOTPARALLEL:
