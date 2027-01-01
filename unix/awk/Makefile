CC=aztec43_acc
LD=aztec43_acc
PYTHON=python3
CFLAGS=-squeeze
CPM86_LDFLAGS=-target=cpm86 -lm

all: binaries

OBJS=main.o gram.o lex.o b.o lib.o parse.o run.o tran.o

# A DOS .com holds code, data and heap in one 64 KiB segment: too small.
binaries: awk.cmd

$(OBJS): awk.h token.h

# Suppress make's implicit host yacc rule. Regeneration is explicit:
# make regen YACC_CMD=path/to/yacc.cmd writes gram.c and token.h.
gram.c: ;

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

awk.cmd: $(OBJS)
	$(LD) -o $@ $(OBJS) $(CPM86_LDFLAGS)

# DOS 2 test build exposes process exit codes to the host.
awk2.exe: $(OBJS)
	$(LD) -o $@ $(OBJS) -target=dos2 -lm

regen:
	$(PYTHON) regen.py "$(YACC_CMD)"

test: binaries awk2.exe
	sh test.sh
	python3 ../../tools/test-consistency.py awk

clean:
	rm -rf *.o *.cmd *.exe

.PHONY: all binaries regen test clean
