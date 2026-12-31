#include "keys.h"
#include "spacewar.h"
#include "swctl.h"

enum press { PRESS_FIRE, PRESS_LEFT, PRESS_RIGHT, PRESS_THRUST, PRESS_JUMP, PRESSES };

/* The keys of each ship, in the order of enum press. The cursor keys
 * arrive as w, a, s and d. */
static const char keys[SHIPS][PRESSES + 1] = { "sadwx", "kjlim" };

static struct lever {
    int turn;           /* TURN_LEFT, TURN_RIGHT or 0 */
    int burn;           /* frames of thrust left */
    int once;           /* FIRE and HYPERSPACE asked for, for one frame */
} levers[SHIPS];

/* A key that repeats while held must not undo itself: pressing a turn key
 * again changes nothing. */
static void turn(struct lever *l, int way, int other)
{
    l->turn = l->turn == other ? 0 : way;
}

static void press(struct lever *l, enum press p)
{
    switch (p) {
    case PRESS_FIRE: l->once |= FIRE; break;
    case PRESS_LEFT: turn(l, TURN_LEFT, TURN_RIGHT); break;
    case PRESS_RIGHT: turn(l, TURN_RIGHT, TURN_LEFT); break;
    case PRESS_THRUST: l->burn = BURN_FRAMES; break;
    case PRESS_JUMP: l->once |= HYPERSPACE; break;
    default: break;
    }
}

static int typed(int key)
{
    int ship, p;

    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';
    if (key == 'q')
        return QUIT;
    for (ship = 0; ship < SHIPS; ship++)
        for (p = 0; p < PRESSES; p++)
            if (key == keys[ship][p])
                press(&levers[ship], (enum press)p);
    return 0;
}

static int frame(struct lever *l)
{
    int controls = l->turn | l->once;

    l->once = 0;
    if (l->burn) {
        l->burn--;
        controls |= THRUST;
    }
    return controls;
}

int controls_read(void)
{
    int key, first;

    while ((key = keys_read()) != 0)
        if (typed(key) == QUIT)
            return QUIT;
    first = frame(&levers[0]);
    return CONTROLS(first, frame(&levers[1]));
}
