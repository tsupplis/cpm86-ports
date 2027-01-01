/*
 * Join the lines of two sorted files that have the same key field.
 */
#include <stdio.h>
#include <stdlib.h>

#define LB 1000         /* a line, with its final zero */
#define NFLD 20         /* fields in a line */
#define NLIST 40        /* entries in an output list */
#define PAGELEN 23

struct input {
    FILE *file;
    char *name;
    int ended;
    long at;            /* where the current line starts in the file */
    int key;            /* the join field, from 0 */
    int count;          /* fields in the current line */
    char *field[NFLD];
    char line[LB];
};

struct column {
    struct input *from;
    int field;
};

static struct input in1, in2;
static struct column list[NLIST];
static int nlist;
static int sep = ' ';       /* a blank stands for runs of blanks and tabs */
static char *filler = "";
static char group[LB];      /* the key of the lines being paired */
int pflag, plines;

long ftell();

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
    fprintf(stderr, "usage: join [-a[1|2]] [-e text] [-j[1|2] n] [-f list] [-tC]\n");
    fprintf(stderr, "            [-p] [-o file] file1 file2\n");
    fprintf(stderr, "-a unpaired lines too, -e text for an empty field, -j key field,\n");
    fprintf(stderr, "-f fields to print as 1.2,2.3, -t separator, -p page, -? help\n");
    exit(rc);
}

static int
separates(c)
int c;
{
    return(sep == ' ' ? c == ' ' || c == '\t' : c == sep);
}

static void
split(in)
register struct input *in;
{
    register char *p;

    p = in->line;
    in->count = 0;
    for (;;) {
        if (sep == ' ')
            while (separates(*p)) p++;
        if (*p == 0 && (sep == ' ' || in->count == 0)) break;
        if (in->count >= NFLD) printe("join: too many fields in %s\n", in->name);
        in->field[in->count++] = p;
        while (*p && !separates(*p)) p++;
        if (*p == 0) break;
        *p++ = 0;
    }
}

/* The next line, split into fields; 0 when the file has no more. */
static int
rd(in)
register struct input *in;
{
    register int c;
    int n;

    /* Aztec agetc may resume after a text EOF marker on another call. */
    if (in->ended) return(0);
    in->at = ftell(in->file);
    n = 0;
    while ((c = agetc(in->file)) != '\n' && c != EOF) {
        if (n >= LB - 1) printe("join: line too long in %s\n", in->name);
        in->line[n++] = c;
    }
    in->line[n] = 0;
    if (c == EOF) in->ended = 1;
    if (c == EOF && n == 0) return(0);
    split(in);
    return(1);
}

/* Read again from the line that started at that place. */
static int
reread(in, at)
struct input *in;
long at;
{
    fseek(in->file, at, 0);
    in->ended = 0;
    return(rd(in));
}

static char *
field(in, n)
struct input *in;
int n;
{
    return(n < in->count ? in->field[n] : "");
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
others(in)
struct input *in;
{
    int i;

    for (i = 0; i < in->count; i++)
        if (i != in->key) {
            putchar(sep);
            fputs(in->field[i], stdout);
        }
}

/* One output line from a pair, or from one line when the other is 0. */
static void
output(a, b)
struct input *a, *b;
{
    struct input *in;
    char *s;
    int i;

    if (nlist == 0) {
        fputs(a ? field(a, a->key) : field(b, b->key), stdout);
        if (a) others(a);
        if (b) others(b);
    } else
        for (i = 0; i < nlist; i++) {
            in = list[i].from == &in1 ? a : b;
            s = in ? field(in, list[i].field) : "";
            if (*s == 0) s = filler;
            if (i) putchar(sep);
            fputs(s, stdout);
        }
    putchar('\n');
    if (ferror(stdout)) printe("join: write error%s\n", "");
    pageline();
}

/* A field number from 1 on the command line, as an index. */
static int
number(s)
char *s;
{
    int n;

    n = atoi(s);
    if (n < 1 || n > NFLD) usage(2);
    return(n - 1);
}

/* The output list: file.field entries separated by commas. */
static void
columns(s)
char *s;
{
    for (;;) {
        if (nlist >= NLIST || (*s != '1' && *s != '2') || s[1] != '.') usage(2);
        list[nlist].from = *s == '1' ? &in1 : &in2;
        list[nlist++].field = number(s + 2);
        while (*s && *s != ',') s++;
        if (*s++ == 0) return;
    }
}

/* sed's case convention for the one-character separator. */
static void
separator(s)
char *s;
{
    if (*s == '%' && s[1]) {
        sep = s[1];
        if (sep >= 'a' && sep <= 'z') sep -= 'a' - 'A';
    } else if (*s == '\\' && s[1] == '%')
        sep = '%';
    else if (*s) {
        sep = *s;
        if (sep >= 'A' && sep <= 'Z') sep += 'a' - 'A';
    } else usage(2);
}

static void
openfil(in, name)
struct input *in;
char *name;
{
    in->name = name;
    if ((in->file = fopen(name, "r")) == NULL)
        printe("join: cannot open %s\n", name);
}

int
main(argc, argv)
int argc;
char *argv[];
{
    char *out, *name1, *name2, *opt;
    int c, which, unpaired, have1, have2, order;
    long start;

    out = name1 = name2 = 0;
    unpaired = 0;
    while (--argc > 0) {
        opt = *++argv;
        if (*opt == '-' && opt[1]) {
            c = opt[1];
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            which = opt[2] == '1' ? 1 : opt[2] == '2' ? 2 : 3;
            if (c == 'a') { unpaired |= which; continue; }
            if (c == 't') { separator(opt + 2); continue; }
            if (c == 'p') { pflag = 1; continue; }
            if (c == '?') usage(0);
            if (--argc <= 0) usage(2);
            ++argv;
            switch (c) {
            case 'e': filler = *argv; break;
            case 'f': columns(*argv); break;
            case 'o': out = *argv; break;
            case 'j':
                if (which & 1) in1.key = number(*argv);
                if (which & 2) in2.key = number(*argv);
                break;
            default: usage(2);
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
            printe("join: cannot create %s\n", out);
    }

    have1 = rd(&in1);
    have2 = rd(&in2);
    while (have1 && have2) {
        order = compare(field(&in1, in1.key), field(&in2, in2.key));
        if (order < 0) {
            if (unpaired & 1) output(&in1, (struct input *)0);
            have1 = rd(&in1);
        } else if (order > 0) {
            if (unpaired & 2) output((struct input *)0, &in2);
            have2 = rd(&in2);
        } else {
            /*
             * Each line of file 1 with this key meets each such line of
             * file 2: file 2 is read again from the start of its group.
             */
            strcpy(group, field(&in1, in1.key));
            start = in2.at;
            for (;;) {
                while (have2 && compare(group, field(&in2, in2.key)) == 0) {
                    output(&in1, &in2);
                    have2 = rd(&in2);
                }
                have1 = rd(&in1);
                if (!have1 || compare(group, field(&in1, in1.key)) != 0) break;
                have2 = reread(&in2, start);
            }
        }
    }
    for (; have1; have1 = rd(&in1))
        if (unpaired & 1) output(&in1, (struct input *)0);
    for (; have2; have2 = rd(&in2))
        if (unpaired & 2) output((struct input *)0, &in2);
    exit(0);
}
