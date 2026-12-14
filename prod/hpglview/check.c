/* Record the actual projected lines for emu2 without switching modes. */
#include <stdio.h>
#include "screen.h"

int screen_open(int cga, int *width, int *height)
{
    *width = 640;
    *height = cga ? 200 : 480;
    return 1;
}

void screen_line(int x0, int y0, int x1, int y1, const ink_t *pen)
{
    printf("%d %d %d %d %d\n", pen->number, x0, y0, x1, y1);
}

int screen_cancel(void) { return 0; }
void screen_wait(void) {}
void screen_close(void) {}
