/* Checks the rules, the cave reader and the shipped caves on the host. The
 * expected results follow from the rules in README.md, worked out by hand.
 * rock.sol holds a way through each cave, found by rksolve.c. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rkplay.h"
#include "rksource.h"

#define AT(x, y) ((y) * COLS + (x))
#define CAVES 15
#define LONGEST 6000       /* steps: 999 seconds and a line end */

static struct game g;

static int kind_at(int x, int y)
{
    return KIND(g.cell[AT(x, y)]);
}

static void steps(int count)
{
    while (count--)
        game_step(&g, STAY);
}

/* A cave of solid wall with the given rows in the top left corner of its
 * inside. The exit, and the miner unless the rows have one, are in the
 * opposite corner. */
static void build(const char *rows[], int count, int needed)
{
    static const char symbols[] = " .#%O*@bm~";
    static const char kinds[] = {
        SPACE, DIRT, WALL, STEEL, ROCK, GEM, MINER, BUG, MOTH, SLIME
    };
    int x, y, miners = 0;

    game_clear(&g, needed, 100);
    for (y = 1; y < ROWS - 1; ++y)
        for (x = 1; x < COLS - 1; ++x)
            game_place(&g, x, y, WALL);
    game_place(&g, COLS - 2, ROWS - 2, CLOSED);
    for (y = 0; y < count; ++y)
        for (x = 0; rows[y][x]; ++x) {
            miners += rows[y][x] == '@';
            game_place(&g, x + 1, y + 1,
                       (enum kind)kinds[strchr(symbols, rows[y][x]) - symbols]);
        }
    if (!miners)
        game_place(&g, COLS - 3, ROWS - 2, MINER);
}

#define BUILD(rows) build(rows, (int)(sizeof(rows) / sizeof((rows)[0])), 1)

static void test_fall(void)
{
    static const char *shaft[] = {"O", " ", " ", "."};
    static const char *pile[] = {" O ", " O ", "###"};
    static const char *right[] = {"#O ", "#* ", "###"};
    static const char *brick[] = {" O", " #", "##"};
    static const char *steel[] = {" O", " %", "##"};
    static const char *dirt[] = {" O", " .", "##"};

    BUILD(shaft);
    steps(1);
    assert(kind_at(1, 1) == SPACE && kind_at(1, 2) == ROCK);
    steps(1);
    assert(kind_at(1, 3) == ROCK);
    steps(5);
    assert(kind_at(1, 3) == ROCK && kind_at(1, 4) == DIRT);

    BUILD(pile);                /* rolls to the left first */
    steps(1);
    assert(kind_at(2, 1) == SPACE && kind_at(1, 1) == ROCK);
    steps(1);
    assert(kind_at(1, 2) == ROCK && kind_at(2, 2) == ROCK);

    BUILD(right);
    steps(2);
    assert(kind_at(3, 2) == ROCK && kind_at(2, 2) == GEM);

    BUILD(brick);               /* rolls off a brick wall */
    steps(2);
    assert(kind_at(1, 2) == ROCK && kind_at(2, 1) == SPACE);
    BUILD(steel);               /* but rests on steel and on dirt */
    steps(3);
    assert(kind_at(2, 1) == ROCK);
    BUILD(dirt);
    steps(3);
    assert(kind_at(2, 1) == ROCK);
}

static void test_crush(void)
{
    static const char *resting[] = {"O", "@", "#"};
    static const char *falling[] = {"O", " ", "@"};
    static const char *gem[] = {"*", " ", "@"};

    BUILD(resting);
    steps(5);
    assert(g.state == PLAYING);
    BUILD(falling);
    steps(1);
    assert(g.state == PLAYING);
    steps(1);
    assert(g.state == DEAD);
    BUILD(gem);
    steps(2);
    assert(g.state == DEAD);
}

static void test_push(void)
{
    static const char *free[] = {"@O ", "###"};
    static const char *blocked[] = {"@O.", "###"};
    static const char *above[] = {" ", "O", "@"};

    BUILD(free);
    game_step(&g, RIGHT);
    assert(kind_at(2, 1) == MINER && kind_at(3, 1) == ROCK);
    game_step(&g, RIGHT);
    assert(kind_at(2, 1) == MINER && kind_at(3, 1) == ROCK);
    BUILD(blocked);
    game_step(&g, RIGHT);
    assert(kind_at(1, 1) == MINER && kind_at(2, 1) == ROCK);
    BUILD(above);
    game_step(&g, UP);
    assert(kind_at(1, 3) == MINER && kind_at(1, 2) == ROCK);
}

