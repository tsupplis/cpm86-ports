#include <stdlib.h>
#include <string.h>
#include "rkcaves.h"

#define WIDTH (COLS - 2)        /* the steel border is not in the text */
#define HEIGHT (ROWS - 2)
#define MAX_SECONDS 999
#define MAX_GEMS 99
#define LINE 81

static char symbols[] = " .#%XO*@bm~";
static char kinds[] = {
    SPACE, DIRT, WALL, STEEL, CLOSED, ROCK, GEM, MINER, BUG, MOTH, SLIME
};

static int (*next_char)(void);
static int line_number;
static char *problem;

void caves_from(int (*next)(void))
{
    next_char = next;
    line_number = 0;
}

char *cave_error(int *line)
{
    *line = line_number;
    return problem;
}

static enum cave_result bad(char *text)
{
    problem = text;
    return CAVE_BAD;
}

/* Returns 0 at the end of the text, with an empty line. The end of a long
 * line is dropped, but what is left is still too long for a cave. */
static int read_line(char line[LINE])
{
    int c, count = 0;

    while ((c = next_char()) > 0 && c != 0x1a && c != '\n')
        if (c != '\r' && count < LINE - 1)
            line[count++] = c;
    line[count] = 0;
    ++line_number;
    return count || c == '\n';
}

/* The header is "cave <gems> <seconds> <name>". */
static enum cave_result read_header(struct game *g, char *line, char *name)
{
    int gems, seconds;
    char *rest;

    if (strncmp(line, "cave ", 5))
        return bad("expected: cave <gems> <seconds> <name>");
    gems = (int)strtol(line + 5, &rest, 10);
    seconds = (int)strtol(rest, &rest, 10);
    if (gems < 1 || gems > MAX_GEMS)
        return bad("the gems must be from 1 to 99");
    if (seconds < 1 || seconds > MAX_SECONDS)
        return bad("the seconds must be from 1 to 999");
    while (*rest == ' ')
        ++rest;
    strncpy(name, rest, CAVE_NAME - 1);
    name[CAVE_NAME - 1] = 0;
    game_clear(g, gems, seconds);
    return CAVE_READ;
}

static enum cave_result read_map(struct game *g)
{
    char line[LINE], *symbol;
    int x, y, kind, miners = 0, exits = 0;

    for (y = 1; y <= HEIGHT; ++y) {
        read_line(line);        /* rows missing at the end are empty */
        if (strlen(line) > WIDTH)
            return bad("the line is longer than 38 cells");
        for (x = 0; line[x]; ++x) {
            symbol = strchr(symbols, line[x]);
            if (!symbol)
                return bad("unknown symbol");
            kind = kinds[symbol - symbols];
            miners += kind == MINER;
            exits += kind == CLOSED;
            game_place(g, x + 1, y, kind);
        }
    }
    if (miners != 1 || exits != 1)
        return bad("the cave needs one miner @ and one exit X");
    return CAVE_READ;
}

enum cave_result cave_read(struct game *g, char name[CAVE_NAME])
{
    char line[LINE];

    do
        if (!read_line(line))
            return CAVE_END;
    while (!line[0] || line[0] == ';');
    if (read_header(g, line, name) == CAVE_BAD)
        return CAVE_BAD;
    return read_map(g);
}
