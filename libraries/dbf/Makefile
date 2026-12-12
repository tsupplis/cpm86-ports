CC=aztec43_acc
LD=aztec43_acc
LIB=aztec43_lib
CFLAGS=-I. -Osize -squeeze
CPM86_LDFLAGS=-target=cpm86
DOS_LDFLAGS=-target=dos1

all: dbf.lib dbfdemo.cmd dbfdemo.com

%.o: %.c dbf.h Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

dbf.lib: dbf.o
	$(RM) newdbf.lib
	$(LIB) newdbf.lib $<
	mv newdbf.lib $@

dbfdemo.cmd dbftest.cmd: %.cmd: %.o dbf.lib
	$(LD) $(CPM86_LDFLAGS) -o $@ $^

dbfdemo.com dbftest.com: %.com: %.o dbf.lib
	$(LD) $(DOS_LDFLAGS) -o $@ $^

test: all dbftest.cmd dbftest.com
	python3 test.py

clean:
	$(RM) dbf.o dbftest.o dbfdemo.o dbf.lib newdbf.lib dbftest.cmd dbftest.com dbfdemo.cmd dbfdemo.com

.PHONY: all clean test