static void test_exit(void)
{
    static const char *row[] = {"@**", "###"};

    BUILD(row);
    game_place(&g, 4, 1, CLOSED);
    game_step(&g, RIGHT);
    assert(g.gems == 1 && g.points == 10 && kind_at(4, 1) == OPEN);
    game_step(&g, RIGHT);
    assert(g.gems == 2 && g.points == 25 && g.state == PLAYING);
    game_step(&g, RIGHT);
    assert(g.state == ESCAPED && kind_at(4, 1) == MINER);

    build(row, 2, 3);
    game_place(&g, 4, 1, CLOSED);
    game_step(&g, RIGHT);
    game_step(&g, RIGHT);
    game_step(&g, RIGHT);
    assert(g.state == PLAYING && kind_at(4, 1) == CLOSED);
}

/* The bug below the exit meets the miner only once he is out: too late. */
static void test_escape_is_final(void)
{
    static const char *rows[] = {"@ ", "#b"};

    build(rows, 2, 1);
    game_place(&g, 2, 1, OPEN);
    game_step(&g, RIGHT);
    assert(g.state == ESCAPED && kind_at(2, 1) == MINER);
    steps(1);
    assert(g.state == ESCAPED && kind_at(2, 1) == MINER);
}

static void test_time(void)
{
    static const char *row[] = {"@"};

    BUILD(row);
    assert(game_seconds(&g) == 100);
    steps(100 * STEPS_PER_SECOND - 1);
    assert(g.state == PLAYING && game_seconds(&g) == 1);
    steps(1);
    assert(g.state == DEAD && game_seconds(&g) == 0);
}

static void test_crawl(void)
{
    static const char *bug[] = {"  ", "b "};
    static const char *moth[] = {"  ", "m "};
    static const char bug_x[] = {1, 1, 2, 2, 2, 2, 1, 1, 1};
    static const char bug_y[] = {1, 1, 1, 1, 2, 2, 2, 2, 1};
    static const char moth_x[] = {2, 2, 2, 2, 1, 1, 1, 1, 2};
    static const char moth_y[] = {2, 2, 1, 1, 1, 1, 2, 2, 2};
    int i;

    BUILD(bug);
    for (i = 0; i < 9; ++i) {
        steps(1);
        assert(kind_at(bug_x[i], bug_y[i]) == BUG);
    }
    BUILD(moth);
    for (i = 0; i < 9; ++i) {
        steps(1);
        assert(kind_at(moth_x[i], moth_y[i]) == MOTH);
    }
}

static int count_kind(int kind)
{
    int at, count = 0;

    for (at = 0; at < CELLS; ++at)
        count += KIND(g.cell[at]) == kind;
    return count;
}

static void test_blast(void)
{
    static const char *on_moth[] = {"##O##", "## ##", "##m##", "#####"};
    static const char *on_bug[] = {"##O##", "## ##", "##b##", "#####"};
    static const char *near_steel[] = {"##O##", "## ##", "##m##", "#%%%#"};
    static const char *touch[] = {"b@"};

    BUILD(on_moth);
    steps(2);                   /* the moth climbs into the falling rock */
    assert(count_kind(GEMBLAST) + count_kind(BLAST) > 0);
    steps(4);
    assert(count_kind(GEM) == 9 && count_kind(MOTH) == 0);
    BUILD(on_bug);
    steps(6);
    assert(count_kind(BUG) == 0 && count_kind(GEM) == 0);
    BUILD(near_steel);
    steps(6);
    assert(kind_at(2, 4) == STEEL && kind_at(3, 4) == STEEL);
    BUILD(on_moth);             /* the exit survives too */
    game_place(&g, 4, 4, CLOSED);
    steps(6);
    assert(kind_at(4, 4) == CLOSED && count_kind(GEM) == 8);
    BUILD(touch);
    steps(1);
    assert(g.state == DEAD);
}

static void test_slime(void)
{
    static const char *trapped[] = {"~~"};
    static const char *field[14] = {
        "............", "............", "............", "............",
        "............", "............", "......~.....", "............",
        "............", "............", "............", "............",
        "............", "............"
    };
    int i, most = 0;

    BUILD(trapped);
    steps(1);
    assert(kind_at(1, 1) == GEM && kind_at(2, 1) == GEM);

    BUILD(field);               /* 168 cells: room for more than 150 */
    for (i = 0; i < 30000 && count_kind(SLIME); ++i) {
        if (count_kind(SLIME) > most)
            most = count_kind(SLIME);
        steps(1);
    }
    assert(most >= 149 && count_kind(ROCK) >= 150 && !count_kind(GEM));
}

