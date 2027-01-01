/*
 * The tokens of an awk program, read from the program file. Written by
 * hand after the rules of the original awk.lx.l.
 */
#include <stdio.h>
#include <ctype.h>
#include "awk.h"
#include "token.h"

#define CBUFLEN 150     /* a name, a string or a character class */

extern int yylval;

int lineno = 1;

static FILE *program;
static int ended;           /* the program file met its end */
static int held[4], nheld;  /* characters put back */
static int inreg;           /* inside /.../ */
static int closing;         /* a '}' is owed after the ';' sent for it */
static int bol = 1;         /* at the beginning of a line */
static char cbuf[CBUFLEN + 2];  /* and the blank that ends a constant's name */
static int clen;

static struct keyword {
    char *name;
    int token;
    int value;
} keywords[] = {
    { "BEGIN", XBEGIN, 0 }, { "END", XEND, 0 },
    { "while", WHILE, 0 }, { "for", FOR, 0 }, { "if", IF, 0 },
    { "else", ELSE, 0 }, { "next", NEXT, 0 }, { "exit", EXIT, 0 },
    { "break", BREAK, 0 }, { "continue", CONTINUE, 0 },
    { "print", PRINT, PRINT }, { "printf", PRINTF, PRINTF },
    { "sprintf", SPRINTF, SPRINTF }, { "split", SPLIT, SPLIT },
    { "substr", SUBSTR, 0 }, { "index", INDEX, 0 }, { "in", IN, 0 },
    { "getline", GETLINE, 0 },
    { "length", FNCN, FLENGTH }, { "log", FNCN, FLOG }, { "int", FNCN, FINT },
    { "exp", FNCN, FEXP }, { "sqrt", FNCN, FSQRT },
    { 0, 0, 0 }
};

lexopen(name)
char *name;
{
    return((program = fopen(name, "r")) != NULL);
}

/* The next character of the program, 0 at its end. */
static int
next()
{
    int c;

    if (nheld) return(held[--nheld]);
    /* Aztec agetc may resume after a text EOF marker on another call. */
    if (ended) return(0);
    if ((c = agetc(program)) == EOF) {
        ended = 1;
        return(0);
    }
    return(c);
}

static
back(c)
int c;
{
    held[nheld++] = c;
}

/* Take the next character when it is the one wanted. */
static int
follows(want)
int want;
{
    int c;

    if ((c = next()) == want) return(1);
    back(c);
    return(0);
}

static
keep(c)
int c;
{
    if (clen >= CBUFLEN) {
        cbuf[CBUFLEN] = 0;
        error(FATAL, "%.20s... is too long near line %d", cbuf, lineno);
    }
    cbuf[clen++] = c;
}

static int
blank(c)
int c;
{
    return(c == ' ' || c == '\t');
}

static
skipline()
{
    int c;

    while ((c = next()) != '\n' && c != 0)
        continue;
    lineno++;
}

/* A character the matcher has a transition for. */
static int
ascii(c)
int c;
{
    if (c <= 0 || c >= HAT)
        yyerror("regular expressions take ASCII characters only");
    return(c & 0177);
}

static int
number(c)
int c;
{
    int e, sign;

    clen = 0;
    while (isdigit(c)) { keep(c); c = next(); }
    if (c == '.') {
        keep(c);
        while (isdigit(c = next())) keep(c);
    }
    if (c == 'e' || c == 'E') {
        e = c;
        sign = next();
        if (sign == '+' || sign == '-') c = next();
        else { c = sign; sign = 0; }
        if (isdigit(c)) {
            keep(e);
            if (sign) keep(sign);
            while (isdigit(c)) { keep(c); c = next(); }
        } else {    /* not an exponent after all */
            back(c);
            if (sign) back(sign);
            c = e;
        }
    }
    back(c);
    cbuf[clen] = 0;
    yylval = (hack)setsymtab(cbuf, EMPTY, atof(cbuf), CON|NUM, symtab);
    return(NUMBER);
}

static int
word(c)
int c;
{
    struct keyword *k;

    clen = 0;
    while (isalnum(c) || c == '_') { keep(c); c = next(); }
    back(c);
    cbuf[clen] = 0;
    for (k = keywords; k->name; k++)
        if (strcmp(cbuf, k->name) == 0) {
            yylval = k->value;
            return(k->token);
        }
    if (strcmp(cbuf, "NF") == 0) {
        mustfld = 1;
        yylval = (hack)setsymtab(cbuf, EMPTY, 0.0, NUM, symtab);
    } else
        yylval = (hack)setsymtab(cbuf, tostring(""), 0.0, STR|NUM, symtab);
    return(VAR);
}

static int
string()
{
    int c;
    char *s;

    clen = 0;
    for (;;) {
        c = next();
        if (c == '"') break;
        if (c == '\n' || c == 0) {
            back(c);
            yyerror("newline in string");
            break;
        }
        if (c == '\\') {
            c = next();
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            else if (c != '"' && c != '\\') { back(c); c = '\\'; }
        }
        keep(c);
    }
    cbuf[clen] = 0;
    s = tostring(cbuf);
    /* A constant's name ends in a blank, which no variable's name does. */
    cbuf[clen++] = ' ';
    cbuf[clen] = 0;
    yylval = (hack)setsymtab(cbuf, s, 0.0, CON|STR, symtab);
    return(STRING);
}

