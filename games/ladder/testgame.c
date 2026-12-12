#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ladder.h"

static void test_map(void)
{
    game_t game;
    int y;
    for (y = 0; y < ROWS; ++y)
        assert(strlen(easy_street[y]) <= COLS);
    game_start(&game, 0);
    assert(game.player.x == 5 && game.player.y == 18);
    assert(game.dispenser.x == 39 && game.dispenser.y == 0);
    assert(game.field[18][5] == ' ');
}

/* Play an entire route with moving rocks. Each command is followed by
 * the number of unassisted ticks for which that movement continues. */
static void test_route(void)
{
    static const struct {
        action_t command;
        int coast;
    } route[] = {
        {RIGHT,49}, {JUMP,1}, {UP,1}, {LEFT,8}, {JUMP,22}, {JUMP,6},
        {JUMP,1}, {UP,1}, {RIGHT,8}, {JUMP,1}, {UP,1}, {LEFT,8},
        {JUMP,1}, {UP,1}, {RIGHT,38}, {JUMP,1}
    };
    game_t game;
    result_t result = PLAYING;
    unsigned i;
    int tick;
    game_start(&game, 0);
    for (i = 0; i < sizeof(route) / sizeof(route[0]); ++i)
        for (tick = 0; tick <= route[i].coast; ++tick) {
            assert(result == PLAYING);
            result = game_step(&game, tick ? KEEP : route[i].command);
        }
    assert(result == WON);
    assert(game.player.x == 57 && game.player.y == 0);
    assert(game.score >= game.bonus);
}

static void test_jump_direction(void)
{
    game_t game;
    game_start(&game, 0);
    assert(game_step(&game, RIGHT | JUMP) == PLAYING);
    assert(game.player.x == 6 && game.player.y == 17);

    game_start(&game, 0);
    assert(game_step(&game, RIGHT) == PLAYING);
    assert(game_step(&game, LEFT | JUMP) == PLAYING);
    assert(game.player.x == 5 && game.player.y == 17);
}

static void test_collision(void)
{
    game_t game;
    game_start(&game, 0);
    /* A rock and player crossing between ticks still collide. */
    game.rock[0].pos.x = 6;
    game.rock[0].pos.y = 18;
    game.rock[0].dx = -1;
    game.rock[0].delay = 0;
    assert(game_step(&game, RIGHT) == HIT);
}

int main(void)
{
    test_map();
    test_route();
    test_jump_direction();
    test_collision();
    puts("PASS Ladder map, Easy Street winning route, directional jumps and crossing collision");
    return 0;
}
