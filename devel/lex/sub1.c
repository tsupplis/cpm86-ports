/* Specification input, action copying and expression tree construction. */
#include "ldefs.h"

uchar *
getl(uchar *p)
{                               /* return next line of input, throw away trailing '\n' */
    /* returns 0 if eof is had immediately */
    int c;
    uchar *s, *t;

    t = s = p;
    while (((c = gch()) != 0) && c != '\n') {
        if (t - s >= sizeof(buf) - 1)
            error("Line too long");
        *t++ = c;
    }
    *t = 0;
    if (c == 0 && s == t)
        return ((uchar *)0);
    prev = '\n';
    pres = '\n';
    return (s);
}

void
printerr(char *type, char *fmt, va_list argl)
{
    char message[TOKENSIZE + 96];

    if (yyfile)
        fprintf(errorf, "%s:%d  ", yyfile, yyline);
    fprintf(errorf, "(%s) ", type);
    vsprintf(message, fmt, argl);
    fprintf(errorf, "%s\n", message);
}

void
error(char *s,...)
{
    va_list argl;

    va_start(argl, s);
    printerr("Error", s, argl);
    va_end(argl);
    discard_output();
    exit(1);                    /* error return code */
}

void
warning(char *s,...)
{
    va_list argl;

    va_start(argl, s);
    printerr("Warning", s, argl);
    va_end(argl);

    fflush(errorf);
    if (fout)
        fflush(fout);
    fflush(stdout);
}

void
lgate(void)
{
    if (lgatflg)
        return;
    lgatflg = 1;
    start_output();
    phead1();
}

void
cclinter(int sw)
{
    /* sw = 1 ==> ccl */
    int i, j, k;
    int m;
    if (!sw) {                  /* is NCCL */
        for (i = 1; i < NCH; i++)
            symbol[i] ^= 1;     /* reverse value */
    }
    for (i = 1; i < NCH; i++)
        if (symbol[i])
            break;
    if (i >= NCH)
        return;
    i = cindex[i];
    /* see if ccl is already in our table */
    j = 0;
    if (i) {
        for (j = 1; j < NCH; j++) {
            if ((symbol[j] && cindex[j] != i) ||
                (!symbol[j] && cindex[j] == i))
                break;
        }
    }
    if (j >= NCH)
        return;                 /* already in */
    m = 0;
    k = 0;
    for (i = 1; i < NCH; i++)
        if (symbol[i]) {
            if (!cindex[i]) {
                cindex[i] = ccount;
                symbol[i] = 0;
                m = 1;
            } else
                k = 1;
        }
    /* m == 1 implies last value of ccount has been used */
    if (m)
        ccount++;
    if (k == 0)
        return;                 /* is now in as ccount wholly */
    /* intersection must be computed */
    for (i = 1; i < NCH; i++) {
        if (symbol[i]) {
            m = 0;
            j = cindex[i];      /* will be non-zero */
            for (k = 1; k < NCH; k++) {
                if (cindex[k] == j) {
                    if (symbol[k])
                        symbol[k] = 0;
                    else {
                        cindex[k] = ccount;
                        m = 1;
                    }
                }
            }
            if (m)
                ccount++;
        }
    }
}

int
usescape(int c)
{
    int d;
    switch (c) {
    case 'n':
        c = '\n';
        break;
    case 'r':
        c = '\r';
        break;
    case 't':
        c = '\t';
        break;
    case 'b':
        c = '\b';
        break;
    case 'f':
        c = 014;
        break;                  /* form feed for ascii */
    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
        c -= '0';
        while (lookahead >= '0' && lookahead <= '7') {
            d = gch();
            c = c * 8 + d - '0';
            if (c > 255)
                error("Octal escape exceeds one byte");
        }
        if (!c)
            error("NUL is reserved for EOF");
        break;
    }
    return (c);
}

int
lookup(uchar *s, uchar **t)
{
    int i;
    i = 0;
    while (*t) {
        if (strcmp((char *)s, *(char **)t) == 0)
            return (i);
        i++;
        t++;
    }
    return (-1);
}

/* putc writes raw bytes on Aztec, unlike formatted text output. */
static void
action_char(int c)
{
    if (c == '\n')
        putc('\r', fout);
    putc(c, fout);
}

