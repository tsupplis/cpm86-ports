CC = aztec43_acc
LIB = aztec43_lib
CFLAGS = -I. -Osize -squeeze

all: uzlib.lib

inflate.o: inflate.c uzlib.h
	$(CC) $(CFLAGS) -c -o $@ $<

uzlib.lib: inflate.o
	$(RM) newuz.lib
	$(LIB) newuz.lib $<
	mv newuz.lib $@

testuz.cmd: testuz.c uzlib.h uzlib.lib
	$(CC) $(CFLAGS) -target=cpm86 -o $@ testuz.c uzlib.lib

test: testuz.cmd
	python3 test.py

clean:
	$(RM) *.o *.lib testuz.cmd

.PHONY: all clean test
