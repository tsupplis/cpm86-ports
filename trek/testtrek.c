/* Check the documented navigable galaxy against the mission objective. */
#define main trek_main
#include "trek.c"
#undef main

int main(void)
{
    static game_context_t game;
    int seed, i, r, c, reachable;
    for (seed = 0; seed < 11; ++seed) {
        srand((unsigned int)((unsigned long)seed * 1234567UL + 1UL));
        for (i = 0; i <= seed; ++i) rnd();
        rxy(&game, &game.quad_row, &game.quad_col);
        for (i = 0; i < 6; ++i) game.damage[i] = 3;
        init_game(&game);
        reachable = 0;
        for (r = 0; r < 8; ++r)
            for (c = 0; c < 8; ++c)
                reachable += game.quadrant[r][c] / 100;
        if (reachable != game.total_klingons) return 1;
        for (i = 0; i < 6; ++i)
            if (game.damage[i] != 0) return 1;
    }
    puts("Mission checks passed");
    return 0;
}
