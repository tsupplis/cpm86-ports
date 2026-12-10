CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze
OBJS = sheet.o cells.o eval.o sylk.o slkexpr.o fsave.o

all: sheet.cmd

sheet.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o sheetnew.cmd $(OBJS) util.lib -lm87s
	cmdmod -t EXTRA -n fff0 -m fff0 sheetnew.cmd 2
	mv sheetnew.cmd $@

%.o: %.c sheet.h
	$(CC) $(CFLAGS) -c -o $@ $<

sheet.o: conio.h
cells.o: cmdseg.h
sylk.o fsave.o: fsave.h

clean:
	rm -f $(OBJS) sheet.cmd sheetnew.cmd

.PHONY: all clean

test: sheet.cmd
	python3 test.py

.PHONY: test
