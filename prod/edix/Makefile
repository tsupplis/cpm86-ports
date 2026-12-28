CC=aztec43_acc
LD=aztec43_acc
CMDINFO=pcdev_cmdinfo
EMU2 ?= emu2

CFLAGS=-I. -squeeze
CPM86_LDFLAGS=-target=cpm86

COMMON = edix.o edcore.o edview.o edcmd.o docfile.o edkeys.o fsave.o
CPM = screen.o filelen.o bdosver.o
DOS = bios.o dosfile.o
WORK = tests/work
CHECKS = $(WORK)/testfile.cmd $(WORK)/testsave.cmd $(WORK)/testsave.com $(WORK)/testkeys.cmd
OLD_TEST_FILES = $(patsubst $(WORK)/%,tests/%,$(CHECKS))
BENCH = $(WORK)/bench.cmd $(WORK)/bench.com
DIAGNOSTICS = $(WORK)/edcore.o $(WORK)/docfile.o $(WORK)/fsave.o $(WORK)/screen.o
TEST_OBJS = $(WORK)/testfile.o $(WORK)/testsave.o $(WORK)/testkeys.o $(WORK)/bench.o

.DELETE_ON_ERROR:
.PHONY: all clean test test-build bench
all: edix.cmd edix.com

edix.cmd: $(COMMON) $(CPM)
	$(LD) $(CPM86_LDFLAGS) -o $@ $^
	$(CMDINFO) $@

edix.com: $(COMMON) $(DOS)
	$(LD) -target=dos1 -o $@ $^

bdosver.o: bdosver.asm Makefile
	$(CC) -c -o $@ $<

# Keep each source mandatory even if an old object is still present.
$(filter-out bdosver.o,$(COMMON) $(CPM) $(DOS)): %.o: %.c Makefile
	$(CC) $(CFLAGS) -c -o $@ $<

edix.o edcore.o edview.o edcmd.o: editor.h fsave.h screen.h
docfile.o $(WORK)/docfile.o: editor.h fsave.h
edcore.o edview.o edcmd.o: profile.h
filelen.o fsave.o dosfile.o: fsave.h
edkeys.o screen.o bios.o: edkeys.h screen.h

$(WORK):
	mkdir -p $@

# Substitute only the calls being tested. The clients link through the same
# headers as production and have no access to private editor or driver state.
$(WORK)/edcore.o: FAULTS = -Dmalloc=t_alloc -Drealloc=tgrow
$(WORK)/docfile.o: FAULTS = -DTEST -Drealloc=tgrow -Dfclose=tclose -Dfwrite=twrite
$(WORK)/fsave.o: FAULTS = -Dfs_move=faulty_rename
$(WORK)/screen.o: FAULTS = -Dbdos=queuedByte -Dsysint=queuedBiosKey
$(DIAGNOSTICS) $(filter-out $(WORK)/bench.o,$(TEST_OBJS)): $(WORK)/%.o: %.c Makefile | $(WORK)
	$(CC) $(CFLAGS) $(FAULTS) -c -o $@ $<
$(WORK)/bench.o: tests/bench.c Makefile | $(WORK)
	$(CC) $(CFLAGS) -c -o $@ $<

$(WORK)/edcore.o $(WORK)/testfile.o: editor.h fsave.h screen.h
$(WORK)/bench.o: editor.h fsave.h
$(WORK)/edcore.o: profile.h
$(WORK)/fsave.o $(WORK)/testsave.o: fsave.h
$(WORK)/screen.o $(WORK)/testkeys.o: edkeys.h screen.h
$(WORK)/testkeys.o: profile.h

# Link without edix.o so commands cannot depend on the startup routine.
$(WORK)/testfile.cmd: $(WORK)/testfile.o $(WORK)/edcore.o $(WORK)/docfile.o edview.o edcmd.o edkeys.o fsave.o $(CPM)
	$(LD) $(CPM86_LDFLAGS) -o $@ $^

$(WORK)/testsave.cmd: $(WORK)/testsave.o $(WORK)/fsave.o filelen.o bdosver.o
	$(LD) $(CPM86_LDFLAGS) -o $@ $^

$(WORK)/testsave.com: $(WORK)/testsave.o $(WORK)/fsave.o dosfile.o
	$(LD) -target=dos1 -o $@ $^

$(WORK)/testkeys.cmd: $(WORK)/testkeys.o $(WORK)/screen.o edkeys.o
	$(LD) $(CPM86_LDFLAGS) -o $@ $^

# Link the production engine without the view, console, commands or test faults.
$(WORK)/bench.cmd: $(WORK)/bench.o edcore.o docfile.o fsave.o filelen.o bdosver.o
	$(LD) $(CPM86_LDFLAGS) -o $@ $^

$(WORK)/bench.com: $(WORK)/bench.o edcore.o docfile.o fsave.o dosfile.o
	$(LD) -target=dos1 -o $@ $^

test-build: all $(CHECKS) $(BENCH)
ifneq ($(wildcard $(OLD_TEST_FILES)),)
	$(RM) $(OLD_TEST_FILES)
endif

test: test-build
	python3 test-file.py
	python3 test-save.py

bench: $(BENCH)
	EMU2="$(EMU2)" python3 tests/bench.py $(WORK)/bench.cmd
	EMU2="$(EMU2)" python3 tests/bench.py $(WORK)/bench.com

clean:
	$(RM) $(COMMON) $(CPM) $(DOS) edix.cmd edix.com
	$(RM) $(CHECKS) $(BENCH) $(DIAGNOSTICS) $(TEST_OBJS)
	$(RM) $(OLD_TEST_FILES)
