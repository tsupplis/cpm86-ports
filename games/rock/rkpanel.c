#include <stdio.h>
#include <string.h>
#include "rkpanel.h"

struct field {
    char col, width, tone;
    char shown[COLS + 1];
};

enum { CAVE, GEMS, TIME, LIVES, SCORE, MESSAGE, FIELDS };

static struct field fields[FIELDS] = {
    { 0,  8, DIM}, { 9, 11, ACCENT}, {21,  8, BRIGHT},
    {31,  2, ACCENT}, {34,  6, BRIGHT}, { 0, COLS - 1, ACCENT}
};
static const struct display *screen;

void panel_open(const struct display *display)
{
    int i;

    screen = display;
    for (i = 0; i < FIELDS; ++i)
        fields[i].shown[0] = 0;
}

/* Draw a field from its first character that differs. */
static void show(int number, char *text)
{
    struct field *f = &fields[number];
    char line[COLS + 1];
    int same = 0;

    sprintf(line, "%-*.*s", f->width, f->width, text);
    while (line[same] && line[same] == f->shown[same])
        ++same;
    if (!line[same])
        return;
    strcpy(f->shown, line);
    screen->text(f->col + same, number == MESSAGE ? MESSAGE_ROW : STATUS_ROW,
                 line + same, f->tone);
}

void panel_status(const struct status *s)
{
    char text[COLS];

    sprintf(text, "Cave %02d", s->cave);
    show(CAVE, text);
    sprintf(text, "Gems %02d/%02d", s->gems, s->needed);
    show(GEMS, text);
    sprintf(text, "Time %03d", s->seconds);
    show(TIME, text);
    sprintf(text, "x%d", s->lives);
    show(LIVES, text);
    sprintf(text, "%06ld", s->score);
    show(SCORE, text);
}

void panel_message(char *message)
{
    show(MESSAGE, message);
}
