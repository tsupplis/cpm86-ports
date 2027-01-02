# Each project and its companion files travel together on one volume.
CATEGORIES = prod devel comms system unix games libs
VOLUMES = prod-1 prod-2 devel-1 devel-2 comms-1 system-1 unix-1 games-1 games-2 libs-1 libs-2

prod-1   = prod/dbunk prod/edix prod/edlin prod/hpglview prod/imgview prod/sheet
prod-2   = prod/agenda prod/outline
devel-1  = $(addprefix devel/,figforth focal patcher sprolog tinasm tinybas xlisp yacc)
devel-2  = $(addprefix devel/,ansi2kr apple1 cpu lex ratfor res86 vtl2)
comms-1  = $(addprefix comms/,kermit modem9 uucp)
system-1 = $(addprefix system/,arc confview disk7 diskstat du filer frag fv lbr page sd seemem setboot sweep wash15 xsq)
unix-1   = $(addprefix unix/,awk banner comm crc dc diff grep join sed sort tr uniq)
games-1  = $(addprefix games/,advent ladder life rogue sokoban trek)
games-2  = $(addprefix games/,blackjak foundry rock rubble sluice spacewar)
libs-1   = libraries/curses libraries/expr libraries/ndbm libraries/regexp
libs-2   = libraries/dbf libraries/uzlib

SUBDIRS = $(foreach v,$(VOLUMES),$($(v)))

# Programs link the libraries, so the libraries build first.
LIBRARIES = $(filter libraries/%,$(SUBDIRS))

all: libraries
	for d in $(filter-out $(LIBRARIES),$(SUBDIRS)); do \
		$(MAKE) -j1 -C $$d $@ || exit $$?; \
	done

libraries:
	for d in $(LIBRARIES); do \
		$(MAKE) -j1 -C $$d all || exit $$?; \
	done

# Only projects with runnable automated suites or build checks belong here.
TEST_SUBDIRS=$(filter $(addprefix %/,agenda dbunk hpglview imgview outline ladder dbf uzlib regexp expr crc trek edlin confview lbr xsq uucp dc grep sed diff ndbm curses tr uniq sort comm join awk tinasm tinybas xlisp vtl2 ratfor sokoban advent focal arc edix lex yacc rogue figforth patcher page frag res86 sd du blackjak foundry rock rubble sluice spacewar sheet sweep sprolog ansi2kr setboot apple1),$(SUBDIRS))

test: libraries
	python3 tools/test-makefiles.py
	python3 tools/test-pceguest.py
	python3 tools/run-tests.py --make "$(MAKE)" common $(TEST_SUBDIRS)

# Package the CP/M programs from each project's all target. Most programs
# share their directory name; list the exceptions and companion files here.
cmds.lbr = lbrdir lbrtype delbr lu86
cmds.xsq = sq usq sqtype
cmds.uucp = uuencode uudecode
cmds.dbf = dbfdemo
cmds.uzlib =
cmds.regexp = redemo
cmds.ndbm = keydb
cmds.kermit = kermibm
cmds.arc = arc86 marc86
cmds.cpu = vcpm 80x86 z80 cpuid
cmds.figforth = forth
cmds.curses = smoke firework ptest

data.agenda = demo.agd
data.hpglview = samples/orrery.plt samples/bridge.plt samples/meter.plt samples/studio.plt
data.dbunk = dbunklic.txt demo.dbf demo.ndx
data.outline = demo.otl
data.dbf = dbf.lib dbf.h dbflic.txt
data.regexp = regexp.h regexp.lib LICENSE.md
data.ndbm = ndbm.h ndbm.lib
data.uzlib = uzlib.h uzlib.lib
data.tinybas = a.bas hammurab.bas hurkle.bas lander.bas mandel.bas mugwump.bas tictacto.bas wumpus.bas
data.apple1 = samples/hello.woz samples/guess.bas samples/e.bas
data.vtl2 = ex0.vtl ex1.vtl ex2.vtl ex3.vtl ex4.vtl
data.xlisp = demo.lsp pt.lsp t.lsp
data.lex = lexlic.txt calc.l calc.y
data.ratfor = fib.r
data.advent = advent.dat
data.expr = tinyexpr.h tinyexpr.lib
data.cpu = samples/ver.com
data.rock = rock.cav
data.sluice = sluice.lvl
data.rogue = init.ovr save.ovr load.ovr score.ovr
data.focal = queens.foc sieve.foc
data.sprolog = sprolog.ini examples/exampl1.spr
data.figforth = examples/demo.blk
data.sheet = shsylk.ovr shedit.ovr shutil.ovr budget.slk weekly.slk
data.curses = curses.h panel.h pdcurses.lib