static int
field()
{
    int c, n;

    c = next();
    if (!isdigit(c)) {
        while (blank(c)) c = next();
        back(c);
        return(INDIRECT);
    }
    for (n = 0; isdigit(c); c = next())
        if (n < MAXFLD) n = n * 10 + c - '0';
    back(c);
    if (n == 0) {
        yylval = (hack)lookup("$record", symtab, 0);
        return(STRING);
    }
    yylval = (hack)fieldadr(n);
    return(FIELD);
}

/* Characters between [ and ], as one string for cclenter. */
static int
class()
{
    int c, negated;

    negated = follows('^');
    clen = 0;
    for (;;) {
        c = next();
        if (c == ']') break;
        if (c == '\n' || c == 0) {
            back(c);
            yyerror("newline in character class");
            inreg = 0;
            break;
        }
        if (c == '\\') {
            c = next();
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            else if (c != ']' && c != '\\') { back(c); c = '\\'; }
        }
        keep(ascii(c));
    }
    cbuf[clen] = 0;
    yylval = (hack)tostring(cbuf);
    return(negated ? NCCL : CCL);
}

static int
reglex()
{
    int c, d, e;

    for (;;) {
        switch (c = next()) {
        case 0: return(0);
        case '[': return(class());
        case '?': return(QUEST);
        case '+': return(PLUS);
        case '*': return(STAR);
        case '|': return(OR);
        case '.': return(DOT);
        case '(': case ')': case '^': case '$': return(c);
        case '/': inreg = 0; return(c);
        case '\n':
            yyerror("newline in regular expression");
            lineno++;
            inreg = 0;
            continue;
        case '\\':
            c = next();
            if (c == '\n') { lineno++; continue; }
            if (c == 'n') c = '\n';
            else if (c == 't') c = '\t';
            else if (isdigit(c)) {      /* \ddd in octal, if all three are there */
                d = next();
                e = next();
                if (isdigit(d) && isdigit(e))
                    c = (c - '0') * 64 + (d - '0') * 8 + e - '0';
                else {
                    back(e);
                    back(d);
                }
            }
            yylval = ascii(c);
            return(CHAR);
        default:
            yylval = ascii(c);
            return(CHAR);
        }
    }
}

/* Called by the parser when a '/' opens a regular expression. */
startreg()
{
    inreg = 1;
}

yylex()
{
    int c, wasbol;

    if (closing) {
        closing = 0;
        return('}');
    }
    if (inreg) return(reglex());
    for (;;) {
        wasbol = bol;
        bol = 0;
        c = next();
        if (wasbol) {
            /* An empty line and a line of comment are not statements. */
            if (c == '\n') { lineno++; bol = 1; continue; }
            while (blank(c)) c = next();
            if (c == '#') { skipline(); bol = 1; continue; }
        }
        while (blank(c)) c = next();
        if (isdigit(c)) return(number(c));
        if (isalpha(c) || c == '_') return(word(c));
        switch (c) {
        case 0: return(0);
        case '\n': lineno++; bol = 1; return(NL);
        case '#': skipline(); bol = 1; return(NL);
        case '\\':
            if (follows('\n')) { lineno++; continue; }
            break;
        case '"': return(string());
        case '$': return(field());
        case '.':
            c = next();
            back(c);
            if (isdigit(c)) return(number('.'));
            c = '.';
            break;
        case ';':
            if (follows('\n')) { lineno++; bol = 1; }
            break;
        case '}':
            /* The statement before it ends here: send ';' then '}'. */
            while (blank(c = next()))
                continue;
            if (c == '\n') { lineno++; bol = 1; }
            else back(c);
            closing = 1;
            return(';');
        case '|': if (follows('|')) return(BOR); break;
        case '&': if (follows('&')) return(AND); break;
        case '~': yylval = MATCH; return(MATCHOP);
        case '!':
            if (follows('=')) { yylval = NE; return(RELOP); }
            if (follows('~')) { yylval = NOTMATCH; return(MATCHOP); }
            return(NOT);
        case '<': yylval = follows('=') ? LE : LT; return(RELOP);
        case '>': yylval = follows('=') ? GE : follows('>') ? APPEND : GT; return(RELOP);
        case '=':
            if (follows('=')) { yylval = EQ; return(RELOP); }
            yylval = ASSIGN; return(ASGNOP);
        case '+':
            if (follows('+')) { yylval = INCR; return(INCR); }
            if (follows('=')) { yylval = ADDEQ; return(ASGNOP); }
            break;
        case '-':
            if (follows('-')) { yylval = DECR; return(DECR); }
            if (follows('=')) { yylval = SUBEQ; return(ASGNOP); }
            break;
        case '*': if (follows('=')) { yylval = MULTEQ; return(ASGNOP); } break;
        case '/': if (follows('=')) { yylval = DIVEQ; return(ASGNOP); } break;
        case '%': if (follows('=')) { yylval = MODEQ; return(ASGNOP); } break;
        }
        yylval = c;
        return(c);
    }
}
