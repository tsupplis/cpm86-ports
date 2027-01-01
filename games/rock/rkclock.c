#include "rkclock.h"
#include "pace.h"
#include "rock.h"

#define FRAMES_PER_STEP (18 / STEPS_PER_SECOND)  /* of the 18.2 Hz clock */

/* A late step is not made up for. */
void clock_wait(void)
{
    int frames = 0;

    while (frames < FRAMES_PER_STEP)
        frames += pace_frames();
}
