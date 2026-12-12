CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo

CFLAGS=-I. -squeeze
CPM86_LDFLAGS=-target=cpm86

all: edix.cmd

edix.cmd: edix.o edcore.o edcmd.o docfile.o screen.o filelen.o bdosver.o fsave.o
	$(LD) $(CPM86_LDFLAGS) -o $@ $^
	$(CMDINFO) $@

bdosver.o: bdosver.asm
	$(CC) -c -o $@ $<

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f *.o *.cmd *.exe
	rm -rf tests

tests/testfile.cmd: testfile.c edix.c edcore.c edcmd.c docfile.c editor.h profile.h screen.h screen.o filelen.o bdosver.o fsave.o fsave.h
	mkdir -p tests
	$(CC) $(CFLAGS) $(CPM86_LDFLAGS) -o $@ testfile.c screen.o filelen.o bdosver.o fsave.o

tests/testsave.cmd: testsave.c fsave.c fsave.h filelen.o bdosver.o
	mkdir -p tests
	$(CC) $(CFLAGS) $(CPM86_LDFLAGS) -o $@ testsave.c filelen.o bdosver.o

tests/testkeys.cmd: testkeys.c screen.c screen.h bdosver.o
	mkdir -p tests
	$(CC) $(CFLAGS) $(CPM86_LDFLAGS) -o $@ testkeys.c bdosver.o

# testfile injects allocation and stream failures. testsave exercises rename rollback.
test: edix.cmd tests/testfile.cmd tests/testsave.cmd tests/testkeys.cmd
	python3 test-file.py
	python3 test-save.py

.PHONY: all clean test

edix.o edcore.o edcmd.o docfile.o: editor.h profile.h fsave.h screen.h
screen.o: screen.h
edix.o filelen.o fsave.o: fsave.h
