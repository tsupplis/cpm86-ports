/* Host test of the controls, with a console that types a script. */
#include <assert.h>
#include <stdio.h>
#include "keys.h"
#include "rbctl.h"
#include "rubble.h"

static const char *script;      /* a dot ends the keys of a frame */

int keys_read(void)
{
    int c = *script ? *script++ : 0;

    return c == '.' ? 0 : c;
}

static void expect(const char *typed, int controls)
{
    script = typed;
    assert(controls_read() == controls);
}

int main(void)
{
    int i;

    expect("a.", TURN_LEFT);            /* a turn goes on */
    expect(".", TURN_LEFT);
    expect("A.", TURN_LEFT);            /* a repeating key changes nothing */
    expect("d.", 0);                    /* the opposite key stops it */
    expect("d.", TURN_RIGHT);
    expect("a.", 0);
    expect("w.", THRUST);               /* a burn lasts BURN_FRAMES */
    for (i = 1; i < BURN_FRAMES; i++)
        expect(".", THRUST);
    expect(".", 0);
    expect("s.", FIRE);                 /* one shot for each press */
    expect(".", 0);
    expect(" x.", FIRE | JUMP);
    expect(".", 0);
    script = "wq.";
    assert(controls_read() == QUIT);
    puts("PASS rubble controls");
    return 0;
}
