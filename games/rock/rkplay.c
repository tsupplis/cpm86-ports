/* A session: the caves in order, the lives of the miner and the score. */
#include <stdio.h>
#include "rkclock.h"
#include "host.h"
#include "keys.h"
#include "rkpanel.h"
#include "rkplay.h"

#define LIVES 3
#define AFTERMATH 8         /* steps shown after the death of the miner */
#define HELP "P pause R retry Q quit"

enum outcome { WON, LOST, QUIT };

static struct session {
    int cave, lives;
    int playing;            /* the points of the cave are not in the score yet */
    long score;
    char name[CAVE_NAME];
    struct game start;      /* the cave as it was read */
    struct game game;
} session;

static const struct display *display;
static int stepped;

/* Manual stepping takes one key per step from standard input. A dot is a
 * step without a key. */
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

static int lower(int key)
{
    return key >= 'A' && key <= 'Z' ? key + 'a' - 'A' : key;
}

static int wait_key(int first, int second)
{
    int key;

    do
        key = lower(step_key());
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

/* A shifted direction key keeps the miner going until the next key. */
static enum command steer(int key, enum command *run)
{
    enum command command = command_of(lower(key));

    if (!key)
        return *run;
    *run = key == lower(key) ? STAY : command;
    return command;
}

static void show_status(void)
{
    struct status status;

    status.cave = session.cave;
    status.gems = session.game.gems;
    status.needed = session.game.needed;
    status.seconds = game_seconds(&session.game);
    status.lives = session.lives;
    status.score = session.score +
                   (session.playing ? session.game.points : 0);
    panel_status(&status);
}

static void show_name(void)
{
    char text[COLS];

    sprintf(text, "%-*s %s", CAVE_NAME - 1, session.name, HELP);
    panel_message(text);
}

/* Returns 0 when the player quits. */
static int pause(void)
{
    panel_message("Paused. P continues, Q quits");
    if (wait_key('p', 'q') == 'q')
        return 0;
    show_name();
    return 1;
}

static enum outcome play_steps(struct game *g)
{
    enum command run = STAY;
    int key, after = 0;

    while (g->state == PLAYING || (g->state == DEAD && after++ < AFTERMATH)) {
        key = step_key();
        if (lower(key) == 'q' || (lower(key) == 'p' && !pause()))
            return QUIT;
        if (lower(key) == 'r')
            return LOST;
        game_step(g, steer(key, &run));
        display->changes(g);
        show_status();
    }
    return g->state == ESCAPED ? WON : LOST;
}

/* Points are kept however the cave ends. Seconds left count at the exit. */
static enum outcome play_cave(void)
{
    struct game *g = &session.game;
    enum outcome outcome;

    *g = session.start;
    game_seed(g, host_ticks());
    display->cave(g);
    session.playing = 1;
    show_name();
    show_status();
    outcome = play_steps(g);
    session.playing = 0;
    session.score += g->points;
    if (outcome == WON)
        session.score += game_seconds(g);
    return outcome;
}

/* Returns 0 when the player quits. */
static int ask(char *message)
{
    panel_message(message);
    return wait_key(' ', 'q') == ' ';
}

/* Play one cave until it is won. Returns 0 when the player quits. */
static int win_cave(void)
{
    enum outcome outcome;

    while ((outcome = play_cave()) == LOST) {
        --session.lives;
        show_status();
        if (!ask(session.lives ? "Space tries again, Q quits" :
                 "GAME OVER. Space starts anew, Q quits"))
            return 0;
        if (!session.lives) {
            session.lives = LIVES;
            session.score = 0;
        }
    }
    return outcome == WON;
}

enum cave_result session_start(int first)
{
    enum cave_result result = CAVE_READ;

    session.lives = LIVES;
    session.score = 0;
    for (session.cave = 0; session.cave < first && result == CAVE_READ;
         ++session.cave)
        result = cave_read(&session.start, session.name);
    return result;
}

enum cave_result session_play(const struct display *screen, int manual)
{
    enum cave_result result = CAVE_READ;

    display = screen;
    stepped = manual;
    panel_open(display);
    while (win_cave()) {
        result = cave_read(&session.start, session.name);
        if (result == CAVE_END)
            ask("You cleared the last cave! Press Q");
        if (result != CAVE_READ || !ask("Well done! Space goes on, Q quits"))
            break;
        ++session.cave;
    }
    return result;
}

int session_cave(void)
{
    return session.cave;
}

long session_score(void)
{
    return session.score;
}
