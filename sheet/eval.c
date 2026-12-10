#include <stdio.h>
/* Evaluate from cached cells. Recalculation resolves ready formulas in
 * passes, so a long chain of cell references never nests C stack frames. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sheet.h"
#include "formula.h"

typedef struct {
    const char *p;
    int status;
} Parser;

static void spaces(Parser *p)
{
    while (*p->p==' ') ++p->p;
}

static int take(Parser *p, int ch)
{
    spaces(p);
    if (*p->p!=ch) return 0;
    ++p->p;
    return 1;
}

int number(const char *s, double *value)
{
    int sign=1;
    if (*s=='-' || *s=='+') { if (*s=='-') sign=-1; ++s; }
    if (!formula_decimal(&s,value) || *s) return 0;
    *value *= sign;
    return 1;
}

static int address(Parser *p, int *row, int *col)
{
    spaces(p);
    return formula_address(&p->p,row,col);
}

static double reference(Parser *p, int row, int col)
{
    Cell c;
    cell_get(row, col, &c);
    if (c.state != READY && p->status != INVALID)
        p->status = c.state;
    return c.value;
}

static double expression(Parser *p);

/* A bare range argument streams occupied numeric cells; expressions
 * contribute a single value. Labels and blanks do not affect averages. */
static double aggregate(Parser *p, const char *fn)
{
    const char *start;
    Cell cell;
    unsigned cursor;
    int r, c, r2, c2, count = 0;
    double sum = 0, lo = 0, hi = 0, v;
    do {
        spaces(p);
        start = p->p;
        if (address(p, &r, &c) && take(p, ':') && address(p, &r2, &c2) && r <= r2 &&
            c <= c2) {
            for (; r <= r2; r++) {
                cursor = 0;
                while (cell_next(r, &cursor, &cell)) {
                    if (cell.col < c || cell.col > c2 || cell.kind == LABEL)
                        continue;
                    if (cell.state != READY && p->status != INVALID)
                        p->status = cell.state;
                    v = cell.value;
                    if (!count || v < lo)
                        lo = v;
                    if (!count || v > hi)
                        hi = v;
                    count++;
                    sum += v;
                }
            }
        } else {
            p->p = start;
            /* A lone reference follows the same blank/label rules as a range. */
            if (address(p, &r, &c)) {
                spaces(p);
                if (*p->p == ',' || *p->p == ')') {
                    cell_get(r, c, &cell);
                    if (cell.kind == BLANK || cell.kind == LABEL)
                        continue;
                }
            }
            p->p = start;
            v = expression(p);
            if (!count || v < lo)
                lo = v;
            if (!count || v > hi)
                hi = v;
            count++;
            sum += v;
        }
    } while (take(p, ','));
    if (!take(p, ')'))
        p->status = INVALID;
    if (!strcmp(fn, "COUNT"))
        return count;
    if (!strcmp(fn, "MIN"))
        return lo;
    if (!strcmp(fn, "MAX"))
        return hi;
    if (!strcmp(fn, "SUM"))
        return sum;
    if (count)
        return sum / count;
    p->status = INVALID;
    return 0;
}

/* VisiCalc LOOKUP scans a sorted row or column and returns the adjacent
 * result for the last key <= target. NPV discounts the first flow once. */
static double series(Parser *p, double arg, int lookup)
{
    Cell cell;
    int r, c, r2, c2, vertical, match_row = -1, match_col = 0;
    double factor = 1, sum = 0;
    if (!address(p, &r, &c) || !take(p, ':') || !address(p, &r2, &c2) || !take(p, ')') ||
        r > r2 || c > c2 || (r != r2 && c != c2)) {
        p->status = INVALID;
        return 0;
    }
    vertical = (c == c2);
    if ((!lookup && arg <= -1) || (lookup && (vertical ? c + 1 >= COLS : r + 1 >= ROWS))) {
        p->status = INVALID;
        return 0;
    }
    while (r <= r2 && c <= c2) {
        cell_get(r, c, &cell);
        if (cell.state != READY && p->status != INVALID)
            p->status = cell.state;
        if (lookup) {
            if (cell.kind != BLANK && cell.kind != LABEL) {
                if (cell.value > arg)
                    break;
                match_row = r + !vertical;
                match_col = c + vertical;
            }
        } else {
            factor /= 1 + arg;
            if (cell.kind != LABEL)
                sum += cell.value * factor;
        }
        if (vertical)
            r++;
        else
            c++;
    }
    if (lookup) {
        if (match_row >= 0)
            return reference(p, match_row, match_col);
        if (p->status == READY)
            p->status = INVALID;
    }
    return sum;
}

