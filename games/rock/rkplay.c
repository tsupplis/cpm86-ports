/* Options, the choice of display and caves, and the lives of the miner. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rkcaves.h"
#include "rkclock.h"
#include "rkdisp.h"
#include "rkhost.h"
#include "rkkeys.h"
#include "rkpanel.h"
#include "rksource.h"

#define LIVES 3
#define AFTERMATH 8         /* steps shown after the death of the miner */
#define HELP "P pause R retry Q quit"

struct options {
    int text, mono, cga, stepped, cave;
    char *file;
};

struct session {
    int cave, lives;
    long score;
    char name[CAVE_NAME];
    struct game start;      /* the cave as it was read */
    struct game game;
};

enum outcome { WON, LOST, QUIT };

static const struct display *display;
static int stepped;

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

static void open_display(struct options *o)
{
    display = &graphics_display;
    if (o->text || !display->open(o->cga)) {
        display = &text_display;
        display->open(o->mono);
    }
    panel_open(display);
}

/* Manual stepping takes one key per step from standard input. */
static int typed_key(void)
{
    int c;

    do
        c = getchar();
    while (c == '\r' || c == '\n');
    return c == EOF ? 'q' : c;
}

/* The last key pressed since the previous step, so that a held cursor key
 * leaves nothing behind when it is released. */
static int step_key(void)
{
    int key, last = 0;

    if (stepped)
        return typed_key();
    clock_wait();
    while ((key = keys_read()) != 0)
        last = key;
    return last;
}

static int wait_key(int first, int second)
{
    int key;

    do
        key = step_key();
    while (key != first && key != second);
    return key;
}

static enum command command_of(int key)
{
    switch (key) {
    case 'w': return UP;
    case 'd': return RIGHT;
    case 's': return DOWN;
    case 'a': return LEFT;
    }
    return STAY;
}

static void show_status(struct session *s)
{
    struct status status;

    status.cave = s->cave;
    status.gems = s->game.gems;
    status.needed = s->game.needed;
    status.seconds = game_seconds(&s->game);
    status.lives = s->lives;
    status.score = s->score + s->game.points;
    panel_status(&status);
}

static void show_name(struct session *s)
{
    char text[COLS];

    sprintf(text, "%-*s %s", CAVE_NAME - 1, s->name, HELP);
    panel_message(text);
}

/* Returns 0 when the player quits. */
static int pause(struct session *s)
{
    panel_message("Paused. P continues, Q quits");
    if (wait_key('p', 'q') == 'q')
        return 0;
    show_name(s);
    return 1;
}

static enum outcome play_cave(struct session *s)
{
    struct game *g = &s->game;
    int key, after = 0;

    *g = s->start;
    game_seed(g, host_ticks());
    display->cave(g);
    show_name(s);
    show_status(s);
    while (g->state == PLAYING || (g->state == DEAD && after++ < AFTERMATH)) {
        key = step_key();
        if (key == 'q' || (key == 'p' && !pause(s)))
            return QUIT;
        if (key == 'r')
            return LOST;
        game_step(g, command_of(key));
        display->changes(g);
        show_status(s);
    }
    return g->state == ESCAPED ? WON : LOST;
}

/* Returns 0 when the player quits. */
static int ask(char *message)
{
    panel_message(message);
    return wait_key(' ', 'q') == ' ';
}

/* Play one cave until it is won. Returns 0 when the player quits. */
static int win_cave(struct session *s)
{
    enum outcome outcome;

    while ((outcome = play_cave(s)) == LOST) {
        --s->lives;
        show_status(s);
        if (!ask(s->lives ? "Space tries again, Q quits" :
                 "GAME OVER. Space starts anew, Q quits"))
            return 0;
        if (!s->lives) {
            s->lives = LIVES;
            s->score = 0;
        }
    }
    if (outcome == QUIT)
        return 0;
    s->score += s->game.points + game_seconds(&s->game);
    return 1;
}

/* Play from the current cave to the last one, or until the player quits. */
static enum cave_result play(struct session *s)
{
    enum cave_result result = CAVE_READ;

    while (win_cave(s)) {
        result = cave_read(&s->start, s->name);
        if (result == CAVE_END)
            ask("You cleared the last cave! Press Q");
        if (result != CAVE_READ || !ask("Well done! Space goes on, Q quits"))
            break;
        ++s->cave;
    }
    return result;
}

/* Read up to the first cave to play. */
static enum cave_result find_cave(struct session *s, int number)
{
    enum cave_result result = CAVE_READ;

    for (s->cave = 0; s->cave < number && result == CAVE_READ; ++s->cave)
        result = cave_read(&s->start, s->name);
    return result;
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

static enum cave_result run(struct session *s, struct options *o)
{
    enum cave_result result;

    s->lives = LIVES;
    s->score = 0;
    stepped = o->stepped;
    if (!stepped)
        keys_open();
    open_display(o);
    result = play(s);
    display->close();
    if (!stepped)
        keys_close();
    printf("Rock: cave %d, score %ld.\n", s->cave, s->score);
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
    static struct session session;
    struct options options;
    enum cave_result result;

    if (!parse(&options, argc, argv)) {
        puts("Usage: ROCK [-C|-T|-M] [-S] [-F file] [cave]");
        return 1;
    }
    if (!open_caves(options.file))
        return 1;
    result = find_cave(&session, options.cave);
    if (result == CAVE_READ)
        result = run(&session, &options);
    else if (result == CAVE_END)
        puts("There is no such cave.");
    file_close();
    return report(result);
}
