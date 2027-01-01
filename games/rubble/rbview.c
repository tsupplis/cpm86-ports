#include <stdio.h>
#include <string.h>
#include "dice.h"
#include "gfx.h"
#include "part.h"
#include "rbview.h"
#include "sine.h"
#include "sketch.h"
#include "wrap.h"

#define CORNERS 8           /* of a rock */
#define DEBRIS 4

enum ink { BLACK, SHIP_INK, ROCK_INK, SHOT_INK, FIRE_INK, TEXT_INK, INKS };

static const unsigned char sixteen[INKS] = { 0, 11, 14, 12, 15, 7 };
static const unsigned char four[INKS] = { 0, 1, 3, 2, 3, 3 };

/* How far each corner of a rock is from its middle, in 16ths of its radius. */
static const unsigned char dents[ROCK_SHAPES][CORNERS] = {
    { 16, 11, 15, 12, 16, 10, 14, 13 },
    { 13, 16, 10, 15, 12, 16, 11, 14 },
    { 15, 12, 16, 13, 10, 16, 14, 11 }
};
/* The corners of a ship pointing up, in rows right and down of its position:
 * nose, right wing, notch, left wing. The flame leaves the notch. */
static const signed char ship_right[] = { 0, 4, 0, -4 };
static const signed char ship_down[] = { -SHIP_NOSE, 5, 3, 5 };
#define SHIP_CORNERS 4
#define NOTCH 2
#define FLAME_DOWN 9

static const struct tube *tube;
static int wide, high;              /* 16ths of a pixel to a row, across and down */
static int rock_x[ROCK_SHAPES][SIZES][CORNERS], rock_y[ROCK_SHAPES][SIZES][CORNERS];
static struct {
    char known;
    unsigned angle;
    int x[SHIP_CORNERS + 1], y[SHIP_CORNERS + 1];   /* the last is the flame's end */
} pose;
static int top;                     /* the first line of space, below the status line */
static int dash;                    /* pixels a shot is longer than one */
static long shown_score;
static int shown_lives, shown_wave;
static unsigned chance = 1;
/* The rocks as drawn. Half of them move in each picture: redrawing a rock
 * costs sixteen lines. */
static struct rock drawn[ROCKS];
static int turn_of;                 /* 0 or 1: which half moves in this picture */

static unsigned roll(void)
{
    return chance = dice_next(chance);
}

static int color(int ink)
{
    return tube_color(tube, sixteen, four, ink);
}

static void line(int x0, int y0, int x1, int y1, int ink)
{
    wrap_line(x0, y0, x1, y1, color(ink));
}

static int pixel_x(unsigned x)
{
    return (int)((x >> 7) * (unsigned)(tube->width >> 3) >> 6);
}

/* Lines that space takes below the status line: an even number. */
static int space_down(void)
{
    return (tube->height - top) & ~1;
}

static int pixel_y(unsigned y)
{
    return top + (int)((y >> 8) * (unsigned)(space_down() >> 1) >> 7);
}

/* Pixels of a length given in 32nds of a row. */
static int across(int length)
{
    return part(length * wide, 9);
}

static int down(int length)
{
    return part(length * high, 9);
}

static void shape_rocks(void)
{
    int shape, size, k, reach;

    for (shape = 0; shape < ROCK_SHAPES; shape++)
        for (size = 0; size < SIZES; size++)
            for (k = 0; k < CORNERS; k++) {
                reach = rock_radius[size] * dents[shape][k] / 2;    /* 8ths of a row */
                rock_x[shape][size][k] =
                    across(part(part(cosine(k * 8192u), 7) * reach, 6));
                rock_y[shape][size][k] =
                    down(part(part(sine(k * 8192u), 7) * reach, 6));
            }
}

int view_open(enum tube_detail detail, int reduced)
{
    tube = tube_open(detail, reduced);
    if (!tube)
        return 0;
    wide = (int)((long)tube->width * 48 / 800);     /* space is 4 wide, 3 high */
    high = tube->height * 16 / 200;
    top = tube->height / 20;
    dash = tube->width / 320 - 1;
    wrap_frame(0, top, tube->width - 1, top + space_down() - 1);
    shape_rocks();
    sketch_open(line);
    pose.known = 0;
    shown_lives = -1;
    memset(drawn, 0, sizeof drawn);
    return 1;
}

void view_close(void)
{
    tube_close();
}

