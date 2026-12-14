/*
 * LEX [-TVNF] [drive:]name[.L]
 *
 * Copyright 1976, Bell Telephone Laboratories, Inc., written by Eric Schmidt, August 27, 1976
 */

#include "ldefs.h"
#include "template.h"

FILE *fout = NULL, *errorf = {stdout};
int sect = DEFSECTION;
int prev = '\n';                /* previous input character */
int pres = '\n';                /* present input character */
int lookahead = '\n';           /* next input character */
uchar *pushptr = pushc;
uchar *slptr = slist;

int ccount = 1;
int casecount = 1;
int aptr = 1;
int nstates = NSTATES, maxpos = MAXPOS;
int treesize = TREESIZE, ntrans = NTRANS;
int yytop;
int outsize = NOUTPUT;
int sptr = 1;
int optim = TRUE;
int report = 2;
uchar buf[520];
int yyline;                     /* line number of file */
char *yyfile;                   /* filename for error messages */
int eof;
int lgatflg;
int divflg;
int funcflag;
int pflag;
FILE *fin;
int *name;
int *left;
uintptr *right;
int *parent;
uchar *nullstr;
uchar **ptr;
int tptr;
uchar pushc[TOKENSIZE];
uchar slist[STARTSIZE];
uchar **def, **subs, *dchar;
uchar **sname, *stchar;
uchar *ccl;
uchar *ccptr;
uchar *dp, *sp;
int dptr;
uchar *bptr;                    /* store input position */
uchar *tmpstat;
int count;
int **foll;
int *nxtpos;
int *positions;
int *gotof;
int *nexts;
uchar *nchar;
int **state;
int *sfall;                     /* fallback state num */
uchar *cpackflg;                /* true if state has been character packed */
int *atable;
int nptr;
uchar symbol[NCH];
uchar cindex[NCH];
int xstate;
int stnum;
uchar match[NCH];
uchar extra[NACTIONS];
uchar *pchar, *pcptr;
int pchlen = TOKENSIZE;
long rcount;
int *verify, *advance, *stoff;
int scon;
uchar *psave;

static void free1core(void);
static void free2core(void);
static void get1core(void);
static void get2core(void);
static void get3core(void);

int
main(int argc, char **argv)
{
    int i;

    /*
     * Both the CCP and some C runtimes fold the command tail. Only switches and filenames are case
     * independent, never rule text.
     */
    while (argc > 1 && argv[1][0] == '-') {
        if (!argv[1][1])
            error("Empty option");
        for (i = 1; argv[1][i]; ++i) {
            switch (argv[1][i]) {
            case 't':
            case 'T':
                fout = stdout;
                errorf = stderr;
                break;
            case 'v':
            case 'V':
                report = 1;
                break;
            case 'n':
            case 'N':
                report = 0;
                break;
            case 'f':
            case 'F':
                optim = FALSE;
                break;
            default:
                error("Unknown option -%c", argv[1][i]);
            }
        }
        --argc;
        ++argv;
    }
    if (argc != 2)
        error("Usage: LEX [-TVNF] [drive:]name[.L]");
    if (!template_init())
        error("Missing or invalid scanner template");
    open_spec(argv[1]);
    gch();

    /* Phase 1 builds the expression tree and copies user actions. */
    get1core();
    /* may be gotten: name, left, right, nullstr, parent, ptr */
    strcpy((char *)sp, "INITIAL");
    sname[0] = sp;
    sp += strlen("INITIAL") + 1;
    sname[1] = 0;
    if (yyparse() || !funcflag)
        error("Invalid or empty specification");

    /* Phase 2 converts follow sets into DFA states. */
    free1core();
    get2core();
    ptail();
    mkmatch();
    sect = ENDSECTION;
    if (tptr > 0)
        cfoll(tptr - 1);
    cgoto();

    /* Phase 3 reuses tree storage for the final packed tables. */
    free2core();
    get3core();
    layout();
    while ((i = template_getc()) != EOF)
        putc(i, fout);
    finish_output();
    if (report == 1)
        statistics();
    return 0;
}

static void
get1core(void)
{
    ccptr = ccl = myalloc(CCLSIZE, sizeof(*ccl));
    pcptr = pchar = myalloc(pchlen, sizeof(*pchar));
    def = myalloc(DEFSIZE, sizeof(*def));
    subs = myalloc(DEFSIZE, sizeof(*subs));
    dp = dchar = myalloc(DEFCHAR, sizeof(*dchar));
    sname = myalloc(STARTSIZE, sizeof(*sname));
    sp = stchar = myalloc(STARTCHAR, sizeof(*stchar));
    if (ccl == 0 || def == 0 || subs == 0 || dchar == 0 || sname == 0 || stchar == 0)
        error("Too little core to begin");
}

static void
free1core(void)
{
    free(def);
    free(subs);
    free(dchar);
}

static void
get2core(void)
{
    int i;

    gotof = myalloc(nstates, sizeof(*gotof));
    nexts = myalloc(ntrans, sizeof(*nexts));
    nchar = myalloc(ntrans, sizeof(*nchar));
    state = myalloc(nstates, sizeof(*state));
    atable = myalloc(nstates, sizeof(*atable));
    sfall = myalloc(nstates, sizeof(*sfall));
    cpackflg = myalloc(nstates, sizeof(*cpackflg));
    tmpstat = myalloc(tptr + 1, sizeof(*tmpstat));
    foll = myalloc(tptr + 1, sizeof(*foll));
    nxtpos = positions = myalloc(maxpos, sizeof(*positions));
    if (tmpstat == 0 || foll == 0 || positions == 0 ||
        gotof == 0 || nexts == 0 || nchar == 0 || state == 0 || atable == 0 || sfall == 0 || cpackflg == 0)
        error("Too little core for state generation");
    for (i = 0; i <= tptr; i++)
        foll[i] = 0;
}

static void
free2core(void)
{
    free(positions);
    free(tmpstat);
    free(foll);
    free(name);
    free(left);
    free(right);
    free(parent);
    free(nullstr);
    free(ptr);
    free(state);
    free(sname);
    free(stchar);
    free(ccl);
}

static void
get3core(void)
{
    verify = myalloc(outsize, sizeof(*verify));
    advance = myalloc(outsize, sizeof(*advance));
    stoff = myalloc(stnum + 2, sizeof(*stoff));
    if (verify == 0 || advance == 0 || stoff == 0)
        error("Too little core for final packing");
}

void *
myalloc(int a, int b)
{
    void *p;
    if (a <= 0 || b <= 0 || a > 32767 / b)
        error("Invalid table size");
    p = calloc(a, b);
    if (!p)
        error("Insufficient memory");
    return p;
}

void
yyerror(char *s)
{
    error("%s", s);
}
