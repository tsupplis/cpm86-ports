CC=aztec43_acc
HOSTCC?=cc
CMDMOD=cmdmod
EMU2?=emu2
CFLAGS=-target=cpm86 -I. -squeeze
OBJS=rkplay.o rkpanel.o rkgfx.o rkart.o rktext.o rkcaves.o rock.o \
	rkgroup.o rkfile.o rkkeys.o rkclock.o rkhost.o

all: rock.cmd

# The caves travel in the EXTRA group of the program.
rock.cmd: $(OBJS) util.lib rock.cav
	$(CC) -target=cpm86 -o rknew.cmd $(OBJS) util.lib
	$(CMDMOD) -t EXTRA -s rock.cav rknew.cmd 2
	mv rknew.cmd $@

rkplay.o: rkcaves.h rkclock.h rkdisp.h rkhost.h rkkeys.h rkpanel.h rksource.h rock.h
rkpanel.o: rkpanel.h rkdisp.h rock.h
rkgfx.o: rkart.h rkdisp.h rkhost.h rock.h gfx.h conio.h
rkart.o: rkart.h rock.h gfx.h
rktext.o: rkdisp.h rock.h conio.h
rkcaves.o: rkcaves.h rock.h
rock.o: rock.h
rkgroup.o rkfile.o: rksource.h
rkkeys.o: rkkeys.h rkhost.h conio.h util.h
rkclock.o: rkclock.h rkhost.h rock.h
rkhost.o: rkhost.h util.h
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

test: rock.cmd
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) -std=c89 -Wall -Wextra -Werror rktest.c rock.c rkcaves.c rkfile.c -o "$$testbin"; \
	"$$testbin"
	python3 rktest.py "$(EMU2)"

clean:
	$(RM) $(OBJS) rock.cmd rknew.cmd

.DELETE_ON_ERROR:
.PHONY: all clean test
