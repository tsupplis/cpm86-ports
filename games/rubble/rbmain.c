/* Start-up: the options, the screen and the game loop. */
#include <stdio.h>
#include "host.h"
#include "keys.h"
#include "pace.h"
#include "rbctl.h"
#include "rbview.h"
#include "rubble.h"

static struct game game;

static int is_option(char *text, int letter)
{
    return text[0] == '-' && (text[1] & 0x5f) == letter && !text[2];
}

/* Until the player quits. After the last ship the fire key starts again.
 * A slow machine draws fewer frames, not slower ones. */
static void play(void)
{
    int frames, controls, over = 0;

    for (;;) {
        for (frames = pace_frames(); frames; frames--) {
            controls = controls_read();
            if (controls == QUIT)
                return;
            if (over && (controls & FIRE)) {
                view_message("                    ");
                game_start(&game, host_ticks());
            }
            game_step(&game, controls);
        }
        view_draw(&game);
        if (game.state == OVER && !over)
            view_message("GAME OVER - FIRE");
        over = game.state == OVER;
    }
}

static int is_doubled(char *text, int letter)
{
    return text[0] == '-' && (text[1] & 0x5f) == letter && (text[2] & 0x5f) == letter
        && !text[3];
}

int main(int argc, char **argv)
{
    enum tube_detail detail = TUBE_640X350;
    int reduced = 0;

    if (argc == 2 && is_option(argv[1], 'C'))
        reduced = 1;
    else if (argc == 2 && is_option(argv[1], 'L'))
        detail = TUBE_640X200;
    else if (argc == 2 && is_doubled(argv[1], 'L'))
        detail = TUBE_320X200;
    else if (argc > 1) {
        puts("Usage: RUBBLE [-L|-LL|-C]");
        return 1;
    }
    keys_open();
    if (!view_open(detail, reduced)) {
        keys_close();
        puts("Rubble needs a graphics display.");
        return 1;
    }
    game_start(&game, host_ticks());
    play();
    keys_close();
    view_close();
    printf("Rubble: wave %d, score %ld.\n", game.wave, game.score);
    return 0;
}
