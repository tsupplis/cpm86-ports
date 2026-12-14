CC=aztec43_acc
CFLAGS=-target=cpm86 -I. -Osize -squeeze
DBFDIR=../../libraries/dbf
PDC_DIR=../../libraries/curses
CORE=dbunk.o help.o table.o syntax.o field.o ndxkey.o ndx.o ndxtree.o

OBJS=$(CORE) screen.o browse.o edit.o design.o

all: dbunk.cmd dbunklic.txt

dbunk.o: screen.h table.h
screen.o browse.o edit.o design.o: screen.h curses.h
browse.o edit.o: field.h
help.o stream.o: screen.h
$(OBJS) stream.o: syntax.h
table.o help.o screen.o browse.o edit.o design.o stream.o: table.h ndx.h ndxtree.h
dbunk.o table.o ndx.o: ndx.h
dbunk.o table.o ndx.o ndxtree.o: ndxtree.h

dbunk.o table.o ndx.o field.o ndxkey.o: field.h
ndx.o ndxkey.o: ndxkey.h

%.o: %.c dbf.h Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

# The Aztec linker reads libraries by local 8.3 name.
$(DBFDIR)/dbf.lib: $(DBFDIR)/dbf.c $(DBFDIR)/dbf.h $(DBFDIR)/Makefile
	$(MAKE) -C $(DBFDIR) dbf.lib

dbf.lib: $(DBFDIR)/dbf.lib
	ln -sf $(DBFDIR)/dbf.lib $@

$(PDC_DIR)/pdcurses.lib: $(wildcard $(PDC_DIR)/pdcurses/*.c $(PDC_DIR)/cpm86/*.c $(PDC_DIR)/*.h) $(PDC_DIR)/Makefile
	$(MAKE) -C $(PDC_DIR) pdcurses.lib

pdcurses.lib: $(PDC_DIR)/pdcurses.lib
	ln -sf $< $@

# Aztec scans each archive once. PDCurses needs a second pass.
dbunk.cmd: $(OBJS) dbf.lib pdcurses.lib
	$(CC) -target=cpm86 -o $@ $^ pdcurses.lib

# Redirected command tests use the same shell and storage objects.
dbtest.cmd: $(CORE) stream.o dbf.lib
	$(CC) -target=cpm86 -o $@ $^

dbunklic.txt: LICENSE.md
	awk '{printf "%s\r\n", $$0}' $< > $@

test: all dbtest.cmd
	python3 test.py

test-pce: all dbtest.cmd
	python3 -B testpce.py

clean:
	$(RM) $(OBJS) stream.o dbtest.cmd dbf.lib pdcurses.lib dbunk.cmd dbunklic.txt

.DELETE_ON_ERROR:
.PHONY: all test test-pce clean
