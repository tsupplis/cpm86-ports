#include <stdio.h>
#include <string.h>
#include "sllevels.h"

#define END 0
#define CPM_END 0x1a
#define MAX_NEEDED 99
#define MAX_SECONDS 99
#define MAX_PACE 9

static char symbols[] = ".#X=H^>v<";
static char kinds[] = {
    GROUND, BOULDER, DRAIN, TANK_ACROSS, TANK_UPDOWN,
    SOURCE_UP, SOURCE_RIGHT, SOURCE_DOWN, SOURCE_LEFT
};

static int (*next_char)(void);
static int current;             /* the character to be read, or END */
static int line_number;
static char problem[48];

static void advance(void)
{
    if (current == '\n')
        ++line_number;
    do
        current = next_char();
    while (current == '\r');
    if (current < 0 || current == CPM_END)
        current = END;
}

void levels_from(int (*next)(void))
{
    next_char = next;
    line_number = 1;
    current = ' ';
    advance();
}

char *level_error(int *line)
{
    *line = line_number;
    return problem;
}

/* text may hold one %d for the limit. */
static enum level_result bad(char *text, int limit)
{
    sprintf(problem, text, limit);
    return LEVEL_BAD;
}

static int at_line_end(void)
{
    return current == '\n' || current == END;
}

static void skip_spaces(void)
{
    while (current == ' ')
        advance();
}

static void skip_line(void)
{
    while (!at_line_end())
        advance();
    if (current == '\n')
        advance();
}

/* Returns 0 for anything but a number from 1 to limit. */
static int read_number(int limit)
{
    int number = 0;

    skip_spaces();
    for (; current >= '0' && current <= '9'; advance())
        if (number <= limit)
            number = 10 * number + current - '0';
    return number <= limit && (current == ' ' || at_line_end()) ? number : 0;
}

/* The header is "level <pipes> <seconds> <pace> <name>". */
static enum level_result read_header(struct game *g, char *name)
{
    static char word[] = "level ";
    int i, needed, seconds, pace;

    for (i = 0; word[i]; ++i) {
        if (current != word[i])
            return bad("expected: level <pipes> <seconds> <pace> <name>", 0);
        advance();
    }
    if (!(needed = read_number(MAX_NEEDED)))
        return bad("the pipes must be from 1 to %d", MAX_NEEDED);
    if (!(seconds = read_number(MAX_SECONDS)))
        return bad("the seconds must be from 1 to %d", MAX_SECONDS);
    if (!(pace = read_number(MAX_PACE)))
        return bad("the pace must be from 1 to %d", MAX_PACE);
    skip_spaces();
    for (i = 0; !at_line_end(); advance())
        if (i < LEVEL_NAME - 1)
            name[i++] = current;
    name[i] = 0;
    game_clear(g, needed, seconds, pace);
    return LEVEL_READ;
}

static enum level_result read_map(struct game *g)
{
    char *symbol;
    int at, kind, sources = 0;

    for (at = 0; at < SQUARES; ++at) {
        if (at % COLS == 0 && current == '\n')
            advance();
        if (at_line_end())
            return bad("a row needs %d squares", COLS);
        symbol = strchr(symbols, current);
        if (!symbol)
            return bad("unknown symbol", 0);
        kind = kinds[symbol - symbols];
        sources += kind >= SOURCE_UP && kind <= SOURCE_LEFT;
        game_place(g, at, (enum kind)kind);
        advance();
        if (at % COLS == COLS - 1 && !at_line_end())
            return bad("the row is longer than %d squares", COLS);
    }
    if (sources != 1 || g->drains > 1)
        return bad("a level has one source and at most one drain", 0);
    return LEVEL_READ;
}

enum level_result level_read(struct game *g, char name[LEVEL_NAME])
{
    while (current == '\n' || current == ';')
        skip_line();
    if (current == END)
        return LEVEL_END;
    if (read_header(g, name) == LEVEL_BAD)
        return LEVEL_BAD;
    return read_map(g);
}
