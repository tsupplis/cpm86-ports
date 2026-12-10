#include <stdio.h>
/* Evaluate from cached cells. Recalculation resolves ready formulas in
 * passes, so a long chain of cell references never nests C stack frames. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sheet.h"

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

static int decimal(const char **at, double *value)
{
    const char *s=*at, *first=s;
    int digits=0;
    while (isdigit(*s)) { ++s; ++digits; }
    if (*s=='.') {
        ++s;
        while (isdigit(*s)) { ++s; ++digits; }
    }
    if (!digits) return 0;
    if (toupper(*s)=='E') {
        ++s;
        if (*s=='+' || *s=='-') ++s;
        if (!isdigit(*s)) return 0;
        while (isdigit(*s)) ++s;
    }
    *value=atof(first);
    *at=s;
    return !isinf(*value) && !isnan(*value);
}

int number(const char *s, double *value)
{
    int sign=1;
    if (*s=='-' || *s=='+') { if (*s=='-') sign=-1; ++s; }
    if (!decimal(&s,value) || *s) return 0;
    *value *= sign;
    return 1;
}

static int address(Parser *p, int *row, int *col)
{
    int r=0;
    const char *s;
    spaces(p);
    s=p->p;
    if (!isalpha(*s) || !isdigit(s[1])) return 0;
    *col=toupper(*s++)-'A';
    while (isdigit(*s)) {
        r=r*10+(*s++-'0');
        if (r>ROWS) return 0;
    }
    if (!r || *col<0 || *col>=COLS) return 0;
    *row=r-1;
    p->p=s;
    return 1;
}

static double reference(Parser *p, int row, int col)
{
    Cell c;
    cell_get(row,col,&c);
    if (c.state!=READY && p->status!=INVALID) p->status=c.state;
    return c.value;
}

static double expression(Parser *p);

static double atom(Parser *p)
{
    char fn[9];
    int row,col,lastrow,lastcol,i,j,n;
    double x,sum;
    spaces(p);
    if (take(p,'(')) {
        x=expression(p);
        if (!take(p,')')) p->status=INVALID;
        return x;
    }
    if (decimal(&p->p,&x)) return x;
    if (address(p,&row,&col)) {
        if (!take(p,'>') && !take(p,':')) return reference(p,row,col);
        if (address(p,&lastrow,&lastcol) && lastrow>=row && lastcol>=col) {
            sum=0;
            for (i=row;i<=lastrow;++i)
                for (j=col;j<=lastcol;++j) sum+=reference(p,i,j);
            return sum;
        }
    } else if (isalpha(*p->p)) {
        n=0;
        while (isalpha(*p->p) && n<8) fn[n++]=toupper(*p->p++);
        fn[n]=0;
        if (take(p,'(')) {
            x=expression(p);
            if (!take(p,')')) p->status=INVALID;
            if (p->status!=READY) return 0;
            if (!strcmp(fn,"SUM")) return x;
            if (!strcmp(fn,"ABS")) return fabs(x);
            if (!strcmp(fn,"SQR")) return x*x;
            if (!strcmp(fn,"SQRT") && x>=0) return sqrt(x);
            if (!strcmp(fn,"SIN")) return sin(x);
            if (!strcmp(fn,"COS")) return cos(x);
            if (!strcmp(fn,"ARCTAN") || !strcmp(fn,"ATAN")) return atan(x);
            if (!strcmp(fn,"EXP") && x<710) return exp(x);
            if (!strcmp(fn,"LN") && x>0) return log(x);
            if (!strcmp(fn,"LOG") && x>0) return log10(x);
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
