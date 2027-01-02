/* Start-up: the options, the source of the levels, the display and the player. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "keys.h"
#include "option.h"
#include "pace.h"
#include "slplay.h"
#include "slscreen.h"
#include "source.h"

struct options {
    int text, mono, cga, scripted, level;
    char *file;
};

static int parse(struct options *o, int argc, char **argv)
{
    int i;

    memset(o, 0, sizeof(*o));
    o->level = 1;
    for (i = 1; i < argc; ++i)
        if (option_is(argv[i], "C"))
            o->cga = 1;
        else if (option_is(argv[i], "T"))
            o->text = 1;
        else if (option_is(argv[i], "M"))
            o->text = o->mono = 1;
        else if (option_is(argv[i], "S"))
            o->scripted = 1;
        else if (option_is(argv[i], "F") && i + 1 < argc)
            o->file = argv[++i];
        else if ((o->level = atoi(argv[i])) < 1)
            return 0;
    return 1;
}

static int open_levels(char *file)
{
    if (file ? !file_open(file) : !group_open()) {
        printf("Cannot read the levels %s\n", file ? file : "in SLUICE.CMD");
        return 0;
    }
    levels_from(file ? file_next : group_next);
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

static int timed_key(int *ticks)
{
    *ticks = pace_frames();
    return keys_read();
}

/* Option -S: the keys come from standard input and take no time. A dot is a
 * second without a key, and the end of the input is Q for good. */
static int scripted_key(int *ticks)
{
    int c = getchar();

    *ticks = c == '.' || c == EOF ? TICKS_PER_SECOND : 0;
    return c == EOF ? 'q' : c;
}

static unsigned scripted_seed(void)
{
    return 1;
}

static enum level_result run(struct options *o)
{
    static const struct player at_keys = { timed_key, host_ticks };
    static const struct player at_input = { scripted_key, scripted_seed };
    const struct display *display;
    enum level_result result;

    if (!o->scripted)
        keys_open();
    display = open_display(o);
    result = session_play(display, o->scripted ? &at_input : &at_keys);
    display->close();
    if (!o->scripted)
        keys_close();
    printf("Sluice: level %d, score %ld.\n", session_level(), session_score());
    return result;
}

static int report(enum level_result result)
{
    int line;
    char *error;

    if (result != LEVEL_BAD)
        return 0;
    error = level_error(&line);
    printf("Levels, line %d: %s.\n", line, error);
    return 1;
}

int main(int argc, char **argv)
{
    struct options options;
    enum level_result result;
    int missing;

    if (!parse(&options, argc, argv)) {
        puts("Usage: SLUICE [-C|-T|-M] [-S] [-F file] [level]");
        return 1;
    }
    if (!open_levels(options.file))
        return 1;
    result = session_start(options.level);
    missing = result == LEVEL_END;
    if (missing)
        puts("There is no such level.");
    else if (result == LEVEL_READ)
        result = run(&options);
    file_close();
    return report(result) || missing;
}
