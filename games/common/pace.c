#include "host.h"
#include "pace.h"

#define MOST 4              /* frames made up for; beyond that the game slows down */

int pace_frames(void)
{
    static unsigned last;
    static int running;
    unsigned due;

    if (!running) {             /* the first frame is due a tick from now */
        last = host_ticks();
        running = 1;
    }
    while ((due = host_ticks() - last) == 0)
        host_idle();
    last += due;
    return due > MOST ? MOST : (int)due;
}
