#include <string.h>
#include "slart.h"

/* Each pixel is a hexadecimal color digit, a dot where the ground shows, or
 * glass, x to z: a color when dry and another when wet. */
#define GLASS 'x'
static unsigned char dry_glass[] = {0, 0, 8}, wet_glass[] = {11, 9, 9};

static char *boulder[SIDE] = {
    "........................", "........00000000........",
    "......00FFFF777700......", ".....0FFFFF77777770.....",
    "....0FFFFF7777777770....", "...0FFFFF777777777780...",
    "..0FFFFF77777777778780..", "..0FFFF777777777787870..",
    ".0FFFF77777777778787870.", ".0FFF777777777787878780.",
    ".0FF7777777777878787870.", ".0F77777777778787878780.",
    ".0777777777787878787880.", ".0777777777878787878880.",
    ".0777777778787878788880.", ".0777777787878787888880.",
    "..07777787878787888880..", "..07777878787878888880..",
    "...077878787878888880...", "....0878787878888880....",
    ".....08787878888880.....", "......007878888800......",
    "........00000000........", "........................"
};

static char *valve[SIDE] = {
    "........................", "........................",
    "........................", ".........000000.........",
    ".......00CCCCCC00.......", "......0CCCCCCCC440......",
    ".....0CCCCCCCC44440.....", "....0CCCCC0CC0444440....",
    "....0CCC000C40004440....", "...0CCCC0004400044440...",
    "...0CCC000EEEE0004440...", "...0CCCCC4EEEE4444440...",
    "...0CCCC44EEEE4444440...", "...0CCC000EEEE0004440...",
    "...0CC440004400044440...", "....0444000440004440....",
    "....0444440440444440....", ".....04444444444440.....",
    "......044444444440......", ".......0044444400.......",
    ".........000000.........", "........................",
    "........................", "........................"
};

static char *drain[SIDE] = {
    "........................", ".........000000.........",
    "......000FFFFFF000......", ".....00FFFFFFFFFF00.....",
    "....0FFFFFFFFFFFFF80....", "...0FFFF33003300F8880...",
    "..00FFF033003300388800..", "..0FFF0033003300338880..",
    "..0FF30033003300330880..", ".0FFF300330033003308880.",
    ".0FFF300330033003308880.", ".0FFF300330033003308880.",
    ".0FFF300330033003308880.", ".0FFF300330033003308880.",
    ".0FFF300330033003308880.", "..0FF30033003300330880..",
    "..0FFF0033003300338880..", "..00F88033003300388800..",
    "...088883300330088880...", "....0888888888888880....",
    ".....00888888888800.....", "......000888888000......",
    ".........000000.........", "........................"
};

static char *tank[SIDE] = {
    "........................", "........................",
    "...000000000000000000...", "...0FFFFFFFFFFFFFFFF0...",
    "...0FFFFFFFFFFFFFFFF0...", "...07xxxxxxxxxxxxxx70...",
    "...07xxxxxxxxxxxxxx70...", "...07xxxxxxxxxxxxxx70...",
    "...07xxxxxxxxxxxxxx70...", "...07yyzyyyzyyyzyyy70...",
    "...07yzyyyzyyyzyyyz70...", "...07zyyyzyyyzyyyzy70...",
    "...07yyyzyyyzyyyzyy70...", "...07yyzyyyzyyyzyyy70...",
    "...07yzyyyzyyyzyyyz70...", "...07zyyyzyyyzyyyzy70...",
    "...07yyyzyyyzyyyzyy70...", "...07yyzyyyzyyyzyyy70...",
    "...07yzyyyzyyyzyyyz70...", "...088888888888888880...",
    "...088888888888888880...", "...000000000000000000...",
    "........................", "........................"
};

/* CGA has black, cyan, magenta and white. */
static unsigned char cga_ink[16] = {
    0, 1, 1, 1, 2, 2, 2, 3, 0, 1, 1, 1, 2, 2, 3, 3
};

/* A pipe is the same section all along: PIPE pixels from its light side to its
 * dark one, and one more on both sides of the two collars. CGA has its own
 * section, whose colors are not translated. */
#define PIPE 12
#define PIPE_LEFT ((SIDE - PIPE) / 2)
#define PIPE_RIGHT (PIPE_LEFT + PIPE)           /* beyond the pipe */
#define COLLAR 2                /* pixels along the pipe */
#define COLLAR_LEFT (PIPE_LEFT - 1)
#define COLLAR_RIGHT (SIDE - COLLAR_LEFT)       /* beyond the collar */
#define CHANNEL_LEFT (PIPE_LEFT + 3)
#define CHANNEL_RIGHT (SIDE - CHANNEL_LEFT)     /* beyond the water */

