/* Checks the rules on a screen that keeps what is said. The expected
 * results follow from README.md and from BASIC's INT, worked out by hand. */
#include "trek.c"

static char said[2000];

static void keep(char *text)
{
    if (strlen(said) + strlen(text) < sizeof(said)) strcat(said, text);
}

static int no_line(char *prompt, char *line, int size, int blank_ok)
{
    (void)prompt; (void)line; (void)size; (void)blank_ok;
    return 0;
}

static double typed;             /* the number the player gives */

static int number(char *prompt, double *value)
{
    (void)prompt;
    *value = typed;
    return 1;
}

static void no_scene(const struct scene *s) { (void)s; }
static void no_aim(void) {}
static void no_track(int row, int col) { (void)row; (void)col; }

static struct screen quiet = { keep, no_line, number, no_scene, no_scene, no_aim, no_track };
static game_context_t game;

static int fail(char *what)
{
    printf("FAIL %s\n", what);
    return 1;
}

/* The galaxy holds the Klingons of the objective, and starts undamaged. */
static int check_missions(void)
{
    char typed[2];
    int seed, i, r, c, reachable;

    typed[1] = 0;
    for (seed = 0; seed < 11; ++seed) {
        typed[0] = '0' + seed;
        seed_galaxy(typed);
        rxy(&game.quad_row, &game.quad_col);
        for (i = 0; i < SUBSYSTEMS; ++i) game.damage[i] = 3;
        init_game(&game);
        reachable = 0;
        for (r = 0; r < G; ++r)
            for (c = 0; c < G; ++c)
                reachable += RECORD_KLINGONS(game.quadrant[r][c]);
        if (reachable != game.total_klingons) return 1;
        for (i = 0; i < SUBSYSTEMS; ++i)
            if (game.damage[i] != 0) return 1;
    }
    return 0;
}

/* The ship alone at a sector of quadrant 4-4, which holds nothing else. */
static void alone(int row, int col)
{
    int r, c;

    memset(&game, 0, sizeof(game));
    for (r = 0; r < G; ++r)
        for (c = 0; c < G; ++c) {
            game.sector[r][c] = EMPTY;
            game.quadrant[r][c] = RECORD(0, 0, 1);
        }
    game.quad_row = game.quad_col = 3;
    game.ent_row = row; game.ent_col = col;
    game.sector[row][col] = ENT;
    game.energy = game.energy_max = 4000;
    game.total_klingons = 1;
    said[0] = 0;
}

/* Course 3 points up. From the top row the first step leaves the quadrant:
 * a torpedo misses, and the ship enters the quadrant above. */
static int check_top_edge(void)
{
    alone(0, 3);
    do_move(&game, 1, 3.0, 0.0);
    if (!strstr(said, "Missed!")) return 1;
    alone(0, 3);
    do_move(&game, 0, 3.0, 0.125);
    return game.quad_row != 2 || game.quad_col != 3;
}

/* With the last Klingon of the quadrant gone the alert is over. */
static int check_alert(void)
{
    alone(4, 4);
    game.klingons = 1;
    alert(&game);
    if (game.condition != RED) return 1;
    game.klingons = 0;
    alert(&game);
    if (game.condition != GREEN) return 1;
    game.energy = 399;
    alert(&game);
    return game.condition != YELLOW;
}

/* As line 1350 of STARTREK.BAS: the energy is shared by the Klingons that
 * were there before the first hit. 600 units on two at distance 1 are 300
 * each, whether or not the first one dies of them. */
static int check_phasers(void)
{
    alone(4, 4);
    game.klingons = game.total_klingons = 2;
    game.klingon_row[0] = 4; game.klingon_col[0] = 3; game.klingon_shields[0] = 100;
    game.klingon_row[1] = 3; game.klingon_col[1] = 4; game.klingon_shields[1] = 400;
    game.sector[4][3] = game.sector[3][4] = KLING;
    game.quadrant[3][3] = RECORD(2, 0, 1);
    game.condition = RED;
    typed = 600;
    srand(1);
    phasers(&game);
    if (game.klingons != 1 || game.sector[4][3] != EMPTY) return 1;
    /* The survivor then fires with at most 0.4 of its shields. */
    return game.klingon_shields[1] > 100 || game.klingon_shields[1] < 60;
}

/* As line 1420: the condition is looked at again after the phasers. */
static int check_phasers_end_alert(void)
{
    alone(4, 4);
    game.klingons = 1; game.total_klingons = 2;
    game.klingon_row[0] = 4; game.klingon_col[0] = 3; game.klingon_shields[0] = 100;
    game.sector[4][3] = KLING;
    game.quadrant[3][3] = RECORD(1, 0, 1);
    game.condition = RED;
    typed = 600;
    phasers(&game);
    return game.klingons != 0 || game.condition != GREEN;
}

int main(void)
{
    screen = &quiet;
    if (check_missions()) return fail("missions");
    if (check_top_edge()) return fail("top edge");
    if (check_alert()) return fail("alert");
    if (check_phasers()) return fail("phaser shares");
    if (check_phasers_end_alert()) return fail("condition after phasers");
    puts("Mission checks passed");
    return 0;
}