static const char *text;

static int next_text(void)
{
    return *text ? *text++ & 255 : -1;
}

static void expect_bad(const char *cave, int expected_line)
{
    char name[CAVE_NAME];
    int line;

    text = cave;
    caves_from(next_text);
    assert(cave_read(&g, name) == CAVE_BAD);
    assert(cave_error(&line) && line == expected_line);
}

static void test_reader(void)
{
    static const char good[] =
        "; comment\r\n\r\ncave 5 60 A name that is too long\r\n@X*\r\n"
        "\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\x1a trailing";
    char name[CAVE_NAME];

    text = good;
    caves_from(next_text);
    assert(cave_read(&g, name) == CAVE_READ);
    assert(!strcmp(name, "A name that is "));
    assert(g.needed == 5 && game_seconds(&g) == 60);
    assert(kind_at(1, 1) == MINER && kind_at(2, 1) == CLOSED);
    assert(kind_at(3, 1) == GEM && kind_at(4, 1) == SPACE);
    assert(kind_at(0, 5) == STEEL && kind_at(39, 21) == STEEL);
    assert(cave_read(&g, name) == CAVE_END);

    text = "cave 1 9 Short\n.@X";  /* the rows that are missing are empty */
    caves_from(next_text);
    assert(cave_read(&g, name) == CAVE_READ);
    assert(kind_at(2, 1) == MINER && kind_at(1, 2) == SPACE);
    assert(cave_read(&g, name) == CAVE_END);

    expect_bad("hello", 1);
    expect_bad("cave 0 60 x\n", 1);
    expect_bad("\ncave 5 1000 x\n", 2);
    expect_bad("cave 65541 60 x\n", 1);         /* 5 in 16 bits */
    expect_bad("cave 4294967301 60 x\n", 1);    /* 5 in 32 bits */
    expect_bad("cave 5 65596 x\n", 1);
    expect_bad("cave 5 60 x\n@X\n?\n", 3);
    expect_bad("cave 5 60 x\n@\n", 21);
    expect_bad("cave 5 60 x\n123456789012345678901234567890123456789\n", 2);
    expect_bad("cave 5 60 x\n@@X\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n", 21);
}

/* A display that draws only the reported changes must show the cave. */
static void check_changes(unsigned char *shown)
{
    int i, at;

    for (i = 0; i < g.changes; ++i) {
        at = g.changed[i];
        shown[at] = KIND(g.cell[at]);
        for (at = 0; at < i; ++at)
            assert(g.changed[at] != g.changed[i]);
    }
    for (at = 0; at < CELLS; ++at)
        assert(shown[at] == KIND(g.cell[at]));
}

static void solve(const char *way)
{
    static const char keys[] = STEP_KEYS;
    static unsigned char shown[CELLS];
    const char *found;
    int at;

    for (at = 0; at < CELLS; ++at)
        shown[at] = KIND(g.cell[at]);
    for (; *way && *way != '\n'; ++way) {
        assert(g.state == PLAYING);
        found = strchr(keys, *way);
        game_step(&g, found ? (enum command)(found - keys) : STAY);
        check_changes(shown);
    }
    assert(g.state == ESCAPED && g.gems >= g.needed);
}

static void test_caves(void)
{
    static char way[LONGEST];
    char name[CAVE_NAME];
    FILE *ways = fopen("rock.sol", "r");
    int i;

    assert(ways && file_open("rock.cav"));
    caves_from(file_next);
    for (i = 0; i < CAVES; ++i) {
        assert(cave_read(&g, name) == CAVE_READ);
        assert(fgets(way, sizeof(way), ways));
        solve(way);
    }
    assert(cave_read(&g, name) == CAVE_END);
    file_close();
    fclose(ways);
}

int main(void)
{
    test_fall();
    test_crush();
    test_push();
    test_exit();
    test_escape_is_final();
    test_time();
    test_crawl();
    test_blast();
    test_slime();
    test_reader();
    test_caves();
    printf("PASS rules, cave reader and a way through %d caves\n", CAVES);
    return 0;
}
