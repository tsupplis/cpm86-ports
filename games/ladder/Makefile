CC=aztec43_acc
HOSTCC?=cc
CFLAGS=-target=cpm86 -I. -Osize -squeeze
OBJS=main.o game.o level.o video.o clock.o

all: ladder.cmd

ladder.cmd: $(OBJS) util.lib
	$(CC) -target=cpm86 -o $@ $^

# Aztec resolves archive members through a local filename.
util.lib: ../../util/util.lib
	ln -sf ../../util/util.lib $@

main.o: video.h conio.h util.h
video.o: video.h gfx.h
%.o: %.c ladder.h
	$(CC) $(CFLAGS) -c -o $@ $<
clock.o: clock.asm
	$(CC) -c -o $@ $<

test: ladder.cmd
	@set -e; testbin=$$(mktemp); trap 'rm -f "$$testbin"' EXIT; \
	$(HOSTCC) -std=c89 -Wall -Wextra -Werror game.c level.c testgame.c -o "$$testbin"; \
	"$$testbin"

clean:
	$(RM) $(OBJS) ladder.cmd util.lib

.DELETE_ON_ERROR:
.PHONY: all clean test