# An explicitly empty command list denotes a library-only project.
project_cmds = $(if $(filter undefined,$(origin cmds.$(1))),$(1),$(cmds.$(1)))
project_files = $(addprefix $(1)/,$(addsuffix .cmd,$(call project_cmds,$(notdir $(1)))) $(data.$(notdir $(1))))
volume_files = $(foreach project,$($(1)),$(call project_files,$(project)))
category_files = $(foreach volume,$(filter $(1)-%,$(VOLUMES)),$(call volume_files,$(volume)))

ARCHIVES = $(addprefix dist/,$(addsuffix .zip,$(CATEGORIES)))
IMAGES = $(addprefix dist/,$(addsuffix .img,$(VOLUMES)))

dist: $(ARCHIVES) dist/disks.zip

# Build in a private directory so an interrupted recipe preserves the last good file.
$(ARCHIVES): dist/%.zip: all
	mkdir -p dist
	set -e; stage=$$(mktemp -d dist/.pack.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	zip -MM -j "$$stage/$(@F)" $(call category_files,$*); \
	mv "$$stage/$(@F)" "$@"

$(IMAGES): dist/%.img: all ref/bootsect.bin ref/loader.bin diskdefs tools/pack_floppy_320.py tools/pack_floppy_order.py
	mkdir -p dist
	set -e; stage=$$(mktemp -d dist/.pack.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	python3 tools/pack_floppy_320.py "$$stage/logical.img" --format cpm86-320 --boot ref/bootsect.bin --loader ref/loader.bin; \
	cpmcp -f cpm86-320 "$$stage/logical.img" $(call volume_files,$*) 0:; \
	python3 tools/pack_floppy_order.py twist "$$stage/logical.img" "$$stage/$(@F)"; \
	mv "$$stage/$(@F)" "$@"

dist/disks.zip: $(IMAGES)
	set -e; stage=$$(mktemp -d dist/.pack.XXXXXXXX); \
	trap 'rm -rf "$$stage"' EXIT; \
	zip -MM -j "$$stage/$(@F)" $(IMAGES); \
	mv "$$stage/$(@F)" "$@"

clean:
	for d in common $(SUBDIRS); do \
		$(MAKE) -j1 -C $$d $@ || exit $$?; \
	done
	rm -f tmp.img $(ARCHIVES) $(IMAGES) dist/disks.zip

cpm86test: dist/prod-1.img dist/system-1.img dist/games-1.img
	./cpm86 

ccpm86test: dist/prod-1.img dist/system-1.img dist/games-1.img
	./ccpm86 

.DELETE_ON_ERROR:
.PHONY: all libraries clean test cpm86test ccpm86test dist $(SUBDIRS)

.PHONY: test-sheet-pce
test-sheet-pce:
	$(MAKE) -C prod/sheet
	python3 tools/test-sheet-pce.py

.PHONY: test-sweep-pce
test-sweep-pce:
	$(MAKE) -C system/sweep
	python3 tools/test-sweep-pce.py all

.PHONY: test-unix-pce
test-unix-pce:
	$(MAKE) -C unix/awk
	$(MAKE) -C unix/comm
	$(MAKE) -C unix/join
	python3 tools/test-unix-pce.py

.PHONY: test-games-pce
test-games-pce:
	$(MAKE) -C games/ladder
	$(MAKE) -C games/sokoban
	$(MAKE) -C games/foundry
	$(MAKE) -C games/rock
	$(MAKE) -C games/sluice
	$(MAKE) -C games/spacewar
	$(MAKE) -C games/rubble
	$(MAKE) -C games/blackjak blackjak.cmd
	$(MAKE) -C games/trek trek.cmd
	python3 tools/test-games-pce.py

.PHONY: test-rogue-pce
test-rogue-pce:
	$(MAKE) -C games/rogue
	python3 tools/test-rogue-pce.py

.PHONY: test-curses-pce
test-curses-pce:
	$(MAKE) -C libraries/curses all apitest.cmd keytest.cmd
	python3 tools/test-curses-pce.py

.PHONY: test-edix-pce
test-edix-pce:
	$(MAKE) -C prod/edix
	python3 tools/test-edix-pce.py