struct section {
    char *dry, *wet, *collar;   /* collar: only its ends count */
};
static struct section sections[2] = {
    {"0F7800008780", "0F79BB991780", "0F77......7780"},
    {"033000000330", "033111111330", "0333......3330"}
};

static unsigned char dry[KINDS][SIDE][SIDE];
static unsigned char wet[SOURCE_LEFT + 1][SIDE][SIDE];
static int reduced;

/* 64 times the cotangent of the angle that a bend turns in a stage. */
static int cotangents[STAGES] = {
    0, 486, 239, 155, 111, 83, 64, 49, 37, 27, 17, 8
};

static int digit(int c)
{
    return c <= '9' ? c - '0' : c - 'A' + 10;
}

/* The colors at each pixel across a pipe, outside and inside its collars. */
static signed char dry_pipe[2][SIDE], wet_pipe[2][SIDE];

#define BESIDE (-1)             /* the ground shows */

static void build_pipe(void)
{
    struct section *s = &sections[reduced];
    int i;

    memset(dry_pipe, BESIDE, sizeof(dry_pipe));
    memset(wet_pipe, BESIDE, sizeof(wet_pipe));
    for (i = PIPE_LEFT; i < PIPE_RIGHT; ++i) {
        dry_pipe[0][i] = dry_pipe[1][i] = digit(s->dry[i - PIPE_LEFT]);
        wet_pipe[0][i] = wet_pipe[1][i] = digit(s->wet[i - PIPE_LEFT]);
    }
    for (i = COLLAR_LEFT; i < COLLAR_RIGHT; ++i)
        if (i < CHANNEL_LEFT || i >= CHANNEL_RIGHT)
            dry_pipe[1][i] = wet_pipe[1][i] = digit(s->collar[i - COLLAR_LEFT]);
}

static int ground_color(int x, int y)
{
    int speck = (x * x + 3 * y * y + 5 * x * y + 7 * x) % 41;

    if (reduced)
        return (x == SIDE - 1 || y == SIDE - 1) && (x + y) % 4 == 1 ? 2 : 0;
    if (x == SIDE - 1 || y == SIDE - 1 || speck == 19)
        return 0;
    return speck == 5 ? 4 : 6;
}

/* Set a pixel of both pictures, or only of the dry one if there is no other. */
static void set(int kind, int x, int y, int color, int wet_color)
{
    if (color == BESIDE)
        return;
    dry[kind][y][x] = color;
    if (kind <= SOURCE_LEFT)
        wet[kind][y][x] = wet_color;
}

/* The ground is worked out once: a multiplication is slow on an 8088. */
static void draw_grounds(void)
{
    int x, y, kind;

    for (y = 0; y < SIDE; ++y)
        for (x = 0; x < SIDE; ++x)
            dry[GROUND][y][x] = ground_color(x, y);
    for (kind = GROUND + 1; kind < KINDS; ++kind)
        memcpy(dry[kind], dry[GROUND], sizeof(dry[GROUND]));
    for (kind = GROUND; kind <= SOURCE_LEFT; ++kind)
        memcpy(wet[kind], dry[GROUND], sizeof(dry[GROUND]));
}

/* A straight pipe over the pixels from first up to, but without, end. */
static void draw_straight(int kind, int across, int first, int end)
{
    int along, i, collar;

    for (along = first; along < end; ++along) {
        collar = along < COLLAR || along >= SIDE - COLLAR;
        for (i = COLLAR_LEFT; i < COLLAR_RIGHT; ++i) {
            if (across)
                set(kind, along, i, dry_pipe[collar][i], wet_pipe[collar][i]);
            else
                set(kind, i, along, dry_pipe[collar][i], wet_pipe[collar][i]);
        }
    }
}

#define BENDS_RIGHT(kind) ((kind) == RIGHT_DOWN || (kind) == UP_RIGHT)
#define BENDS_DOWN(kind) ((kind) == RIGHT_DOWN || (kind) == LEFT_DOWN)

/* A quarter of a ring around the corner between the two open sides. u and v
 * are the distances from it. The light comes from the top left. square is four
 * times the squared radius of a pixel, and outer that of the next radius, both
 * kept up by addition. */
