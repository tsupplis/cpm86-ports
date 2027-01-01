/* Start-up: the options, the source of the caves, the display and the player. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "keys.h"
#include "option.h"
#include "rkclock.h"
#include "rkplay.h"
#include "rkscreen.h"
#include "rksource.h"

struct options {
    int text, mono, cga, stepped, cave;
    char *file;
};

static int parse(struct options *o, int argc, char **argv)
{
    int i;

    memset(o, 0, sizeof(*o));
    o->cave = 1;
    for (i = 1; i < argc; ++i)
        if (option_is(argv[i], "C"))
            o->cga = 1;
        else if (option_is(argv[i], "T"))
            o->text = 1;
        else if (option_is(argv[i], "M"))
            o->text = o->mono = 1;
        else if (option_is(argv[i], "S"))
            o->stepped = 1;
        else if (option_is(argv[i], "F") && i + 1 < argc)
            o->file = argv[++i];
        else if ((o->cave = atoi(argv[i])) < 1)
            return 0;
    return 1;
}

static int open_caves(char *file)
{
    if (file ? !file_open(file) : !group_open()) {
        printf("Cannot read the caves %s\n", file ? file : "in ROCK.CMD");
        return 0;
    }
    caves_from(file ? file_next : group_next);
    return 1;
}

/* Graphics unless text was asked for or no graphics mode is available. */
static const struct display *open_display(struct options *o)
{
    if (!o->text && graphics_display.open(o->cga))
        return &graphics_display;
    text_display.open(o->mono);
    return &text_display;
}

/* The last key pressed since the previous step, so that a held cursor key
 * leaves nothing behind when it is released. */
static int timed_key(void)
{
    int key, last = 0;

    clock_wait();
    while ((key = keys_read()) != 0)
        last = key;
    return last;
}

/* Option -S takes one key per step from standard input, without the clock.
 * A dot is a step without a key. */
static int typed_key(void)
{
    int c;

    do
        c = getchar();
    while (c == '\r' || c == '\n');
    if (c == EOF)
        return 'q';
    return c == '.' ? 0 : c;
}

static enum cave_result run(struct options *o)
{
    static const struct player at_keys = { timed_key, host_ticks };
    static const struct player at_input = { typed_key, host_ticks };
    const struct display *display;
    enum cave_result result;

    if (!o->stepped)
        keys_open();
    display = open_display(o);
    result = session_play(display, o->stepped ? &at_input : &at_keys);
    display->close();
    if (!o->stepped)
        keys_close();
    printf("Rock: cave %d, score %ld.\n", session_cave(), session_score());
    return result;
}

static int report(enum cave_result result)
{
    int line;
    char *error;

    if (result != CAVE_BAD)
        return 0;
    error = cave_error(&line);
    printf("Caves, line %d: %s.\n", line, error);
    return 1;
}

int main(int argc, char **argv)
{
    struct options options;
    enum cave_result result;
    int missing;

    if (!parse(&options, argc, argv)) {
        puts("Usage: ROCK [-C|-T|-M] [-S] [-F file] [cave]");
        return 1;
    }
    if (!open_caves(options.file))
        return 1;
    result = session_start(options.cave);
    missing = result == CAVE_END;
    if (missing)
        puts("There is no such cave.");
    else if (result == CAVE_READ)
        result = run(&options);
    file_close();
    return report(result) || missing;
}
