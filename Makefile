SUBDIRS1=filer lbr fv seemem disk7 wash15 xsq uucp grep sed diff ndbm life kermit \
    crc banner tr uniq sort dc

SUBDIRS2=tinybas xlisp vtl2 ratfor diskstat sokoban edlin advent
    
SUBDIRS3=trek expr arc rogue cpu ladder patcher page frag

SUBDIRS4=edix focal setboot yacc ansi2kr res86 sd du sprolog

SUBDIRS5=tinasm figforth modem9 blackjak foundry sheet sweep

SUBDIRS6=curses

SUBDIRS=$(SUBDIRS1) $(SUBDIRS2) $(SUBDIRS3) $(SUBDIRS4) $(SUBDIRS5) $(SUBDIRS6)

all:
	for d in $(SUBDIRS); do \
		$(MAKE) -j1 -C $$d $@ || exit $$?; \
	done

# Only projects with runnable automated suites or build checks belong here.
TEST_SUBDIRS=$(filter expr crc trek edlin lbr xsq uucp dc grep sed diff ndbm tr uniq sort tinybas xlisp vtl2 ratfor sokoban advent focal arc edix yacc rogue figforth patcher page frag res86 sd du blackjak foundry sheet sweep sprolog,$(SUBDIRS))

test:
	python3 tools/run-tests.py --make "$(MAKE)" $(TEST_SUBDIRS)

# Package the CP/M programs from each project's all target. Most programs
# share their directory name; list the exceptions and companion files here.
cmds.lbr = lbrdir lbrtype delbr lu86
cmds.xsq = sq usq sqtype
cmds.uucp = uuencode uudecode
cmds.ndbm = keydb
cmds.kermit = kermibm
cmds.arc = arc86 marc86
cmds.cpu = vcpm 80x86 z80 cpuid
cmds.figforth = forth
cmds.curses = smoke firework ptest

DATA1 = ndbm/ndbm.h ndbm/ndbm.lib
DATA2 = $(addprefix tinybas/,a.bas hammurab.bas hurkle.bas lander.bas mandel.bas mugwump.bas tictacto.bas wumpus.bas) \
        $(addprefix vtl2/,ex0.vtl ex1.vtl ex2.vtl ex3.vtl ex4.vtl) \
        xlisp/demo.lsp xlisp/pt.lsp xlisp/t.lsp ratfor/fib.r advent/advent.dat
DATA3 = expr/tinyexpr.h expr/tinyexpr.lib cpu/samples/ver.com ladder/ladder.dat \
        rogue/init.ovr rogue/save.ovr rogue/load.ovr rogue/score.ovr
DATA4 = focal/queens.foc focal/sieve.foc sprolog/sprolog.ini sprolog/examples/exampl1.spr
DATA5 = figforth/examples/demo.blk sheet/budget.slk sheet/weekly.slk

DATA6 = curses/curses.h curses/panel.h curses/pdcurses.lib

DISKS = 1 2 3 4 5 6
IMAGES = $(foreach n,$(DISKS),cpmtest$(n).img)
disk_files = $(foreach d,$(SUBDIRS$(1)),$(addprefix $(d)/,$(addsuffix .cmd,$(or $(cmds.$(d)),$(d))))) $(DATA$(1))

DIST_FILES = $(foreach n,$(DISKS),$(call disk_files,$(n)))

dist: ports.zip libs.zip disks.zip

ports.zip: archive_files = $(filter-out %.lib %.h,$(DIST_FILES))
libs.zip: archive_files = $(filter %.lib %.h,$(DIST_FILES))

ports.zip libs.zip: all
	set -e; stage=$$(mktemp -d ./.ports.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	zip -MM -j "$$stage/$@" $(archive_files); \
	mv "$$stage/$@" "$@"

$(IMAGES): cpmtest%.img: all ref/bootsect.bin ref/loader.bin diskdefs tools/pack_floppy_320.py tools/pack_floppy_order.py
	set -e; stage=$$(mktemp -d ./.image.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	python3 tools/pack_floppy_320.py "$$stage/logical.img" --format cpm86-320 --boot ref/bootsect.bin --loader ref/loader.bin; \
	cpmcp -f cpm86-320 "$$stage/logical.img" $(call disk_files,$*) 0:; \
	python3 tools/pack_floppy_order.py twist "$$stage/logical.img" "$$stage/$@"; \
	mv "$$stage/$@" "$@"

disks.zip: $(IMAGES)
	set -e; stage=$$(mktemp -d ./.disks.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	for n in $(DISKS); do cp "cpmtest$$n.img" "$$stage/ports$$n.img"; done; \
	zip -MM -j "$$stage/$@" "$$stage"/ports*.img; \
	mv "$$stage/$@" "$@"


clean:
	for d in $(SUBDIRS); do \
		$(MAKE) -j1 -C $$d $@ || exit $$?; \
	done
	rm -f tmp.img $(IMAGES) ports.zip libs.zip disks.zip

cpm86test: cpmtest1.img cpmtest2.img cpmtest3.img
	./cpm86 

ccpm86test: cpmtest1.img cpmtest2.img cpmtest3.img
	./ccpm86 

.DELETE_ON_ERROR:
.PHONY: all clean test cpm86test ccpm86test dist $(SUBDIRS)

.PHONY: test-sheet-pce
test-sheet-pce:
	$(MAKE) -C sheet
	python3 tools/test-sheet-pce.py

.PHONY: test-sweep-pce
test-sweep-pce:
	$(MAKE) -C sweep
	python3 tools/test-sweep-pce.py all

.PHONY: test-games-pce
test-games-pce:
	$(MAKE) -C sokoban
	$(MAKE) -C foundry
	$(MAKE) -C blackjak blackjak.cmd
	python3 tools/test-games-pce.py

.PHONY: test-rogue-pce
test-rogue-pce:
	$(MAKE) -C rogue
	python3 tools/test-rogue-pce.py

.PHONY: test-curses-pce
test-curses-pce:
	$(MAKE) -C curses all apitest.cmd
	python3 tools/test-curses-pce.py
