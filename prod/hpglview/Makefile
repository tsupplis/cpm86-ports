CC=aztec43_acc
CFLAGS=-target=cpm86 -I. -Osize -squeeze
LDFLAGS=-target=cpm86 -mfloat=auto -lm
OBJS=hpglview.o plot.o scan.o pe.o map.o style.o raster.o bezier.o label.o font.o fill.o polygon.o

all: hpglview.cmd

hpglview.cmd: $(OBJS) screen.o util.lib
	$(CC) -o $@ $^ $(LDFLAGS)

util.lib: ../../util/util.lib
	ln -sf $< $@

$(OBJS) screen.o check.o: plot.h
map.o style.o plot.o label.o fill.o polygon.o: map.h
fill.o polygon.o plot.o: fill.h
polygon.o plot.o: polygon.h
bezier.o plot.o: bezier.h
label.o plot.o: label.h
label.o font.o: font.h
style.o plot.o fill.o polygon.o: style.h
raster.o hpglview.o: raster.h
scan.o plot.o label.o pe.o: scan.h
pe.o plot.o: pe.h
hpglview.o screen.o check.o raster.o: screen.h
screen.o: gfx.h conio.h

%.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

hptest.cmd: $(OBJS) check.o
	$(CC) -o $@ $^ $(LDFLAGS)

test: all hptest.cmd
	python3 -B test.py

test-pce: all
	python3 -B testpce.py

clean:
	$(RM) $(OBJS) screen.o check.o hptest.cmd hpglview.cmd util.lib

.DELETE_ON_ERROR:
.PHONY: all test test-pce clean
