CC=aztec43_acc
HOSTCC?=cc
CMDMOD=cmdmod
EMU2?=emu2
CFLAGS=-target=cpm86 -I. -squeeze
OBJS=rkmain.o rkplay.o rkpanel.o rkgfx.o rkart.o rktext.o rkcaves.o rock.o \
	rkgroup.o rkfile.o keys.o rkclock.o pace.o host.o option.o

all: rock.cmd

# The caves travel in the EXTRA group of the program.
rock.cmd: $(OBJS) util.lib rock.cav
	$(CC) -target=cpm86 -o rknew.cmd $(OBJS) util.lib
	$(CMDMOD) -t EXTRA -s rock.cav rknew.cmd 2
	mv rknew.cmd $@

rkmain.o: rkplay.h rkcaves.h rkclock.h rkdisp.h rkscreen.h host.h keys.h rksource.h \
	rock.h option.h
option.o: option.h
rkplay.o: rkplay.h rkcaves.h rkdisp.h rkpanel.h rock.h
rkpanel.o: rkpanel.h rkdisp.h rock.h
rkgfx.o: rkart.h rkdisp.h rkscreen.h host.h rock.h gfx.h conio.h
rkart.o: rkart.h rock.h gfx.h
rktext.o: rkdisp.h rkscreen.h rock.h conio.h
rkcaves.o: rkcaves.h rock.h
rock.o: rock.h
rkgroup.o rkfile.o: rksource.h
keys.o: keys.h host.h conio.h
rkclock.o: rkclock.h pace.h rock.h
pace.o: pace.h host.h
host.o: host.h util.h
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

HOSTFLAGS=-std=c89 -Wall -Wextra -Werror
RULES=rock.c rkcaves.c rkfile.c

# A way through each cave, for the test. Only editing rock.cav renews it:
# after a change to the rules, the recorded ways must still lead out.
rock.sol: rock.cav
	@set -e; solver=$$(mktemp); trap 'rm -f "$$solver"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) -O2 rksolve.c $(RULES) -o "$$solver"; \
	"$$solver" rock.cav > $@

test: rock.cmd rock.sol
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) $(HOSTFLAGS) rktest.c $(RULES) -o "$$testbin"; \
	"$$testbin"; \
	$(HOSTCC) $(HOSTFLAGS) -I. rkkeytst.c keys.c -o "$$testbin"; \
	"$$testbin"
	python3 rktest.py "$(EMU2)"

clean:
	$(RM) $(OBJS) rock.cmd rknew.cmd

.DELETE_ON_ERROR:
.PHONY: all clean test
