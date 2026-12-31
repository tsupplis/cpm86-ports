#include "rkclock.h"
#include "rkhost.h"
#include "rock.h"

#define TICKS_PER_STEP (18 / STEPS_PER_SECOND)   /* of the 18.2 Hz clock */
#define P_DELAY 141

extern int bdos();

/* A late step is not made up for. */
void clock_wait(void)
{
    static unsigned last;

    while (host_ticks() - last < TICKS_PER_STEP)
        if (host_concurrent())
            bdos(P_DELAY, 1);
    last = host_ticks();
}
