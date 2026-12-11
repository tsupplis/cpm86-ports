#define main life_main
#include "life.c"
#undef main

static int blinker(int vertical)
{
    int r, c, expected;
    for (r = 0; r < ROWS; ++r)
        for (c = 0; c < COLS; ++c) {
            expected = vertical ? (c == 4 && r >= 3 && r <= 5)
                                : (r == 4 && c >= 3 && c <= 5);
            if (grid[r][c] != expected) return 0;
        }
    return 1;
}

int main(void)
{
    int r, c, seeds = 0;
    life_init_grid();
    for (r = 0; r < ROWS; ++r)
        for (c = 0; c < COLS; ++c) {
            seeds += grid[r][c];
            if (lastgrid[r][c]) return 1;
        }
    if (!seeds) return 1;
    memset(grid, 0, sizeof(grid));
    grid[4][3] = grid[4][4] = grid[4][5] = 1;
    life_draw_grid();
    if (life_evolve() != 4 || !blinker(1)) return 1;
    life_draw_grid();
    if (life_evolve() != 4 || !blinker(0)) return 1;
    puts("Life checks passed");
    return 0;
}
