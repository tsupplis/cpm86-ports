#include "keys.h"
#include "rbctl.h"
#include "rubble.h"

static int turning;         /* TURN_LEFT, TURN_RIGHT or 0 */
static int burn;            /* frames of thrust left */
static int once;            /* FIRE and JUMP asked for, for one frame */

/* A key that repeats while held must not undo itself: pressing a turn key
 * again changes nothing. */
static void turn(int way, int other)
{
    turning = turning == other ? 0 : way;
}

/* The cursor keys arrive as w, a, s and d. */
static int typed(int key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';
    switch (key) {
    case 'q': return QUIT;
    case 'a': turn(TURN_LEFT, TURN_RIGHT); break;
    case 'd': turn(TURN_RIGHT, TURN_LEFT); break;
    case 'w': burn = BURN_FRAMES; break;
    case 's':
    case ' ': once |= FIRE; break;
    case 'x': once |= JUMP; break;
    }
    return 0;
}

int controls_read(void)
{
    int key, controls;

    while ((key = keys_read()) != 0)
        if (typed(key) == QUIT)
            return QUIT;
    controls = turning | once;
    once = 0;
    if (burn) {
        burn--;
        controls |= THRUST;
    }
    return controls;
}
