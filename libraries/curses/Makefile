CC = aztec43_acc
LIB = aztec43_lib
ORD = aztec43_ord
CFLAGS = -target=cpm86 -Ospeed -squeeze -I.

SOURCES = $(wildcard pdcurses/*.c cpm86/*.c)
# One list of link units for each source. See units.awk.
LISTS = $(patsubst %.c,units/%.lst,$(notdir $(SOURCES)))

all: pdcurses.lib demos

DEMOS = smoke.cmd firework.cmd ptest.cmd

demos: $(DEMOS)

pdcurses.lib: $(LISTS)
	# The Aztec linker reads an archive once, in member order.
	awk '{ printf "%s.o\r\n", $$0 }' $(LISTS) > units/pdc.bld
	cd units && $(ORD) pdc.bld pdc.ord
	$(RM) units/newpdc.lib
	cd units && $(LIB) newpdc.lib -f pdc.ord
	mv units/newpdc.lib $@

units/keyname.lst: CFLAGS += -Wc,-z8192
units/panel.lst: panel.h
units/keyboard.lst units/console.lst: cpm86/keymode.h

vpath %.c pdcurses cpm86

# A list is complete only when all of its units are compiled.
units/%.lst: %.c curses.h curspriv.h units.awk Makefile
	mkdir -p units
	awk -v dir=units -f units.awk $< > $@.new
	for unit in `cat $@.new`; do \
	    $(CC) $(CFLAGS) -c -o units/$$unit.o units/$$unit.c || exit 1; \
	done
	mv $@.new $@

ptest.cmd: panel.h

# A second archive scan resolves cycles between upstream curses modules.
$(DEMOS): %.cmd: demos/%.c pdcurses.lib
	$(CC) $(CFLAGS) -o $@ $< pdcurses.lib pdcurses.lib

TESTS = apitest.cmd keytest.cmd minimal.cmd

$(TESTS): %.cmd: tests/%.c pdcurses.lib
	$(CC) $(CFLAGS) -o $@ $< pdcurses.lib pdcurses.lib

test: apitest.cmd minimal.cmd
	python3 test.py

clean:
	$(RM) -r units
	$(RM) pdcurses.lib $(DEMOS) $(TESTS)

.PHONY: all demos test clean