static double atom(Parser *p)
{
    char fn[9];
    int row, col, lastrow, lastcol, i, j, n;
    double x, y, z, sum;
    int condition, yes, no;
    spaces(p);
    if (take(p, '(')) {
        x = expression(p);
        if (!take(p, ')'))
            p->status = INVALID;
        return x;
    }
    if (formula_decimal(&p->p, &x))
        return x;
    if (address(p, &row, &col)) {
        if (!take(p, '>') && !take(p, ':'))
            return reference(p, row, col);
        if (address(p, &lastrow, &lastcol) && lastrow >= row && lastcol >= col) {
            sum = 0;
            for (i = row; i <= lastrow; ++i)
                for (j = col; j <= lastcol; ++j)
                    sum += reference(p, i, j);
            return sum;
        }
    } else if (isalpha(*p->p) || take(p, '@')) {
        n = 0;
        while (isalpha(*p->p) && n < 8)
            fn[n++] = toupper(*p->p++);
        fn[n] = 0;
        if (take(p, '(')) {
            if (!strcmp(fn, "SUM") || !strcmp(fn, "AVG") || !strcmp(fn, "AVERAGE") ||
                !strcmp(fn, "MIN") || !strcmp(fn, "MAX") || !strcmp(fn, "COUNT"))
                return aggregate(p, fn);
            x = expression(p);
            if (!strcmp(fn, "IF") && take(p, ',')) {
                condition = p->status;
                p->status = READY;
                y = expression(p);
                yes = p->status;
                if (!take(p, ',')) {
                    p->status = INVALID;
                    return 0;
                }
                p->status = READY;
                z = expression(p);
                no = p->status;
                p->status = condition == READY ? (x ? yes : no) : condition;
                if (!take(p, ')'))
                    p->status = INVALID;
                return x ? y : z;
            }
            if (take(p, ',')) {
                if (!strcmp(fn, "NPV") || !strcmp(fn, "LOOKUP"))
                    return series(p, x, !strcmp(fn, "LOOKUP"));
                y = expression(p);
                if (!take(p, ')'))
                    p->status = INVALID;
                if (!strcmp(fn, "GT"))
                    return x > y;
                if (!strcmp(fn, "LT"))
                    return x < y;
                if (!strcmp(fn, "EQ"))
                    return x == y;
                if (!strcmp(fn, "AND"))
                    return x && y;
                if (!strcmp(fn, "OR"))
                    return x || y;
                if (!strcmp(fn, "MOD") && y != 0)
                    return x - y * floor(x / y);
                if (!strcmp(fn, "ROUND") && fabs(y) <= 15 && y == floor(y)) {
                    z = pow(10.0, y);
                    return (x < 0 ? -1 : 1) * floor(fabs(x) * z + 0.5) / z;
                }
                p->status = INVALID;
                return 0;
            }
            if (!take(p, ')'))
                p->status = INVALID;
            if (p->status != READY)
                return 0;
            if (!strcmp(fn, "INT"))
                return floor(x);
            if (!strcmp(fn, "NOT"))
                return !x;
            if (!strcmp(fn, "TAN"))
                return tan(x);
            if (!strcmp(fn, "ABS"))
                return fabs(x);
            if (!strcmp(fn, "SQR"))
                return x * x;
            if (!strcmp(fn, "SQRT") && x >= 0)
                return sqrt(x);
            if (!strcmp(fn, "SIN"))
                return sin(x);
            if (!strcmp(fn, "ASIN") && fabs(x) <= 1)
                return asin(x);
            if (!strcmp(fn, "ACOS") && fabs(x) <= 1)
                return acos(x);
            if (!strcmp(fn, "COS"))
                return cos(x);
            if (!strcmp(fn, "ARCTAN") || !strcmp(fn, "ATAN"))
                return atan(x);
            if (!strcmp(fn, "EXP") && x < 710)
                return exp(x);
            if (!strcmp(fn, "LN") && x > 0)
                return log(x);
            if (!strcmp(fn, "LOG") && x > 0)
                return log10(x);
            if (!strcmp(fn,"FACT") && x>=0 && x<=170 && floor(x)==x) {
                sum=1;
                for (i=2;i<=(int)x;++i) sum*=i;
                return sum;
            }
        }
    }
    p->status=INVALID;
    return 0;
}

static double unary(Parser *p)
{
    double x,y;
    if (take(p,'-')) return -unary(p);
    if (take(p,'+')) return unary(p);
    x=atom(p);
    if (take(p,'^')) {
        y=unary(p);
        if (p->status==READY) {
            if ((x==0 && y<0) || (x<0 && y!=floor(y))) p->status=INVALID;
            else x=pow(x,y);
        }
    }
    return x;
}

static double product(Parser *p)
{
    double x=unary(p), y;
    for (;;) {
        if (take(p,'*')) x*=unary(p);
        else if (take(p,'/')) {
            y=unary(p);
            if (p->status==READY) {
                if (y==0) p->status=INVALID;
                else x/=y;
            }
        } else return x;
    }
}

static double expression(Parser *p)
{
    double x=product(p);
    for (;;) {
        if (take(p,'+')) x+=product(p);
        else if (take(p,'-')) x-=product(p);
        else return x;
    }
}

int calc_expr(const char *text, double *value)
{
    Parser p;
    p.p=text; p.status=READY;
    *value=expression(&p);
    spaces(&p);
    if (*p.p || isinf(*value) || isnan(*value)) return INVALID;
    return p.status;
}

void recalc(void)
{
    int row, state, pending, progress, phase=0;
    unsigned cursor, pos;
    Cell c;
    double value;
    do {
        progress=pending=0;
        for (row=0; row<ROWS; ++row) {
            cursor=0;
            for (;;) {
                pos=cursor;
                if (!cell_next(row,&cursor,&c)) break;
                if (c.kind!=FORMULA) continue;
                if (!phase) {
                    cell_result(row,pos,PENDING,0.0);
                    ++pending;
                } else if (c.state==PENDING) {
                    value=0;
                    state=phase==2 ? CIRCLE : calc_expr(c.text,&value);
                    if (state==PENDING) ++pending;
                    else {
                        cell_result(row,pos,state,value);
                        ++progress;
                    }
                }
            }
        }
        if (phase==1 && !progress) phase=2;
        else if (!phase) phase=1;
    } while (pending);
}
