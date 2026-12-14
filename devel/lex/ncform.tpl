/* CP/M text scanner. Keep lookahead above logical EOF available to
 * subsequent matches, even after reading the final padded record. */
int yylineno = 1, yyprevious = YYNEWLINE;
char yytext[YYLMAX];
Uchar yysbuf[YYLMAX], *yysptr = yysbuf;
static int yyended;
static struct yysvf *yyhistory[YYLMAX];

void yyreset(void)
{
    yyended = 0;
    yysptr = yysbuf;
    yyprevious = YYNEWLINE;
    yylineno = 1;
}

int yyinput(void)
{
    int c;

    if (yysptr > yysbuf)
        c = *--yysptr;
    else {
        if (yyended) return 0;
        do c = getc(yyin); while (c == '\r');
        if (c == EOF || c == 26 || !c) {
            yyended = 1;
            return 0;
        }
    }
    if (c == '\n') ++yylineno;
    return c;
}

void yyunput(int c)
{
    if (!c) return;
    if (yysptr == yysbuf + YYLMAX) {
        fprintf(stderr, "Lex pushback overflow\n");
        exit(1);
    }
    if (c == '\n') --yylineno;
    *yysptr++ = c;
}

/* A negative offset enables character equivalence classes. An explicit
 * zero transition blocks inheritance from the fallback state. */
static struct yysvf *yystep(struct yysvf *s, int c)
{
    int off, i;

    for (; s; s = s->yyother) {
        off = s->yystoff;
        if (!off) continue;
        i = abs(off) + c;
        if (i <= YYTOP && yycrank[i].verify == s - yysvec)
            return yysvec + yycrank[i].advance;
#ifdef YYOPTIM
        if (off < 0) {
            i = -off + yymatch[c];
            if (i <= YYTOP && yycrank[i].verify == s - yysvec)
                return yysvec + yycrank[i].advance;
        }
#endif
    }
    return yysvec;
}

int yyback(int *p, int rule)
{
    if (p) while (*p) if (*p++ == rule) return 1;
    return 0;
}

int yylook(void)
{
    struct yysvf *s;
    int base, n, best, rule, c;

    for (;;) {
        base = yymorfg ? yyleng : 0;
        yymorfg = 0;
        n = best = base;
        rule = 0;
        s = yybgin + (yyprevious == YYNEWLINE);
        while ((c = yyinput()) != 0) {
            s = yystep(s, c);
            if (s == yysvec) {
                yyunput(c);
                break;
            }
            if (n >= YYLMAX - 1) {
                fprintf(stderr, "Lex token too long\n");
                exit(1);
            }
            yytext[n++] = c;
            yyhistory[n] = s;
            /* Stops are sorted in source order. The last accepting
             * state wins, with the first rule breaking ties. */
            if (s->yystops && *s->yystops > 0) {
                best = n;
                rule = *s->yystops;
            }
        }
        if (!rule && n == base) {
            c = yyinput();
            if (!c) return 0;
            output(c);
            yyprevious = c;
            continue;
        }
        if (!rule) best = base + 1;
        else if (yyextra[rule]) {
            /* The negative stop marks the start of trailing context. */
            while (best > base && !yyback(yyhistory[best]->yystops, -rule))
                --best;
            if (best == base) {
                fprintf(stderr, "Invalid Lex trailing context\n");
                exit(1);
            }
        }
        while (n > best) yyunput((Uchar)yytext[--n]);
        yyprevious = (Uchar)yytext[n - 1];
        if (!rule) {
            output(yyprevious);
            continue;
        }
        yyestate = yyhistory[n];
        yytext[n] = 0;
        yyleng = n;
        return rule;
    }
}
