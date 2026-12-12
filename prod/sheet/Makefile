CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze
OBJS = sheet.o view.o keys.o entry.o funcs.o dates.o finance.o format.o report.o formula.o clip.o fill.o structur.o cells.o eval.o sylk.o slkexpr.o fsave.o

all: sheet.cmd

sheet.cmd: $(OBJS) util.lib Makefile
	$(CC) -target=cpm86 -o sheetnew.cmd $(OBJS) util.lib -mfloat=auto -lm
	cmdmod -t EXTRA -n fff0 -m fff0 sheetnew.cmd 2
	mv sheetnew.cmd $@

%.o: %.c sheet.h
	$(CC) $(CFLAGS) -c -o $@ $<

sheet.o entry.o keys.o: conio.h keys.h
sheet.o entry.o: entry.h screen.h
sheet.o view.o: view.h
view.o: entry.h
eval.o cells.o clip.o fill.o formula.o slkexpr.o: formula.h
sheet.o structur.o: structur.h formula.h format.h
sheet.o clip.o: clip.h
funcs.o dates.o finance.o format.o eval.o slkexpr.o: funcs.h
sheet.o sylk.o slkexpr.o: sylk.h
sheet.o format.o sylk.o slkexpr.o: format.h
keys.o fsave.o: util.h
cells.o: cmdseg.h
sheet.o report.o: report.h
report.o: format.h
format.o: formula.h
sheet.o sylk.o report.o fsave.o: fsave.h

clean:
	rm -f $(OBJS) sheet.cmd sheetnew.cmd

.PHONY: all clean

test: sheet.cmd
	python3 test.py

.PHONY: test
