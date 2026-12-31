/* Start-up: the options, the source of the caves and the display. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "keys.h"
#include "rkplay.h"
#include "rksource.h"

struct options {
    int text, mono, cga, stepped, cave;
    char *file;
};

static int is_option(char *text, int letter)
{
    return text[0] == '-' && (text[1] & 0x5f) == letter && !text[2];
}

static int parse(struct options *o, int argc, char **argv)
{
    int i;

    memset(o, 0, sizeof(*o));
    o->cave = 1;
    for (i = 1; i < argc; ++i)
        if (is_option(argv[i], 'C'))
            o->cga = 1;
        else if (is_option(argv[i], 'T'))
            o->text = 1;
        else if (is_option(argv[i], 'M'))
            o->text = o->mono = 1;
        else if (is_option(argv[i], 'S'))
            o->stepped = 1;
        else if (is_option(argv[i], 'F') && i + 1 < argc)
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

static enum cave_result run(struct options *o)
{
    const struct display *display;
    enum cave_result result;

    if (!o->stepped)
        keys_open();
    display = open_display(o);
    result = session_play(display, o->stepped);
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

    if (!parse(&options, argc, argv)) {
        puts("Usage: ROCK [-C|-T|-M] [-S] [-F file] [cave]");
        return 1;
    }
    if (!open_caves(options.file))
        return 1;
    result = session_start(options.cave);
    if (result == CAVE_READ)
        result = run(&options);
    else if (result == CAVE_END)
        puts("There is no such cave.");
    file_close();
    return report(result);
}
