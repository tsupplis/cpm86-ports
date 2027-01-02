CC = aztec43_acc
LD = aztec43_acc
LIB = aztec43_lib
CMDINFO=pcdev_cmdinfo
CFLAGS = -target=cpm86 -I. -squeeze
LDFLAGS = -target=cpm86 -mfloat=auto -lm

.PHONY: all clean test

all: expr.cmd tinyexpr.lib 

# --------------------------------------------------------------------
# Library
# --------------------------------------------------------------------
tinyexpr.lib: tinyexpr.o
	rm -f tinyexpr.lib
	$(LIB) tinyexpr.lib tinyexpr.o

# --------------------------------------------------------------------
# Binaries
# --------------------------------------------------------------------

smoke.cmd: smoke.o tinyexpr.lib
	$(LD) -o $@ smoke.o tinyexpr.lib $(LDFLAGS)
	$(CMDINFO) $@

expr.cmd: expr.o tinyexpr.lib
	$(LD) -o $@ expr.o tinyexpr.lib $(LDFLAGS)
	$(CMDINFO) $@

reg.cmd: reg.o
	$(LD) -o $@ reg.o $(LDFLAGS)
	$(CMDINFO) $@

expl.cmd: expl.o tinyexpr.lib
	$(LD) -o $@ expl.o tinyexpr.lib $(LDFLAGS)
	$(CMDINFO) $@

expl2.cmd: expl2.o tinyexpr.lib
	$(LD) -o $@ expl2.o tinyexpr.lib $(LDFLAGS)
	$(CMDINFO) $@

expl3.cmd: expl3.o tinyexpr.lib
	$(LD) -o $@ expl3.o tinyexpr.lib $(LDFLAGS)
	$(CMDINFO) $@

expr.cmd expl.cmd expl2.cmd expl3.cmd smoke.cmd reg.cmd: Makefile

# --------------------------------------------------------------------
# Compile rules
# --------------------------------------------------------------------
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

tinyexpr.o expr.o expl.o expl2.o expl3.o smoke.o: tinyexpr.h
smoke.o: minctest.h

test: expr.cmd expl.cmd expl2.cmd expl3.cmd smoke.cmd reg.cmd
	python3 test.py

clean:
	rm -f *.o *.com *.cmd *.lib
