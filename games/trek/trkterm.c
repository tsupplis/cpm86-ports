#include <stdio.h>
#include "trkterm.h"

#define ESC 27

static int colored;
static char glyphs[] = ".\xE8\xD8\x7F*";   /* by sector code, from EMPTY */

static void say(char *text)
{
    fputs(text, stdout);
}

static int line(char *prompt, char *buf, int size, int blank_ok)
{
    fputs(prompt, stdout);
    do
        if (!fgets(buf, size, stdin)) return 0;
    while (!blank_ok && (buf[0] == '\n' || buf[0] == '\r'));
    return 1;
}

static int number(char *prompt, double *value)
{
    fputs(prompt, stdout);
    return scanf("%lf", value) == 1;
}

static void ink(int color)
{
    if (colored) printf("%cb%c", ESC, color);
}

static void gauge(const struct scene *s, int row)
{
    switch (row) {
    case 0: printf("Years             : %d", s->years); break;
    case 1: printf("Stardate          : %d", s->stardate); break;
    case 2: printf("Condition         : %s", trek_conditions[s->condition]); break;
    case 3: printf("Quadrant          : %d-%d", s->quad_row+1, s->quad_col+1); break;
    case 4: printf("Sector            : %d-%d", s->ent_row+1, s->ent_col+1); break;
    case 5: printf("Energy            : %d", s->energy); break;
    case 6: printf("Photon torpedoes  : %d", s->torpedoes); break;
    case 7: printf("Klingons left     : %d", s->klingons); break;
    }
}

/* The sector with the gauges beside it, or why there is none. */
static void scene(const struct scene *s)
{
    int i, j;

    if (s->over) return;
    if (s->blind) {
        fputs(s->blind, stdout);
        return;
    }
    if (colored) printf("%cE", ESC);
    for (i = 0; i < SIDE; i++) {
        for (j = 0; j < SIDE; j++) {
            ink(s->sector[i][j] == EMPTY ? 2 : 12);
            printf("%c ", glyphs[s->sector[i][j] - EMPTY]);
        }
        ink(3);
        fputs("  ", stdout);
        gauge(s, i);
        fputs("\n", stdout);
        if (colored) printf("%cu", ESC);
    }
}

static void records(const struct scene *s)
{
    int i, j;

    printf("Cumulative galactic map for stardate %d\n", s->stardate);
    for (i = 0; i < SIDE; i++) {
        for (j = 0; j < SIDE; j++) {
            fputs(i == s->quad_row && j == s->quad_col ? " +" : "  ", stdout);
            if (s->record[i][j] == UNKNOWN) fputs("***", stdout);
            else                            printf("%03d", s->record[i][j]);
        }
        fputs("\n", stdout);
    }
}

static void aim(void)
{
    fputs("Track:  ", stdout);
}

static void track(int row, int col)
{
    printf("%d-%d  ", row+1, col+1);
}

const struct screen *terminal_open(int with_colors)
{
    static const struct screen terminal = { say, line, number, scene, records, aim, track };

    colored = with_colors;
    return &terminal;
}