int
cpyact(void)
{
    /* copy C action to the next ; or closing } */
    int brac, c, mth;
    int savline, sw;
    char *savfile;

    brac = 0;
    sw = TRUE;
    savline = 0;
    savfile = "?";

    while (!eof) {
        c = gch();
swt:
        switch (c) {

        case '|':
            if (brac == 0 && sw == TRUE) {
                if (lookahead == '|')
                    gch();      /* eat up an extra '|' */
                return (0);
            }
            break;

        case ';':
            if (brac == 0) {
                action_char(c);
                fprintf(fout, "\n");
                return (1);
            }
            break;

        case '{':
            brac++;
            savline = yyline;
            savfile = yyfile;
            break;

        case '}':
            brac--;
            if (brac == 0) {
                action_char(c);
                fprintf(fout, "\n");
                return (1);
            }
            break;

        case '/':               /* look for comments */
            action_char(c);
            c = gch();
            if (c != '*')
                goto swt;

            /* it really is a comment */

            action_char(c);
            savline = yyline;
            savfile = yyfile;
            while ((c = gch()) != 0) {
                /* Only consume the next byte when it completes the
                 * delimiter. A second star can itself start the close. */
                action_char(c);
                if (c == '*' && lookahead == '/') {
                    c = gch();
                    goto loop;
                }
            }
            yyline = savline;
            yyfile = savfile;
            error("EOF inside comment");

        case '\'':              /* character constant */
            mth = '\'';
            goto string;

        case '"':               /* character string */
            mth = '"';

    string:

            action_char(c);
            while ((c = gch()) != 0) {
                if (c == '\\') {
                    action_char(c);
                    c = gch();
                } else if (c == mth)
                    goto loop;
                action_char(c);
                if (c == '\n') {
                    yyline--;
                    error("Non-terminated string or character constant");
                }
            }
            error("EOF in string or character constant");

        case '\0':
            yyline = savline;
            yyfile = savfile;
            error("Action does not terminate");
        default:
            break;              /* usual character */
        }
loop:
        if (c != ' ' && c != '\t' && c != '\n')
            sw = FALSE;
        action_char(c);
    }
    error("Premature EOF");
    return (0);
}

int
gch(void)
{
    int c;
    if (eof)
        return 0;
    prev = pres;
    c = pres = lookahead;
    if (c != EOF)
        lookahead = pushptr > pushc ? *--pushptr : spec_char();
    if (c == EOF) {
        eof = TRUE;
        fclose(fin);
        fin = NULL;
        return (0);
    }
    if (c == '\n')
        yyline++;
    return (c);
}

int
mn2(int a, int d, uintptr c)
{
    if (tptr >= treesize)
        error("Parse tree too big");
    name[tptr] = a;
    left[tptr] = d;
    right[tptr] = c;
    parent[tptr] = 0;
    nullstr[tptr] = 0;
    switch (a) {
    case RSTR:
        parent[d] = tptr;
        break;
    case BAR:
    case RNEWE:
        if (nullstr[d] || nullstr[c])
            nullstr[tptr] = TRUE;
        parent[d] = parent[c] = tptr;
        break;
    case RCAT:
    case DIV:
        if (nullstr[d] && nullstr[c])
            nullstr[tptr] = TRUE;
        parent[d] = parent[c] = tptr;
        break;
    case RSCON:
        parent[d] = tptr;
        nullstr[tptr] = nullstr[d];
        break;
    }
    return (tptr++);
}

int
mnp(int a, void *p)
{
    if (tptr >= treesize)
        error("Parse tree too big");
    name[tptr] = a;
    left[tptr] = 0;
    parent[tptr] = 0;
    nullstr[tptr] = 0;
    ptr[tptr] = p;
    switch (a) {
    case RCCL:
    case RNCCL:
        if (strlen(p) == 0)
            nullstr[tptr] = TRUE;
        break;
    default:
        error("Invalid class node %d", a);
        break;
    }
    return (tptr++);
}

int
mn1(int a, int d)
{
    if (tptr >= treesize)
        error("Parse tree too big");
    name[tptr] = a;
    left[tptr] = d;
    parent[tptr] = 0;
    nullstr[tptr] = 0;
    switch (a) {
    case STAR:
    case QUEST:
        nullstr[tptr] = TRUE;
        parent[d] = tptr;
        break;
    case PLUS:
    case CARAT:
        nullstr[tptr] = nullstr[d];
        parent[d] = tptr;
        break;
    case S2FINAL:
        nullstr[tptr] = TRUE;
        break;
    }
    return (tptr++);
}

int
mn0(int a)
{
    if (tptr >= treesize)
        error("Parse tree too big");
    name[tptr] = a;
    parent[tptr] = 0;
    nullstr[tptr] = 0;
    if (a >= NCH)
        switch (a) {
        case RNULLS:
            nullstr[tptr] = TRUE;
            break;
        }
    return (tptr++);
}

void
munputc(int p)
{
    if (pushptr == pushc + TOKENSIZE)
        error("Too many characters pushed");
    *pushptr++ = lookahead;
    lookahead = p;
}

void
munputs(uchar *p)
{
    int i = strlen((char *)p);
    if (!i)
        error("Empty definition");
    if (i > TOKENSIZE - (pushptr - pushc))
        error("Expansion too long");
    *pushptr++ = lookahead;
    lookahead = p[0];
    while (--i)
        *pushptr++ = p[i];
}

int
dupl(int n)
{
    /* duplicate the subtree whose root is n, return ptr to it */
    int i;

    i = name[n];
    if (i < NCH)
        return (mn0(i));
    switch (i) {
    case RNULLS:
        return (mn0(i));
    case RCCL:
    case RNCCL:
        return (mnp(i, ptr[n]));
    case FINAL:
    case S1FINAL:
    case S2FINAL:
        return (mn1(i, left[n]));
    case STAR:
    case QUEST:
    case PLUS:
    case CARAT:
        return (mn1(i, dupl(left[n])));
    case RSTR:
    case RSCON:
        return (mn2(i, dupl(left[n]), right[n]));
    case BAR:
    case RNEWE:
    case RCAT:
    case DIV:
        return (mn2(i, dupl(left[n]), dupl(right[n])));
    }
    return (0);
}
