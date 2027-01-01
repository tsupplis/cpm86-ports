#include <stdio.h>
#include <x86.h>
#include "util.h"
#include "host.h"

#define BIOS_DATA 0x40
#define CRT_PORT 0x63
#define TICKS 0x6c
#define CPM86_1 0x22
#define CONCURRENT 5    /* ostype() bits of the Concurrent family */
#define P_DELAY 141

extern int bdos();

unsigned host_ticks(void)
{
    return peekw(TICKS, BIOS_DATA);
}

int host_color(void)
{
    return peekw(CRT_PORT, BIOS_DATA) == 0x3d4;
}

int host_concurrent(void)
{
    return osver() >= 0x30 && (ostype() & CONCURRENT) != 0;
}

void host_idle(void)
{
    if (host_concurrent())
        bdos(P_DELAY, 1);
}

int host_output_eats_keys(void)
{
    return osver() == CPM86_1;
}
