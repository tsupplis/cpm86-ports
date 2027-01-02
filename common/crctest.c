/* Print the checksum of "123456789", of every byte value, of nothing, and of
 * every byte value added in two parts. */
#include <stdio.h>
#include "crc32.h"

static void show(const char *first, unsigned count, const char *second, unsigned rest)
{
    unsigned long crc = ~0UL;
    crc32_add(&crc, first, count);
    crc32_add(&crc, second, rest);
    printf("%08lx\n", ~crc);
}

int main(void)
{
    static char every[256];
    int i;
    for (i = 0; i < 256; ++i)
        every[i] = i;
    show("123456789", 9, "", 0);
    show(every, 256, "", 0);
    show("", 0, "", 0);
    show(every, 129, every + 129, 127);
    return 0;
}
