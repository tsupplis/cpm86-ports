CC = aztec43_acc
LIB = aztec43_lib
ORD = aztec43_ord
CFLAGS = -target=cpm86 -Ospeed -squeeze -I.

CORE = $(patsubst pdcurses/%.c,%.o,$(wildcard pdcurses/*.c))
OBJS = $(CORE) console.o keyboard.o

all: pdcurses.lib demos

DEMOS = smoke.cmd firework.cmd ptest.cmd

demos: $(DEMOS)

pdcurses.lib: $(OBJS)
	# The Aztec linker reads an archive once, in member order.
	printf '%s\r\n' $(OBJS) > pdc.bld
	$(ORD) pdc.bld pdc.ord
	$(RM) newpdc.lib
	$(LIB) newpdc.lib -f pdc.ord
	mv newpdc.lib $@

keyname.o: CFLAGS += -Wc,-z8192
panel.o: panel.h
keyboard.o console.o: cpm86/keymode.h

%.o: pdcurses/%.c curses.h curspriv.h Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

%.o: cpm86/%.c curses.h curspriv.h Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

ptest.cmd: panel.h

# A second archive scan resolves cycles between upstream curses modules.
$(DEMOS): %.cmd: demos/%.c pdcurses.lib
	$(CC) $(CFLAGS) -o $@ $< pdcurses.lib pdcurses.lib

apitest.cmd: tests/apitest.c pdcurses.lib
	$(CC) $(CFLAGS) -o $@ $< pdcurses.lib pdcurses.lib

clean:
	$(RM) $(OBJS) pdc.bld pdc.ord newpdc.lib pdcurses.lib $(DEMOS) apitest.cmd

.PHONY: all demos clean
