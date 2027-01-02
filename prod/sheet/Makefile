CC = aztec43_acc
CFLAGS = -target=cpm86 -I. -squeeze
ROOT = sheet.o view.o keys.o entry.o funcs.o dates.o finance.o format.o formula.o \
       clip.o cells.o eval.o sylk.o overlay.o fsave.o fstemp.o filename.o crc32.o
PARTS = slkread.o slkwrite.o slkexpr.o editovr.o fill.o structur.o rewrite.o paste.o report.o style.o csv.o
OVERLAYS = shsylk.ovr shedit.ovr shutil.ovr

# Hex byte counts for both the Aztec linker and the resident header check.
OVCODE = 1600
OVDATA = 200

all: sheet.cmd

# The root and all overlays share one address map. Relink the complete set
# if a companion disappears, even when the CMD itself is up to date.
ifneq ($(words $(wildcard $(OVERLAYS))),$(words $(OVERLAYS)))
sheet.cmd: FORCE
endif

# Stage all three overlays before replacing any working companion.
sheet.cmd: $(ROOT) $(PARTS) util.lib Makefile
	$(CC) -target=cpm86 -overlay-root=$(OVCODE),$(OVDATA) -o sheetnew.cmd $(ROOT) util.lib -mfloat=auto -lm
	cmdmod -t EXTRA -n fff0 -m fff0 sheetnew.cmd 2
	$(CC) -target=cpm86 -overlay=sheetnew.rsm slkread.o slkwrite.o slkexpr.o -o newsylk.ovr
	$(CC) -target=cpm86 -overlay=sheetnew.rsm editovr.o fill.o structur.o rewrite.o paste.o -o newedit.ovr
	$(CC) -target=cpm86 -overlay=sheetnew.rsm report.o style.o csv.o -o newutil.ovr
	mv newsylk.ovr shsylk.ovr
	mv newedit.ovr shedit.ovr
	mv newutil.ovr shutil.ovr
	mv sheetnew.cmd $@

overlay.o: overlay.c sheet.h Makefile
	$(CC) $(CFLAGS) -DOVCODE=0x$(OVCODE) -DOVDATA=0x$(OVDATA) -c -o $@ $<

%.o: %.c sheet.h
	$(CC) $(CFLAGS) -c -o $@ $<

crc32.o: crc32.asm
	$(CC) -c -o $@ $<

sheet.o entry.o keys.o: conio.h keys.h
sheet.o entry.o: entry.h colors.h
sheet.o view.o: view.h
view.o: entry.h
eval.o formula.o rewrite.o slkexpr.o format.o: formula.h
sheet.o overlay.o: structur.h report.h
sheet.o clip.o: clip.h
funcs.o dates.o finance.o format.o eval.o slkexpr.o: funcs.h
sheet.o sylk.o report.o slkread.o slkwrite.o slkexpr.o: sylk.h
sheet.o format.o slkexpr.o: format.h
sheet.o overlay.o sylk.o clip.o slkread.o slkwrite.o editovr.o fill.o structur.o paste.o report.o style.o csv.o: overlay.h format.h formula.h fsave.h fstemp.h filename.h
keys.o filename.o: util.h
cells.o: cmdseg.h
sheet.o sylk.o report.o slkread.o slkwrite.o slkexpr.o fsave.o: fsave.h fstemp.h filename.h
fstemp.o: fstemp.h
fstemp.o filename.o: filename.h
fsave.o: crc32.h

clean:
	rm -f $(ROOT) $(PARTS) $(OVERLAYS) sheet.cmd sheetnew.cmd sheetnew.rsm newsylk.ovr newedit.ovr newutil.ovr

test: sheet.cmd
	python3 ../../tools/test-overlays.py $(OVERLAYS)
	python3 test.py

.PHONY: all clean test FORCE
