CC=aztec43_acc
CMDMOD=pcdev_cmdmod
PYTHON=python3
CFLAGS=-target=cpm86 -I. -Osize -squeeze
OBJS=lmain.o parser.o sub1.o sub2.o header.o files.o template.o

all: lex.cmd lexlic.txt

lexlic.txt: LICENSE.md
	$(PYTHON) -c 'from pathlib import Path; Path("$@").write_bytes(Path("$<").read_bytes().replace(b"\n", b"\r\n") + b"\x1a")'

# The executable carries its own scanner skeleton. No installed Lex or
# Yacc is needed for an ordinary build.
lex.cmd: $(OBJS) tpl.bin Makefile
	$(CC) -target=cpm86 -o lexnew.cmd $(OBJS)
	$(CMDMOD) -t EXTRA -s tpl.bin -m "$$(printf '%x' $$(wc -c < tpl.bin))" lexnew.cmd 2
	mv lexnew.cmd $@

tpl.bin: ncform.tpl packtpl.py LICENSE.md
	$(PYTHON) packtpl.py $< $@

$(OBJS): ldefs.h
template.o lmain.o: template.h

# Suppress make's implicit host yacc rule. Regeneration is explicit.
parser.c: ;

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

regen:
	$(PYTHON) regen.py "$(YACC_CMD)"

test: lex.cmd
	$(PYTHON) -B test.py "$(YACC_CMD)"

clean:
	$(RM) lexlic.txt $(OBJS) lex.cmd lexnew.cmd tpl.bin

.DELETE_ON_ERROR:
.PHONY: all regen test clean
