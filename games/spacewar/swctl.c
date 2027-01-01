#include "keys.h"
#include "lever.h"
#include "spacewar.h"
#include "swctl.h"

enum press { PRESS_FIRE, PRESS_LEFT, PRESS_RIGHT, PRESS_THRUST, PRESS_JUMP, PRESSES };

/* The keys of each ship, in the order of enum press. The cursor keys
 * arrive as w, a, s and d. */
static const char keys[SHIPS][PRESSES + 1] = { "sadwx", "kjlim" };

static struct lever levers[SHIPS];

static void press(struct lever *l, enum press p)
{
    switch (p) {
    case PRESS_FIRE: lever_once(l, FIRE); break;
    case PRESS_LEFT: lever_turn(l, TURN_LEFT, TURN_RIGHT); break;
    case PRESS_RIGHT: lever_turn(l, TURN_RIGHT, TURN_LEFT); break;
    case PRESS_THRUST: lever_burn(l, BURN_FRAMES); break;
    case PRESS_JUMP: lever_once(l, HYPERSPACE); break;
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

int controls_read(void)
{
    int key, first;

    while ((key = keys_read()) != 0)
        if (typed(key) == QUIT)
            return QUIT;
    first = lever_frame(&levers[0], THRUST);
    return CONTROLS(first, lever_frame(&levers[1], THRUST));
}
