#include <stdio.h>
#include "slpanel.h"

#define LEVEL_COL 0
#define PIPES_COL 9
#define LIVES_COL 31
#define SCORE_COL 34
#define MESSAGE_WIDTH (TEXT_COLS - 1)   /* the last column could scroll a screen */

static const struct display *screen;
static struct status shown;
static int blank;

void panel_open(const struct display *display)
{
    screen = display;
    blank = 1;
}

void panel_status(const struct status *s)
{
    char text[TEXT_COLS];

    if (blank || s->level != shown.level) {
        sprintf(text, "Level %02d", s->level);
        screen->text(LEVEL_COL, STATUS_ROW, text, DIM);
    }
    if (blank || s->pipes != shown.pipes || s->needed != shown.needed) {
        sprintf(text, "Pipes %02d/%02d", s->pipes, s->needed);
        screen->text(PIPES_COL, STATUS_ROW, text, ACCENT);
    }
    if (blank || s->lives != shown.lives) {
        sprintf(text, "x%d", s->lives);
        screen->text(LIVES_COL, STATUS_ROW, text, ACCENT);
    }
    if (blank || s->score != shown.score) {
        sprintf(text, "%06ld", s->score);
        screen->text(SCORE_COL, STATUS_ROW, text, BRIGHT);
    }
    shown = *s;
    blank = 0;
}

void panel_message(char *message)
{
    char text[TEXT_COLS];

    sprintf(text, "%-*.*s", MESSAGE_WIDTH, MESSAGE_WIDTH, message);
    screen->text(0, MESSAGE_ROW, text, ACCENT);
}
