CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo

CFLAGS=-I. -squeeze
CPM86_LDFLAGS=-target=cpm86

COMMON = edix.o edcore.o edcmd.o docfile.o edkeys.o fsave.o
CPM = screen.o filelen.o bdosver.o
DOS = bios.o dosfile.o

all: edix.cmd edix.com

edix.cmd: $(COMMON) $(CPM)
	$(LD) $(CPM86_LDFLAGS) -o $@ $^
	$(CMDINFO) $@

edix.com: $(COMMON) $(DOS)
	$(LD) -target=dos1 -o $@ $^

bdosver.o: bdosver.asm
	$(CC) -c -o $@ $<

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f *.o *.cmd *.com *.exe
	rm -rf tests

tests/testfile.cmd: testfile.c edix.c edcore.c edcmd.c docfile.c editor.h profile.h screen.h edkeys.o screen.o filelen.o bdosver.o fsave.o fsave.h
	mkdir -p tests
	$(CC) $(CFLAGS) $(CPM86_LDFLAGS) -o $@ testfile.c edkeys.o screen.o filelen.o bdosver.o fsave.o

tests/testsave.cmd: testsave.c fsave.c fsave.h filelen.o bdosver.o
	mkdir -p tests
	$(CC) $(CFLAGS) $(CPM86_LDFLAGS) -o $@ testsave.c filelen.o bdosver.o

tests/testsave.com: testsave.c fsave.c fsave.h dosfile.o
	mkdir -p tests
	$(CC) $(CFLAGS) -target=dos1 -o $@ testsave.c dosfile.o

tests/testkeys.cmd: testkeys.c screen.c screen.h edkeys.o bdosver.o
	mkdir -p tests
	$(CC) $(CFLAGS) $(CPM86_LDFLAGS) -o $@ testkeys.c edkeys.o bdosver.o

# testfile injects allocation and stream failures. testsave exercises rename rollback.
test: edix.cmd edix.com tests/testfile.cmd tests/testsave.cmd tests/testsave.com tests/testkeys.cmd
	python3 test-file.py
	python3 test-save.py

.PHONY: all clean test

edix.o edcore.o edcmd.o docfile.o: editor.h profile.h fsave.h screen.h
screen.o: screen.h
edix.o filelen.o fsave.o: fsave.h

edkeys.o screen.o bios.o: edkeys.h screen.h
dosfile.o: fsave.h
