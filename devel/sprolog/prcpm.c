/* CP/M-86 console and memory profile for Aztec C's small model. */
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <cpm.h>
#include "prtypes.h"

extern FILE *Curr_outfile, *Log_file;

void ini_term(void) {}
void exit_term(void) {}

void errmsg(char *text)
{
    if (Log_file)
        fprintf(Log_file, "%s\n", text);
    fprintf(stderr, "%s\n", text);
}

char *os_alloc(zone_size_t bytes)
{
    char *block = malloc(bytes);
    if (!block) {
        errmsg("Not enough memory for Small Prolog.");
        exit(1);
    }
    return block;
}

/* Six independent arenas share one 64K data segment with globals and stack. */
int read_config(zone_size_t *heap, zone_size_t *strings, zone_size_t *control,
                zone_size_t *trail, zone_size_t *subst, zone_size_t *temp,
                int *input, int *output)
{
    *heap = 23552;
    *strings = 12288;
    *control = *subst = 3000;
    *trail = *temp = 2000;
    *input = 512;
    *output = 1024;
    return 1;
}

int tty_getc(void)
{
    int c = getchar();
    if (Log_file && c != EOF)
        putc(c, Log_file);
    return c;
}

/* Tracer commands use a single echoed character from the active console. */
int tty_getche(void) { return bdos(1, 0) & 255; }

int tty_pr_string(char *text)
{
    if (Log_file)
        fputs(text, Log_file);
    {
        int count = printf("%s", text);
        fflush(stdout);
        return count;
    }
}

int pr_string(char *text)
{
    if (Log_file)
        fputs(text, Log_file);
    return fprintf(Curr_outfile, "%s", text);
}

int read_yes(void)
{
    int c, rest;
    do {
        c = tty_getc();
    } while (c != EOF && isspace(c));
    if (c != EOF) {
        do {
            rest = tty_getc();
        } while (rest != EOF && rest != '\n');
    }
    return c == 'y' || c == 'Y';
}

int more_y_n(void)
{
    tty_pr_string("More ?");
    return read_yes();
}
