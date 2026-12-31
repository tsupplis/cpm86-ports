/* Start-up: the options, the screen and the game loop. */
#include <stdio.h>
#include "host.h"
#include "keys.h"
#include "pace.h"
#include "spacewar.h"
#include "swctl.h"
#include "swscreen.h"
#include "swstars.h"
#include "swview.h"

struct options {
    int coarse;         /* 0, or 1 for -L and 2 for -LL */
    int reduced;
    int switches;
};

static struct game game;

/* The switches that are on, as digits: 25 for 2 and 5. */
static int switches(char *digits, int *set)
{
    *set = 0;
    for (; *digits; digits++) {
        if (*digits < '1' || *digits > '6')
            return 0;
        *set |= SWITCH(*digits - '0');
    }
    return 1;
}

static int is_option(char *text, int letter)
{
    return text[0] == '-' && (text[1] & 0x5f) == letter && !text[2];
}

static int is_doubled(char *text, int letter)
{
    return text[0] == '-' && (text[1] & 0x5f) == letter && (text[2] & 0x5f) == letter
        && !text[3];
}

static int parse(struct options *o, int argc, char **argv)
{
    int i;

    o->coarse = o->reduced = o->switches = 0;
    for (i = 1; i < argc; ++i)
        if (is_option(argv[i], 'C'))
            o->reduced = 1;
        else if (is_option(argv[i], 'L'))
            o->coarse = 1;
        else if (is_doubled(argv[i], 'L'))
            o->coarse = 2;
        else if (is_option(argv[i], 'W') && i + 1 < argc) {
            if (!switches(argv[++i], &o->switches))
                return 0;
        } else
            return 0;
    return 1;
}

/* Until a player quits. A slow machine draws fewer frames, not slower ones. */
static void play(void)
{
    int frames, controls, stars = !(game.switches & SW_NO_STARS);

    view_open();
    if (stars)
        stars_open();
    view_scores(&game);
    for (;;) {
        for (frames = pace_frames(); frames; frames--) {
            controls = controls_read();
            if (controls == QUIT)
                return;
            if (game_step(&game, controls))
                view_scores(&game);
            if (stars)
                stars_tick();
        }
        view_draw(&game);
    }
}

int main(int argc, char **argv)
{
    struct options options;

    if (!parse(&options, argc, argv)) {
        puts("Usage: SPACEWAR [-L|-LL|-C] [-W switches]");
        return 1;
    }
    keys_open();
    if (!screen_open(options.coarse, options.reduced)) {
        keys_close();
        puts("Spacewar needs a graphics display.");
        return 1;
    }
    game_start(&game, options.switches, host_ticks());
    play();
    keys_close();
    screen_close();
    printf("Spacewar: needle %d, wedge %d.\n", game.score[0], game.score[1]);
    return 0;
}
