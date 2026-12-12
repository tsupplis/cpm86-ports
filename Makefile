SUBDIRS1= system/filer utilities/lbr utilities/fv system/seemem system/disk7 system/wash15 \
    utilities/xsq comms/uucp unix/grep unix/sed unix/diff libraries/ndbm games/life \
    comms/kermit unix/crc unix/banner unix/tr unix/uniq unix/sort unix/dc

SUBDIRS2= development/tinybas development/xlisp development/vtl2 development/ratfor system/diskstat \
    games/sokoban productivity/edlin games/advent
    
SUBDIRS3= games/trek libraries/expr utilities/arc games/rogue development/cpu games/ladder \
    development/patcher utilities/page system/frag

SUBDIRS4= productivity/edix development/focal system/setboot development/yacc development/ansi2kr \
    development/res86 system/sd system/du development/sprolog

SUBDIRS5= development/tinasm development/figforth comms/modem9 games/blackjak games/foundry \
    productivity/sheet system/sweep

SUBDIRS6= libraries/curses

SUBDIRS=$(SUBDIRS1) $(SUBDIRS2) $(SUBDIRS3) $(SUBDIRS4) $(SUBDIRS5) $(SUBDIRS6)

all:
	for d in $(SUBDIRS); do \
		$(MAKE) -j1 -C $$d $@ || exit $$?; \
	done

# Only projects with runnable automated suites or build checks belong here.
TEST_SUBDIRS=$(filter $(addprefix %/,expr crc trek edlin lbr xsq uucp dc grep sed diff ndbm tr uniq sort tinybas xlisp vtl2 ratfor sokoban advent focal arc edix yacc rogue figforth patcher page frag res86 sd du blackjak foundry sheet sweep sprolog),$(SUBDIRS))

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

DATA1 = libraries/ndbm/ndbm.h libraries/ndbm/ndbm.lib
DATA2 = $(addprefix development/tinybas/,a.bas hammurab.bas hurkle.bas lander.bas mandel.bas mugwump.bas tictacto.bas wumpus.bas) \
        $(addprefix development/vtl2/,ex0.vtl ex1.vtl ex2.vtl ex3.vtl ex4.vtl) \
        development/xlisp/demo.lsp development/xlisp/pt.lsp development/xlisp/t.lsp development/ratfor/fib.r games/advent/advent.dat
DATA3 = libraries/expr/tinyexpr.h libraries/expr/tinyexpr.lib development/cpu/samples/ver.com games/ladder/ladder.dat \
        games/rogue/init.ovr games/rogue/save.ovr games/rogue/load.ovr games/rogue/score.ovr
DATA4 = development/focal/queens.foc development/focal/sieve.foc development/sprolog/sprolog.ini development/sprolog/examples/exampl1.spr
DATA5 = development/figforth/examples/demo.blk productivity/sheet/budget.slk productivity/sheet/weekly.slk

DATA6 = libraries/curses/curses.h libraries/curses/panel.h libraries/curses/pdcurses.lib

DISKS = 1 2 3 4 5 6
IMAGES = $(foreach n,$(DISKS),cpmtest$(n).img)
disk_files = $(foreach d,$(SUBDIRS$(1)),$(addprefix $(d)/,$(addsuffix .cmd,$(or $(cmds.$(notdir $(d))),$(notdir $(d)))))) $(DATA$(1))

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
	$(MAKE) -C productivity/sheet
	python3 tools/test-sheet-pce.py

.PHONY: test-sweep-pce
test-sweep-pce:
	$(MAKE) -C system/sweep
	python3 tools/test-sweep-pce.py all

.PHONY: test-games-pce
test-games-pce:
	$(MAKE) -C games/sokoban
	$(MAKE) -C games/foundry
	$(MAKE) -C games/blackjak blackjak.cmd
	python3 tools/test-games-pce.py

.PHONY: test-rogue-pce
test-rogue-pce:
	$(MAKE) -C games/rogue
	python3 tools/test-rogue-pce.py

.PHONY: test-curses-pce
test-curses-pce:
	$(MAKE) -C libraries/curses all apitest.cmd
	python3 tools/test-curses-pce.py
