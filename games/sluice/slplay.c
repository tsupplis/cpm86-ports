#include <stdio.h>
#include <string.h>
#include "slpanel.h"
#include "slplay.h"

#define LIVES 3
#define HELP "Space lays F flow Q quit"

enum outcome { COMPLETED, LOST, QUIT };

static struct session {
    int level, lives;
    int playing;                /* the points of the level are not in the score yet */
    long score;
    char name[LEVEL_NAME];
    struct game start;          /* the level as it was read */
    struct game game;
    int cursor;                 /* a square */
} session;

static const struct display *display;
static const struct player *player;

static int next_key(int *ticks)
{
    int key = player->key(ticks);

    return key >= 'A' && key <= 'Z' ? key + 'a' - 'A' : key;
}

static int wait_key(int first, int second)
{
    int key, ticks;

    do
        key = next_key(&ticks);
    while (key != first && key != second);
    return key;
}

static void show_status(void)
{
    struct status status;

    status.level = session.level;
    status.pipes = session.game.pipes;
    status.needed = session.game.needed;
    status.lives = session.lives;
    status.score = session.score + (session.playing ? session.game.points : 0);
    panel_status(&status);
}

static void show_name(void)
{
    char text[TEXT_COLS];

    sprintf(text, "%-*s %s", LEVEL_NAME - 1, session.name, HELP);
    panel_message(text);
}

static enum mark mark_of(int at)
{
    if (at != session.cursor)
        return PLAIN;
    return session.game.busy ? BUSY : CURSOR;
}

static void show_square(int at)
{
    display->square(&session.game, at, mark_of(at));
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

static void move_cursor(enum side side)
{
    int from = session.cursor, to = game_beside(from, side);

    if (to == NOWHERE)
        return;
    session.cursor = to;
    show_square(from);
    show_square(to);
}

static void lay_pipe(void)
{
    if (!game_lay(&session.game, session.cursor))
        return;
    show_square(session.cursor);
    display->queue(&session.game);
}

/* Returns 0 if the key ends the level. */
static int obey(int key)
{
    static char directions[] = "wdsa";      /* in the order of the sides */
    char *found = key ? strchr(directions, key) : 0;

    if (found)
        move_cursor((enum side)(found - directions));
    else if (key == ' ')
        lay_pipe();
    else if (key == 'f')
        game_open(&session.game);
    else if (key == 'p')
        return pause();
    return key != 'q' && key != 'r';
}

static void pass(int ticks)
{
    struct game *g = &session.game;
    int at, was_busy = g->busy;

    while (ticks--) {
        at = game_tick(g);
        if (at != NOWHERE)
            display->water(g, at, mark_of(at));
    }
    if (was_busy && !g->busy)
        show_square(session.cursor);
}

static enum outcome play_ticks(void)
{
    struct game *g = &session.game;
    int key, ticks;

    while (g->state == PLAYING) {
        key = next_key(&ticks);
        pass(ticks);
        /* A key that arrives with the end of the level changes nothing. */
        if (g->state == PLAYING && !obey(key))
            return key == 'r' ? LOST : QUIT;
        display->gauge(g);
        show_status();
    }
    return g->state == WON ? COMPLETED : LOST;
}

/* Points are kept however the level ends. */
static enum outcome play_level(void)
{
    enum outcome outcome;

    session.game = session.start;
    game_start(&session.game, player->seed());
    session.cursor = SQUARES / 2;
    display->level(&session.game);
    show_square(session.cursor);
    session.playing = 1;
    show_name();
    show_status();
    outcome = play_ticks();
    session.playing = 0;
    session.score += session.game.points;
    return outcome;
}

/* Returns 0 when the player quits. The keys of the first second were meant
 * for the level that just ended. */
static int ask(char *message)
{
    int ticks, passed;

    panel_message(message);
    for (passed = 0; passed < TICKS_PER_SECOND; passed += ticks)
        next_key(&ticks);
    return wait_key(' ', 'q') == ' ';
}

/* Play one level until it is won. Returns 0 when the player quits. */
static int win_level(void)
{
    enum outcome outcome;

    while ((outcome = play_level()) == LOST) {
        --session.lives;
        show_status();
        if (!ask(session.lives ? "Spilled. Space tries again, Q quits" :
                 "GAME OVER. Space starts anew, Q quits"))
            return 0;
        if (!session.lives) {
            session.lives = LIVES;
            session.score = 0;
        }
    }
    return outcome == COMPLETED;
}

enum level_result session_start(int first)
{
    enum level_result result = LEVEL_READ;

    session.lives = LIVES;
    session.score = 0;
    for (session.level = 0; session.level < first && result == LEVEL_READ;
         ++session.level)
        result = level_read(&session.start, session.name);
    return result;
}

enum level_result session_play(const struct display *screen,
                               const struct player *who)
{
    enum level_result result = LEVEL_READ;

    display = screen;
    player = who;
    panel_open(display);
    while (win_level()) {
        result = level_read(&session.start, session.name);
        if (result == LEVEL_END)
            ask("You won the last level! Press Q");
        if (result != LEVEL_READ || !ask("Well done! Space goes on, Q quits"))
            break;
        ++session.level;
    }
    return result;
}

int session_level(void)
{
    return session.level;
}

long session_score(void)
{
    return session.score;
}
