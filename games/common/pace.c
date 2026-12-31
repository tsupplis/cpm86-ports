#include "host.h"
#include "pace.h"

#define MOST 4              /* frames made up for; beyond that the game slows down */
#define P_DELAY 141

extern int bdos();

int pace_frames(void)
{
    static unsigned last;
    unsigned due;

    while ((due = host_ticks() - last) == 0)
        if (host_concurrent())
            bdos(P_DELAY, 1);
    last += due;
    return due > MOST ? MOST : (int)due;
}
