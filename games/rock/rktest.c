/* Checks the rules, the cave reader and the shipped caves on the host. The
 * expected results follow from the rules in README.md, worked out by hand. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rkcaves.h"
#include "rksource.h"

#define AT(x, y) ((y) * COLS + (x))
#define CAVES 15

/* A way through every cave: one character per step, a dot to stay. */
static const char *solutions[CAVES][8] = {
    {"aasdasssddwddddddwdwdwddddddsddsddddwwdddsddddddsssddsssddddssaasa",
     "aaaaaaaaasaaaaaaaaaawaaaaasssdddddsddsdsdddddddsddddddddddddw"},
    {"saswddsaswddwwddddsassaassssssssssdsaassssadddwddwwdddwdwdddsddwaa",
     "wwwwddswddsswwdddddwddwwaawwwdddwwdwssddddssddsssssssssdsdssds"},
    {"ssssssssssddwdddddwddddssdsssdssdsaaaawaawaasaawwddwdddwwdwwwwwwdw",
     "dwdddsdsdddddddsssdsssdssssdddssdsdsdddddsdd"},
    {".ssdssdssaasaw.ssdddaasddwdwwddddsdddasaaaswdsddwddwdd.wdsdw.dsass",
     "awadasasasasssaaaasssaaaaaa"},
    {"dwwwwddwaddwwdddddwwdddsdssssssaawssssawaaaaawdddddddsddddddddddww",
     "waaassaawawawawaawaaaaawwaaawawwwwwaawwwddddswwswdddsaadssaddddddd",
     "ddddddddddddwddddddwddwdddd"},
    {"dddwwdwwawdwwdwsswdddsddddsdsdssdsdddwdddwwwawwwwwwwdddaaaawwaawaa",
     "assassasasaasssssassssaawawawwwwwwwwaawwwddwddwdddddwwdddddssddddd",
     "dddddddddsssdwdwdwddw"},
    {"assawaaaawaaswa..ada.....sa.d.daw.aassw.sw..wd.ds.wa.d.sdawaad.da.",
     "aadd..assda.adwdswaawaasaaasaaaaaaawaaaaaaaaassdsdddddddddddddasdd",
     "sddwddddddddsdddddddsdssasaaaaaaaawaaawaaaaaassdaaaaawaaasaaaaaaas",
     "sdsdddddddddddwddddddsdddd.ddddddddddsssddasasasaaaaaawwaaaaaaaaaa",
     "aaaaaaaaaaasaaaaasaa"},
    {"sasssssdsssssssasaawwwwwaaaawwaaaassdawwaawaaasaaasswwwddwwdddawdd",
     "sdwassassassassddsassssddddddsssddddwdwdddsds"},
    {"dddss.sawdwwddssssdsddddsssdwawwddawwdwwwdddsssawdwwdddddsssdwawwd",
     "ddsssssasssdawwwdddsdssssdssasdwwwdddddsssdawwwaasasssssssawdwwdds",
     "dwddsssdwawwaaaaaaaaaaaasssdwawwdwwwwwaaaawsddddddddddsssssddddddd",
     "dssss"},
    {"ddsddssddwwwdsddddssssdssadssasassssssddsddsdddwdwwsddwdwwwawwwawa",
     "wwwawwwdwsdddwdddddaassdddssdsdsssasaassddsdsddddsdsssdsdd"},
    {"dwwwwdddssssddddwwwwdwwwaawwwaawaawaaaaswdddwdddddwwdddddwdwddwddd",
     "sdsdddddddsddwdwassssssssssssaassasssswddwddsdddddsdwwaaaaaawaaaaa",
     "aawaaaaasaaaaaaawawwwwwddsssdddddwwawdwdsadddasaassaaaawawwaawwwww",
     "wwddsdddddddddddddddddwwddwddd"},
    {"aaasaaaawawwwdasaaaaawwdwdwddwddsdsddddddwwddd.dsds.daaaassdwdsddd",
     "dddddsssswwddwdwddddwwaawawa.aw.assdwwwwwwwwdwddwdww"},
    {"dwdddsdddsdddddasassssdddssssssssdddddssasasdaaaaaawawdddddddddsdd",
     "ddsddddddwdddd"},
    {"dssssassddssssaswddssddddsddasaaasaaasssddddddsddddddddddddddddwa.",
     "a..awwaawwwwaaaaawwawwdwwdddsdddwdddsssdssssddwdddddsdsaws.ddddsds",
     "sssd"},
    {"dwwwwwdddddwwddwdwwdddwwwdsddsddsswaaasdadddssssdsssaaaasaasdddwww",
     "dddwdddddddddddsddsddawdaddsdawaaaswaawasswawaawwwwwdddddwdwdwddww",
     "dwwdwdww"}
};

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
static void build(const char *rows[], int count)
{
    static const char symbols[] = " .#%O*@bm~";
    static const char kinds[] = {
        SPACE, DIRT, WALL, STEEL, ROCK, GEM, MINER, BUG, MOTH, SLIME
    };
    int x, y;

    game_clear(&g, 1, 100);
    for (y = 1; y < ROWS - 1; ++y)
        for (x = 1; x < COLS - 1; ++x)
            game_place(&g, x, y, WALL);
    game_place(&g, COLS - 2, ROWS - 2, CLOSED);
    game_place(&g, COLS - 3, ROWS - 2, MINER);
    for (y = 0; y < count; ++y)
        for (x = 0; rows[y][x]; ++x)
            game_place(&g, x + 1, y + 1,
                       (enum kind)kinds[strchr(symbols, rows[y][x]) - symbols]);
    if (g.miner != AT(COLS - 3, ROWS - 2))
        game_place(&g, COLS - 3, ROWS - 2, WALL);
}

