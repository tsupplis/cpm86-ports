/* Checks the lever on the host. */
#include <assert.h>
#include <stdio.h>
#include "lever.h"

enum { LEFT = 1, RIGHT = 2, THRUST = 4, FIRE = 8 };

int main(void)
{
    static struct lever l;

    assert(lever_frame(&l, THRUST) == 0);
    lever_turn(&l, LEFT, RIGHT);
    lever_turn(&l, LEFT, RIGHT);                /* a repeating key */
    assert(lever_frame(&l, THRUST) == LEFT && lever_frame(&l, THRUST) == LEFT);
    lever_turn(&l, RIGHT, LEFT);                /* the other key stops the turn */
    assert(lever_frame(&l, THRUST) == 0);
    lever_turn(&l, RIGHT, LEFT);
    assert(lever_frame(&l, THRUST) == RIGHT);
    lever_once(&l, FIRE);
    assert(lever_frame(&l, THRUST) == (RIGHT | FIRE));
    assert(lever_frame(&l, THRUST) == RIGHT);
    lever_burn(&l, 2);
    assert(lever_frame(&l, THRUST) == (RIGHT | THRUST));
    lever_burn(&l, 2);                          /* a new press starts again */
    assert(lever_frame(&l, THRUST) == (RIGHT | THRUST));
    assert(lever_frame(&l, THRUST) == (RIGHT | THRUST));
    assert(lever_frame(&l, THRUST) == RIGHT);
    puts("PASS lever");
    return 0;
}
