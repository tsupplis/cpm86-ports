/* The outlines of the two ships, read from the tables of the original. */
#ifndef SWSHAPE_H
#define SWSHAPE_H

#define SHAPE_POINTS 20

/* One side of a ship; the other side mirrors it. A point lies `back` steps
 * behind the nose and `out` steps to the side. 64 steps are the 16th part of
 * the width of space, and the nose is 16 steps ahead of the ship's position. */
struct shape {
    int count;
    signed char back[SHAPE_POINTS], out[SHAPE_POINTS];
    char joined[SHAPE_POINTS];      /* a line comes from the point before */
    int tail;                       /* where the exhaust starts, on the axis */
};

void shapes_build(void);
const struct shape *shape_of(int ship);

#endif
