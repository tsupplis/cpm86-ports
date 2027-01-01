#include "keys.h"
#include "lever.h"
#include "rbctl.h"
#include "rubble.h"

static struct lever lever;

/* The cursor keys arrive as w, a, s and d. */
static int typed(int key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';
    switch (key) {
    case 'q': return QUIT;
    case 'a': lever_turn(&lever, TURN_LEFT, TURN_RIGHT); break;
    case 'd': lever_turn(&lever, TURN_RIGHT, TURN_LEFT); break;
    case 'w': lever_burn(&lever, BURN_FRAMES); break;
    case 's':
    case ' ': lever_once(&lever, FIRE); break;
    case 'x': lever_once(&lever, JUMP); break;
    }
    return 0;
}

int controls_read(void)
{
    int key;

    while ((key = keys_read()) != 0)
        if (typed(key) == QUIT)
            return QUIT;
    return lever_frame(&lever, THRUST);
}