#define BUILD(rows) build(rows, (int)(sizeof(rows) / sizeof((rows)[0])))

static void test_fall(void)
{
    static const char *shaft[] = {"O", " ", " ", "."};
    static const char *pile[] = {" O ", " O ", "###"};
    static const char *right[] = {"#O ", "#* ", "###"};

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
}

static void test_crush(void)
{
    static const char *resting[] = {"O", "@", "#"};
    static const char *falling[] = {"O", " ", "@"};

    BUILD(resting);
    steps(5);
    assert(g.state == PLAYING);
    BUILD(falling);
    steps(1);
    assert(g.state == PLAYING);
    steps(1);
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

    BUILD(row);
    g.needed = 3;
    game_place(&g, 4, 1, CLOSED);
    game_step(&g, RIGHT);
    game_step(&g, RIGHT);
    game_step(&g, RIGHT);
    assert(g.state == PLAYING && kind_at(4, 1) == CLOSED);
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
    BUILD(touch);
    steps(1);
    assert(g.state == DEAD);
}

static void test_slime(void)
{
    static const char *trapped[] = {"~~"};
    static const char *garden[] = {"......", "..~...", "......"};

    BUILD(trapped);
    steps(1);
    assert(kind_at(1, 1) == GEM && kind_at(2, 1) == GEM);
    BUILD(garden);
    steps(200);
    assert(count_kind(SLIME) > 1 || count_kind(GEM) == 18);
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

    expect_bad("hello", 1);
    expect_bad("cave 0 60 x\n", 1);
    expect_bad("\ncave 5 1000 x\n", 2);
    expect_bad("cave 5 60 x\n@X\n?\n", 3);
    expect_bad("cave 5 60 x\n@X\n", 3);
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

static void solve(int number)
{
    static const char keys[] = "wdsa";      /* in the order of the commands */
    static unsigned char shown[CELLS];
    const char *key, *found;
    int part, at;

    for (at = 0; at < CELLS; ++at)
        shown[at] = KIND(g.cell[at]);
    for (part = 0; part < 8 && solutions[number][part]; ++part)
        for (key = solutions[number][part]; *key; ++key) {
            assert(g.state == PLAYING);
            found = strchr(keys, *key);
            game_step(&g, found ? (enum command)(found - keys) : STAY);
            check_changes(shown);
        }
    assert(g.state == ESCAPED && g.gems >= g.needed);
}

static void test_caves(void)
{
    char name[CAVE_NAME];
    int i;

    assert(file_open("rock.cav"));
    caves_from(file_next);
    for (i = 0; i < CAVES; ++i) {
        assert(cave_read(&g, name) == CAVE_READ);
        solve(i);
    }
    assert(cave_read(&g, name) == CAVE_END);
    file_close();
}

int main(void)
{
    test_fall();
    test_crush();
    test_push();
    test_exit();
    test_time();
    test_crawl();
    test_blast();
    test_slime();
    test_reader();
    test_caves();
    printf("PASS rules, cave reader and a way through %d caves\n", CAVES);
    return 0;
}
