/* Forward differences keep the inner loop to additions on an 8088.
 * Emit the supplied endpoint exactly, including on chained BR curves. */
#include "bezier.h"

#define STEPS 32

typedef struct {
    double value, first, second, third;
} axis_t;

static void start(axis_t *v, double p, double q, double r, double s)
{
    double h = 1.0 / STEPS;
    double a = (s - p + 3.0 * (q - r)) * h * h * h;
    double b = 3.0 * (p - 2.0 * q + r) * h * h;

    v->value = p;
    v->first = a + b + 3.0 * (q - p) * h;
    v->second = 6.0 * a + 2.0 * b;
    v->third = 6.0 * a;
}

static double advance(axis_t *v)
{
    v->value += v->first;
    v->first += v->second;
    v->second += v->third;
    return v->value;
}

void bezier(void *pen, step_t step, double x, double y, const double *a)
{
    axis_t u, v;
    int i;

    start(&u, x, a[0], a[2], a[4]);
    start(&v, y, a[1], a[3], a[5]);
    for (i = 1; i < STEPS; ++i)
        step(pen, advance(&u), advance(&v));
    step(pen, a[4], a[5]);
}