static void rock(const struct rock *r)
{
    const int *x = rock_x[(int)r->shape][(int)r->size];
    const int *y = rock_y[(int)r->shape][(int)r->size];
    int at_x = pixel_x(r->at.x), at_y = pixel_y(r->at.y), k, next;

    for (k = 0; k < CORNERS; k++) {
        next = (k + 1) % CORNERS;
        sketch_line(at_x + x[k], at_y + y[k], at_x + x[next], at_y + y[next], ROCK_INK);
    }
}

/* Turns the ship's corners; positions in 32nds of a row before scaling. */
static void turn(unsigned angle)
{
    int sin = part(sine(angle), 7), cos = part(cosine(angle), 7), k, right, below;

    pose.known = 1;
    pose.angle = angle;
    for (k = 0; k <= SHIP_CORNERS; k++) {
        right = k < SHIP_CORNERS ? ship_right[k] : 0;
        below = k < SHIP_CORNERS ? ship_down[k] : FLAME_DOWN;
        pose.x[k] = across(part(right * cos + below * sin, 3));
        pose.y[k] = down(part(below * cos - right * sin, 3));
    }
}

static void ship(const struct game *g)
{
    int x = pixel_x(g->ship.x), y = pixel_y(g->ship.y), k, next;

    if (!pose.known || pose.angle != g->angle)
        turn(g->angle);
    for (k = 0; k < SHIP_CORNERS; k++) {
        next = (k + 1) % SHIP_CORNERS;
        sketch_line(x + pose.x[k], y + pose.y[k], x + pose.x[next], y + pose.y[next],
            SHIP_INK);
    }
    if (g->burning)
        sketch_line(x + pose.x[NOTCH], y + pose.y[NOTCH],
            x + pose.x[SHIP_CORNERS], y + pose.y[SHIP_CORNERS], FIRE_INK);
}

/* Short lines flying about where the ship was. */
static void wreck(const struct game *g)
{
    int x = pixel_x(g->ship.x), y = pixel_y(g->ship.y), k, from_x, from_y;
    unsigned r;

    for (k = 0; k < DEBRIS; k++) {
        r = roll();
        from_x = x + across((int)(r & 255) - 128);
        from_y = y + down((int)(r >> 8) - 128);
        sketch_line(from_x, from_y, from_x + (int)(r & 3) - 1, from_y + (int)(r >> 8 & 3) - 1,
            FIRE_INK);
    }
}

static void status(const struct game *g)
{
    char text[24];

    sprintf(text, "%ld", g->score);
    strcat(text, "      ");             /* over the digits of a game before */
    gfx_text(0, 0, text, color(TEXT_INK));
    sprintf(text, "  wave %d ships %d", g->wave, g->lives);   /* over a longer text before */
    gfx_text(tube->columns - (int)strlen(text), 0, text, color(TEXT_INK));
    shown_score = g->score;
    shown_lives = g->lives;
    shown_wave = g->wave;
}

/* Whether the picture of a rock has to follow it now: on its turn, and at
 * once when it appears, breaks or goes. A rock keeps its speed, so another
 * speed in the same place of the table is another rock. */
static int follows(const struct rock *is, const struct rock *was, int index)
{
    return (index & 1) == turn_of || is->live != was->live || is->size != was->size
        || is->shape != was->shape || is->at.dx != was->at.dx || is->at.dy != was->at.dy;
}

/* One group for each rock, each shot and the ship. */
void view_draw(const struct game *g)
{
    int i;

    for (i = 0; i < ROCKS; i++) {
        if (follows(&g->rock[i], &drawn[i], i))
            drawn[i] = g->rock[i];
        if (drawn[i].live)
            rock(&drawn[i]);
        sketch_group();
    }
    turn_of ^= 1;
    for (i = 0; i < SHOTS; i++) {
        if (g->shot[i].life) {
            int x = pixel_x(g->shot[i].at.x), y = pixel_y(g->shot[i].at.y);

            sketch_line(x, y, x + dash, y, SHOT_INK);
        }
        sketch_group();
    }
    if (g->state == FLYING)
        ship(g);
    else if (g->state == WRECKED)
        wreck(g);
    sketch_group();
    sketch_show();
    if (g->score != shown_score || g->lives != shown_lives || g->wave != shown_wave)
        status(g);
}

void view_message(char *text)
{
    gfx_text((tube->columns - (int)strlen(text)) / 2, 12, text, color(TEXT_INK));
}
