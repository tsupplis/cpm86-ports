CC = aztec43_acc
LD = aztec43_acc
LIB = aztec43_lib
CMDINFO = pcdev_cmdinfo
CFLAGS = -I. -squeeze
CPM86_LDFLAGS = -target=cpm86
DOS_LDFLAGS = -target=dos1

all: ndbm.lib keydb.cmd keydb.com

# --------------------------------------------------------------------
# Library
# --------------------------------------------------------------------
ndbm.lib: ndbm.o
	rm -f ndbm.lib
	$(LIB) ndbm.lib ndbm.o

# --------------------------------------------------------------------
# Binaries
# --------------------------------------------------------------------
keydb.cmd: keydb.o ndbm.lib
	$(LD) $(CPM86_LDFLAGS) -o $@ keydb.o ndbm.lib
	$(CMDINFO) $@

keydb.com: keydb.o ndbm.lib
	$(LD) $(DOS_LDFLAGS) -o $@ keydb.o ndbm.lib

# --------------------------------------------------------------------
# Compile rules
# --------------------------------------------------------------------
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# --------------------------------------------------------------------
# Test
# --------------------------------------------------------------------
tests/testdb.cmd: testdb.o ndbm.lib
	mkdir -p tests
	$(LD) $(CPM86_LDFLAGS) -o $@ testdb.o ndbm.lib

tests/testdb.com: testdb.o ndbm.lib
	mkdir -p tests
	$(LD) $(DOS_LDFLAGS) -o $@ testdb.o ndbm.lib

tests/testfail.cmd: testfail.o
	mkdir -p tests
	$(LD) $(CPM86_LDFLAGS) -o $@ testfail.o

tests/testfail.com: testfail.o
	mkdir -p tests
	$(LD) $(DOS_LDFLAGS) -o $@ testfail.o

tests/testedge.cmd: testedge.o ndbm.lib
	mkdir -p tests
	$(LD) $(CPM86_LDFLAGS) -o $@ testedge.o ndbm.lib

tests/testedge.com: testedge.o ndbm.lib
	mkdir -p tests
	$(LD) $(DOS_LDFLAGS) -o $@ testedge.o ndbm.lib

testfail.o: ndbm.c
ndbm.o keydb.o testdb.o testfail.o testedge.o: ndbm.h

test: keydb.cmd keydb.com tests/testdb.cmd tests/testdb.com tests/testfail.cmd tests/testfail.com \
	tests/testedge.cmd tests/testedge.com
	sh test.sh
	python3 test-integrity.py

clean:
	rm -f *.o *.lib *.cmd *.com
	rm -rf tests
