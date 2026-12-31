#include <regs.h>
#include <x86.h>
#include "rksource.h"

/* The EXTRA group descriptor in the base page at the start of DATA. */
#define EXTRA_LENGTH 0x0c   /* last offset */
#define EXTRA_SEGMENT 0x0f

static unsigned segment, position, last;

int group_open(void)
{
    struct SREGS regs;

    segread(&regs);
    segment = peekw(EXTRA_SEGMENT, regs.ds);
    last = peekw(EXTRA_LENGTH, regs.ds);
    position = 0;
    return segment != 0;
}

/* The group is padded with zeros, which end the text. */
int group_next(void)
{
    int c = position < last ? peekb(position, segment) & 255 : 0;

    if (!c)
        return -1;
    ++position;
    return c;
}
