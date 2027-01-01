/*
 * Compare two sorted files line by line: lines only in the first, lines
 * only in the second and lines in both, in three columns.
 */
#include <stdio.h>
#include <stdlib.h>

#define LB 1000         /* a line, with its final zero */
#define PAGELEN 23

struct input {
    FILE *file;
    char *name;
    int ended;
    char line[LB];
};

static struct input in1, in2;
static int suppress[4];     /* by column, from 1 */
static char *leader[4];
int pflag, plines;

/* Same direct-console paging convention as sed/sed1.c. */
static void
conputs(s)
char *s;
{
    while (*s) bdos(2, *s++);
}

static void
pageline()
{
    int c;
    if (!pflag || ++plines < PAGELEN)
        return;
    plines = 0;
    fflush(stdout);
    conputs("[more]");
    while ((c = bdos(6, 0xFF) & 0xFF) == 0)
        continue;
    conputs("\r                                        \r");
    if (c == 3) exit(0);
}

static void
printe(p, s)
char *p, *s;
{
    fprintf(stderr, p, s);
    exit(2);
}

static void
usage(rc)
int rc;
{
    fprintf(stderr, "usage: comm [-123] [-p] [-o file] file1 file2\n");
    fprintf(stderr, "-1 -2 -3 leave out that column, -p page, -? help\n");
    exit(rc);
}

/* The next line without its end; 0 when the file has no more. */
static int
rd(in)
register struct input *in;
{
    register int c;
    int n;

    /* Aztec agetc may resume after a text EOF marker on another call. */
    if (in->ended) return(0);
    n = 0;
    while ((c = agetc(in->file)) != '\n' && c != EOF) {
        if (n >= LB - 1) printe("comm: line too long in %s\n", in->name);
        in->line[n++] = c;
    }
    in->line[n] = 0;
    if (c == EOF) in->ended = 1;
    return(c != EOF || n != 0);
}

static void
wr(in, column)
struct input *in;
int column;
{
    if (suppress[column]) return;
    fputs(leader[column], stdout);
    fputs(in->line, stdout);
    putchar('\n');
    if (ferror(stdout)) printe("comm: write error%s\n", "");
    pageline();
}

/* Below zero when a sorts first, above when b does. */
static int
compare(a, b)
register char *a, *b;
{
    while (*a == *b) {
        if (*a == 0) return(0);
        a++;
        b++;
    }
    return((*a & 255) - (*b & 255));
}

static void
openfil(in, name)
struct input *in;
char *name;
{
    in->name = name;
    if ((in->file = fopen(name, "r")) == NULL)
        printe("comm: cannot open %s\n", name);
}

int
main(argc, argv)
int argc;
char *argv[];
{
    char *out, *name1, *name2, *opt;
    int c, have1, have2, order;

    out = name1 = name2 = 0;
    while (--argc > 0) {
        opt = *++argv;
        if (*opt == '-' && opt[1]) {
            while (*++opt) {
                c = *opt;
                if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
                switch (c) {
                case '1': case '2': case '3': suppress[c - '0'] = 1; break;
                case 'p': pflag = 1; break;
                case 'o':
                    if (--argc <= 0) usage(2);
                    out = *++argv; break;
                case '?': usage(0); break;
                default: usage(2);
                }
            }
        } else if (!name1) name1 = opt;
        else if (!name2) name2 = opt;
        else usage(2);
    }
    if (!name2) usage(2);
    openfil(&in1, name1);
    openfil(&in2, name2);
    if (out) {
        pflag = 0;
        if (freopen(out, "w", stdout) == NULL)
            printe("comm: cannot create %s\n", out);
    }
    /* A column starts after one tab for each column printed before it. */
    leader[1] = "";
    leader[2] = suppress[1] ? "" : "\t";
    leader[3] = suppress[1] && suppress[2] ? "" : suppress[1] || suppress[2] ? "\t" : "\t\t";

    have1 = rd(&in1);
    have2 = rd(&in2);
    while (have1 || have2) {
        order = !have1 ? 1 : !have2 ? -1 : compare(in1.line, in2.line);
        if (order == 0) {
            wr(&in1, 3);
            have1 = rd(&in1);
            have2 = rd(&in2);
        } else if (order < 0) {
            wr(&in1, 1);
            have1 = rd(&in1);
        } else {
            wr(&in2, 2);
            have2 = rd(&in2);
        }
    }
    exit(0);
}