static void draw_bend(int kind)
{
    int right = BENDS_RIGHT(kind), down = BENDS_DOWN(kind);
    int u, v, radius, i, collar, square, outer;

    for (v = 0; v < SIDE; ++v) {
        radius = 0;
        outer = 4;
        square = 1 + (2 * v + 1) * (2 * v + 1);
        for (u = 0; u < SIDE; square += 8 * ++u) {
            while (outer <= square)
                outer += 8 * ++radius + 4;
            if (radius >= COLLAR_RIGHT)
                break;
            i = (v > u ? down : right) ? SIDE - 1 - radius : radius;
            collar = u < COLLAR || v < COLLAR;
            set(kind, right ? SIDE - 1 - u : u, down ? SIDE - 1 - v : v,
                dry_pipe[collar][i], wet_pipe[collar][i]);
        }
    }
}

static int translate(int color)
{
    return reduced ? cga_ink[color] : color;
}

/* flip: exchange the axes */
static void draw_picture(int kind, char **rows, int flip)
{
    int x, y, c, color;

    for (y = 0; y < SIDE; ++y)
        for (x = 0; x < SIDE; ++x) {
            c = flip ? rows[x][y] : rows[y][x];
            if (c == '.')
                continue;
            if (c >= GLASS)
                set(kind, x, y, translate(dry_glass[c - GLASS]),
                    translate(wet_glass[c - GLASS]));
            else {
                color = translate(digit(c));
                set(kind, x, y, color, color);
            }
        }
}

static void draw_source(int kind)
{
    int across = kind == SOURCE_LEFT || kind == SOURCE_RIGHT;
    int forward = kind == SOURCE_RIGHT || kind == SOURCE_DOWN;

    draw_straight(kind, across, forward ? SIDE / 2 : 0, forward ? SIDE : SIDE / 2);
    draw_picture(kind, valve, 0);
}

void art_build(int cga)
{
    int kind;

    reduced = cga;
    build_pipe();
    draw_grounds();
    draw_straight(ACROSS, 1, 0, SIDE);
    draw_straight(UPDOWN, 0, 0, SIDE);
    draw_straight(CROSSING, 0, 0, SIDE);
    draw_straight(CROSSING, 1, 0, SIDE);
    for (kind = RIGHT_DOWN; kind <= UP_LEFT; ++kind)
        draw_bend(kind);
    draw_straight(TANK_ACROSS, 1, 0, SIDE);
    draw_picture(TANK_ACROSS, tank, 0);
    draw_straight(TANK_UPDOWN, 0, 0, SIDE);
    draw_picture(TANK_UPDOWN, tank, 1);
    for (kind = SOURCE_UP; kind <= SOURCE_LEFT; ++kind)
        draw_source(kind);
    draw_picture(BOULDER, boulder, 0);
    draw_picture(DRAIN, drain, 0);
}

/* How much of a length is wet when the water came from its far end or not. */
static void span(int length, int from_end, int *first, int *end)
{
    *first = from_end ? SIDE - length : 0;
    *end = from_end ? SIDE : length;
}

/* The wet pixels of row y of a bend. The front is a line that turns around the
 * corner between the open sides. */
static void bend_span(int kind, const struct stream *s, int y, int *first, int *end)
{
    int right = BENDS_RIGHT(kind), v = BENDS_DOWN(kind) ? SIDE - 1 - y : y;
    int upright = s->from == UP || s->from == DOWN, limit;

    if (s->stage == STAGES) {
        span(SIDE, 0, first, end);
        return;
    }
    limit = ((2 * v + 1) * cotangents[upright ? s->stage : STAGES - s->stage] + 64) / 128;
    if (limit > SIDE)
        limit = SIDE;
    if (upright)                /* wet from the limit on, away from the corner */
        span(SIDE - limit, !right, first, end);
    else
        span(limit, right, first, end);
}

static void stream_span(int kind, const struct stream *s, int y, int *first, int *end)
{
    int length = s->stage * (SIDE / STAGES);

    *first = *end = 0;
    if (kind >= RIGHT_DOWN && kind <= UP_LEFT)
        bend_span(kind, s, y, first, end);
    else if (s->from == LEFT || s->from == RIGHT) {
        if (kind != CROSSING || (y >= PIPE_LEFT && y < PIPE_RIGHT))
            span(length, s->from == RIGHT, first, end);
    } else if ((s->from == UP ? y : SIDE - 1 - y) < length &&
               (kind != CROSSING || y < PIPE_LEFT || y >= PIPE_RIGHT))
        span(SIDE, 0, first, end);      /* the pipe across covers the middle */
}

void art_row(unsigned char *pixels, int kind, const struct stream *stream, int y)
{
    int i, first, end;

    memcpy(pixels, dry[kind][y], SIDE);
    for (i = 0; stream && i < STREAMS; ++i)
        if (stream[i].stage) {
            stream_span(kind, &stream[i], y, &first, &end);
            memcpy(pixels + first, wet[kind][y] + first, end - first);
        }
}
