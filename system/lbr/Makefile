CC=aztec43_acc
LD=aztec43_acc
CFLAGS=-target=cpm86 -I. -squeeze
LDFLAGS=-target=cpm86 -lm
ASM86=cpm86_asm86
GENCMD=cpm86_gencmd
CMDINFO=cmdinfo

BINARIES=lbrdir.cmd lbrtype.cmd delbr.cmd lu86.cmd

all: $(BINARIES) 

lu86.cmd: lu86.o fstemp.o filename.o stored.o util.lib
	$(LD) $(LDFLAGS) -o $@ $^
	$(CMDINFO) $@

delbr.cmd: delbr.o filename.o stored.o util.lib
	$(LD) $(LDFLAGS) -o $@ $^
	$(CMDINFO) $@

util.lib: ../../util/util.lib
	ln -sf $< $@

lbrtype.cmd: lbrtype.h86
	#from code
	$(GENCMD) $< 'DATA[M200]'
	$(CMDINFO) $@

lbrdir.cmd: lbrdir.h86
	$(GENCMD) $< 8080 
	$(CMDINFO) $@

%.h86: %.a86
	$(ASM86) $<

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf *.h86 *.lst *.sym *.h86 *.cmd *.cmd *.log *.bin
	rm -rf *.xxd *.map *.o util.lib
	rm -rf cpmtest?.img
	rm -rf tests

tests/testlu.cmd: testlu.c lu86.c fsave.h fstemp.o filename.o stored.o util.lib
	mkdir -p tests
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ testlu.c fstemp.o filename.o stored.o util.lib

tests/testdel.cmd: testdel.c delbr.c filename.o stored.o util.lib
	mkdir -p tests
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ testdel.c filename.o stored.o util.lib

test: all tests/testlu.cmd tests/testdel.cmd
	python3 test.py
	python3 testdir.py

.PHONY: all test clean

lu86.o: fsave.h
lu86.o fstemp.o: fstemp.h
lu86.o delbr.o fstemp.o filename.o: filename.h
lu86.o delbr.o stored.o: stored.h
filename.o: util.h
