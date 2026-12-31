#include "host.h"
#include "swclock.h"

#define MOST 4              /* frames made up for; beyond that the game slows down */
#define P_DELAY 141

extern int bdos();

/* A frame lasts one tick of the 18.2 Hz clock. */
int clock_frames(void)
{
    static unsigned last;
    unsigned due;

    while ((due = host_ticks() - last) == 0)
        if (host_concurrent())
            bdos(P_DELAY, 1);
    last += due;
    return due > MOST ? MOST : (int)due;
}
