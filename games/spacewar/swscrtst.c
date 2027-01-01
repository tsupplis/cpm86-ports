/* Host test of the square of space on a 320 x 200 screen: 240 pixels wide
 * from column 40, 192 high from row 4. */
#include <assert.h>
#include <stdio.h>
#include "gfx.h"
#include "swscreen.h"
#include "tube.h"

#define LEFT 40
#define RIGHT 279
#define TOP 4
#define BOTTOM 195

static int drawn[8][4], lines;

const struct tube *tube_open(enum tube_detail detail, int reduced)
{
    static const struct tube tube = { 0, 320, 200, 40, 16 };

    (void)detail;
    (void)reduced;
    return &tube;
}

int tube_color(const struct tube *tube, const unsigned char *sixteen,
               const unsigned char *four, int ink)
{
    (void)tube;
    (void)four;
    return sixteen[ink];
}

void tube_close(void)
{
}

void gfx_line(int x0, int y0, int x1, int y1, int color)
{
    (void)color;
    drawn[lines][0] = x0;
    drawn[lines][1] = y0;
    drawn[lines][2] = x1;
    drawn[lines][3] = y1;
    lines++;
}

void gfx_text(int col, int row, char *text, int color)
{
    (void)col;
    (void)row;
    (void)text;
    (void)color;
}

static int has(int x0, int y0, int x1, int y1)
{
    int i;

    for (i = 0; i < lines; i++)
        if (drawn[i][0] == x0 && drawn[i][1] == y0 && drawn[i][2] == x1 && drawn[i][3] == y1)
            return 1;
    return 0;
}

static void line(int x0, int y0, int x1, int y1)
{
    lines = 0;
    screen_line(x0, y0, x1, y1, NEEDLE_INK);
}

int main(void)
{
    assert(screen_open(2, 0));
    assert(screen_x(-32767 - 1) == LEFT && screen_x(32767) == RIGHT);
    assert(screen_y(32767) == TOP && screen_y(-32767 - 1) == BOTTOM);
    assert(screen_x(0) == 160 && screen_y(0) == 99);

    line(100, 50, 120, 60);                     /* inside: as it is */
    assert(lines == 1 && has(100, 50, 120, 60));
    line(270, 50, 289, 50);                     /* over the right edge by 10 */
    assert(lines == 2 && has(270, 50, RIGHT, 50) && has(LEFT, 50, LEFT + 9, 50));
    line(35, 50, 45, 50);                       /* over the left edge by 5 */
    assert(lines == 2 && has(LEFT, 50, 45, 50) && has(RIGHT - 4, 50, RIGHT, 50));
    line(100, 190, 100, 199);                   /* over the bottom by 4 */
    assert(lines == 2 && has(100, 190, 100, BOTTOM) && has(100, TOP, 100, TOP + 3));
    line(30, 50, 30, 50);                       /* a point left of the square */
    assert(lines == 1 && has(270, 50, 270, 50));
    line(285, 2, 285, 2);                       /* a point beyond the corner */
    assert(lines == 1 && has(45, 194, 45, 194));
    line(270, 100, 290, 120);                   /* a slope is cut at the edge */
    assert(lines == 2 && has(270, 100, RIGHT, 109) && has(LEFT, 110, LEFT + 10, 120));
    puts("PASS spacewar screen");
    return 0;
}
