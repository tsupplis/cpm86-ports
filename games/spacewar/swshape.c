#include "swshape.h"

#define WORDS 7
#define RAW 48              /* steps in an outline, at most */

/* Six octal digits a word, first digit first: 0 and 1 step back, 2 out,
 * 3 back and out, 4 in, 5 back and in; the first 6 marks a point and the
 * second returns to it. */
static const long table[2][WORDS] = {
    { 0111131L, 0111111L, 0111111L, 0111163L, 0311111L, 0146111L, 0111114L },
    { 0013113L, 0113111L, 0116313L, 0131111L, 0161151L, 0111633L, 0365114L }
};
static const signed char step_back[6] = { 1, 1, 0, 1, 0, 1 };
static const signed char step_out[6] = { 0, 0, 1, 1, -1, -1 };

static struct shape shapes[2];
static signed char back[RAW], out[RAW];
static char joined[RAW];
static int raw;

static void note(int b, int o, int join)
{
    back[raw] = b;
    out[raw] = o;
    joined[raw++] = join;
}

static void trace(const long *words)
{
    int w, shift, code, b = 0, o = 0, marked = 0, mark_b = 0, mark_o = 0;

    raw = 0;
    note(0, 0, 0);
    for (w = 0; w < WORDS; w++)
        for (shift = 15; shift >= 0; shift -= 3) {
            code = (int)(words[w] >> shift) & 7;
            if (code < 6) {
                b += step_back[code];
                o += step_out[code];
                note(b, o, 1);
            } else if (!marked) {
                marked = 1;
                mark_b = b;
                mark_o = o;
            } else {
                marked = 0;
                note(b = mark_b, o = mark_o, 0);
            }
        }
}

/* Point k is within half a step of the line from point a to point e. */
static int close_to(int a, int e, int k)
{
    long x = back[e] - back[a], y = out[e] - out[a];
    long cross = x * (out[k] - out[a]) - y * (back[k] - back[a]);

    return 4 * cross * cross <= x * x + y * y;
}

static int straight(int a, int e)
{
    int k;

    for (k = a + 1; k < e; k++)
        if (!close_to(a, e, k))
            return 0;
    return 1;
}

/* Keeps the points where the outline leaves a straight line by more than
 * half a step. */
static void keep(struct shape *s)
{
    int a = 0, e;

    s->count = 0;
    while (a < raw && s->count < SHAPE_POINTS) {
        s->back[s->count] = back[a];
        s->out[s->count] = out[a];
        s->joined[s->count++] = joined[a];
        if (a + 1 == raw || !joined[a + 1]) {
            a++;
            continue;
        }
        for (e = a + 1; e + 1 < raw && joined[e + 1] && straight(a, e + 1); e++)
            ;
        a = e;
    }
    s->tail = back[raw - 1];
}

void shapes_build(void)
{
    int ship;

    for (ship = 0; ship < 2; ship++) {
        trace(table[ship]);
        keep(&shapes[ship]);
    }
}

const struct shape *shape_of(int ship)
{
    return &shapes[ship];
}
