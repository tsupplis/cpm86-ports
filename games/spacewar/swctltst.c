/* Host test of the controls, with a console that types a script. */
#include <assert.h>
#include <stdio.h>
#include "keys.h"
#include "spacewar.h"
#include "swctl.h"

static const char *script;      /* a dot ends the keys of a frame */

int keys_read(void)
{
    int c = *script ? *script++ : 0;

    return c == '.' ? 0 : c;
}

static void expect(const char *typed, int first, int second)
{
    script = typed;
    assert(controls_read() == CONTROLS(first, second));
}

int main(void)
{
    int i;

    expect("a.", TURN_LEFT, 0);         /* a turn goes on */
    expect(".", TURN_LEFT, 0);
    expect("a.", TURN_LEFT, 0);         /* a repeating key changes nothing */
    expect("d.", 0, 0);                 /* the opposite key stops it */
    expect(".", 0, 0);
    expect("d.", TURN_RIGHT, 0);
    expect("aa.", TURN_LEFT, 0);        /* stop, then the other way */
    expect("d.", 0, 0);
    expect("w.", THRUST, 0);            /* a burn lasts BURN_FRAMES */
    for (i = 1; i < BURN_FRAMES; i++)
        expect(".", THRUST, 0);
    expect(".", 0, 0);
    expect("w.", THRUST, 0);
    expect("w.", THRUST, 0);            /* and starts again from a new press */
    for (i = 1; i < BURN_FRAMES; i++)
        expect(".", THRUST, 0);
    expect(".", 0, 0);
    expect("s.", FIRE, 0);              /* one torpedo */
    expect(".", 0, 0);
    expect("x.", HYPERSPACE, 0);        /* one jump */
    expect(".", 0, 0);
    expect("JK.", 0, TURN_LEFT | FIRE);
    expect("lS.", FIRE, 0);
    expect("lm.", 0, HYPERSPACE);       /* a jump while turning */
    expect(".", 0, TURN_RIGHT);
    expect("ji.", 0, THRUST);
    script = "aq.";
    assert(controls_read() == QUIT);
    puts("PASS spacewar controls");
    return 0;
}
