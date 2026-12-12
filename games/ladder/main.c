#include <stdio.h>
#include <string.h>
#include "conio.h"
#include "util.h"
#include "video.h"

extern unsigned pc_ticks(void);
extern int bdos();
static int raw_keys;
static const char help[] = "Arrows or K/L A/S  Stop at ladders  Space jump  X stop  P pause  Q quit";

/* Keep terminal escape decoding outside the game. Arrow keys may arrive
 * as VT52 (ESC A), ANSI (ESC [ A) or application cursor (ESC O A). */
static int read_key(void)
{
    static int prefix;
    int c;
    if (!kbhit())
        return 0;
    c = getch() & 255;
    if (raw_keys && (c & 0x80)) {
        /* With function-key expansion disabled, XIOS sets bit 7 on
         * the PC scan code. Feed arrows into the ordinary letter controls. */
        prefix = 0;
        switch (c) {
        case 0xc8: return 'a';
        case 0xd0: return 's';
        case 0xcb: return 'k';
        case 0xcd: return 'l';
        }
    }
    if (c == 27) {
        prefix = 1;
        return 0;
    }
    if (prefix) {
        if (prefix == 1 && (c == '[' || c == 'O')) {
            prefix = 2;
            return 0;
        }
        prefix = 0;
        switch (c) {
        case 'A': return 'a';
        case 'B': return 's';
        case 'C': return 'l';
        case 'D': return 'k';
        }
    }
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static action_t command(int c)
{
    switch (c) {
    case 'k': return LEFT;
    case 'l': return RIGHT;
    case 'a': return UP;
    case 's': return DOWN;
    case 'x': return STOP;
    case ' ': return JUMP;
    default: return KEEP;
    }
}

/* Two BIOS ticks per movement. Accumulate bonus time independently, so
 * pausing or waiting for the first move never spends the player's bonus. */
static result_t play(game_t *g, int lives, int concurrent, int *quit)
{
    unsigned last = pc_ticks(), elapsed, now;
    int moving = 0, paused = 0, move_ticks = 0, bonus_ticks = 0;
    int c, old_score, old_bonus;
    action_t pending = KEEP, key;
    result_t result = PLAYING;

    video_status(lives, g->score, g->bonus);
    video_message((char *)help);
    while (result == PLAYING) {
        c = read_key();
        if (c == 'q' || c == 3) {
            *quit = 1;
            break;
        }
        if (c == 'p') {
            paused = !paused;
            video_message(paused ? "PAUSED    P to resume" : (char *)help);
        }
        key = command(c);
        if (!paused && key != KEEP) {
            moving = 1;
            /* Keep the latest direction and latch Space until the same tick. */
            if (key == JUMP)
                pending |= JUMP;
            else
                pending = (pending & JUMP) | key;
        }
        now = pc_ticks();
        elapsed = (unsigned)(now - last);
        last = now;
        if (moving && !paused) {
            /* Bound catch-up after a suspended console or midnight reset. */
            if (elapsed > 8)
                elapsed = 8;
            move_ticks += elapsed;
            bonus_ticks += elapsed;
            old_score = g->score;
            old_bonus = g->bonus;
            if (bonus_ticks >= 55) {
                bonus_ticks -= 55;
                if (--g->bonus == 0)
                    result = HIT;
            }
            while (move_ticks >= 2 && result == PLAYING) {
                move_ticks -= 2;
                result = game_step(g, pending);
                pending = KEEP;
                video_update(g);
            }
            if (old_score != g->score || old_bonus != g->bonus)
                video_status(lives, g->score, g->bonus);
        }
        if (concurrent && !elapsed && !c)
            bdos(141, 1);
    }
    return result;
}

int main(int argc, char **argv)
{
    static game_t game;
    int mono = 0, lives = 3, score = 0, quit = 0, c;
    int version = bdos(12, 0) & 255;
    int concurrent = version == 0x31;
    result_t result;
    if (argc == 2 && (!strcmp(argv[1], "-C") || !strcmp(argv[1], "-c")))
        mono = 1;
    else if (argc != 1) {
        puts("Usage: LADDER [-C]");
        return 1;
    }
    if (!video_open(mono)) {
        puts("Requested graphics mode unavailable.");
        return 1;
    }
    /* ESC 6 bypasses the Concurrent console's programmable key strings.
     * Keep that mode across retries and restore it on the common exit. */
    raw_keys = version >= 0x30 && (ostype() & 5);
    if (raw_keys)
        cputs("\0336");
    for (;;) {
        game_start(&game, pc_ticks());
        game.score = score;
        video_board(&game);
        result = play(&game, lives, concurrent, &quit);
        if (quit)
            break;
        score = game.score;
        if (result == HIT)
            --lives;
        video_status(lives, score, game.bonus);
        video_message(result == WON ? "EASY STREET COMPLETE    R replay   Q quit" :
                      lives ? "LAD DOWN    R retry   Q quit" : "GAME OVER    R replay   Q quit");
        do {
            c = read_key();
            if (concurrent && !c)
                bdos(141, 1);
        } while (c != 'r' && c != 'q' && c != 3);
        if (c != 'r')
            break;
        if (!lives || result == WON) {
            lives = 3;
            score = 0;
        }
        /* The mode reset clears the previous actors and collected statues. */
        if (!video_open(mono))
            break;
    }
    video_close();
    if (raw_keys)
        cputs("\0337");
    return 0;
}
