#include <stdio.h>
#include <ctype.h>
#include "awk.h"
#include "token.h"

#define MAXLONG 2147483647.0	/* a number converted through a long is below it */
#define MAXWHOLE 1e15		/* a whole number printed with all its digits is below it */

double floor();

cell *symtab[MAXSYM];	/* symbol table pointers */

char	**FS;	/* initial field sep */
char	**RS;	/* initial record sep */
char	**OFS;	/* output field sep */
char	**ORS;	/* output record sep */
char	**OFMT;	/*output format for numbers*/
awkfloat *NF;	/* number of fields in current record */
awkfloat *NR;	/* number of current record */
char	**FILENAME;	/* current filename argument */

cell	*recloc;	/* location of record */
cell	*nrloc;		/* NR */
cell	*nfloc;		/* NF */

syminit()
{
	setsymtab("0", tostring("0"), 0.0, NUM|STR|CON|FLD, symtab);
	/* this one is used for if(x)... tests: */
	setsymtab("$zero&null", tostring(""), 0.0, NUM|STR|CON|FLD, symtab);
	recloc = setsymtab("$record", record, 0.0, STR|FLD, symtab);
	FS = &setsymtab("FS", tostring(" "), 0.0, STR|FLD, symtab)->sval;
	RS = &setsymtab("RS", tostring("\n"), 0.0, STR|FLD, symtab)->sval;
	OFS = &setsymtab("OFS", tostring(" "), 0.0, STR|FLD, symtab)->sval;
	ORS = &setsymtab("ORS", tostring("\n"), 0.0, STR|FLD, symtab)->sval;
	OFMT = &setsymtab("OFMT", tostring("%.6g"), 0.0, STR|FLD, symtab)->sval;
	FILENAME = &setsymtab("FILENAME", EMPTY, 0.0, STR|FLD, symtab)->sval;
	nfloc = setsymtab("NF", EMPTY, 0.0, NUM, symtab);
	NF = &nfloc->fval;
	nrloc = setsymtab("NR", EMPTY, 0.0, NUM, symtab);
	NR = &nrloc->fval;
}

cell **makesymtab()
{
	int i;
	cell **cp;

	cp = (cell **) alloc(MAXSYM * sizeof(cell *));
	for (i = 0; i < MAXSYM; i++)
		cp[i] = 0;
	return(cp);
}

freesymtab(ap)	/* free symbol table */
cell *ap;
{
	cell *cp, **tp;
	int i;

	if (!(ap->tval & ARR))
		return;
	tp = (cell **) ap->sval;
	for (i = 0; i < MAXSYM; i++) {
		for (cp = tp[i]; cp != NULL; cp = cp->nextval) {
			strfree(cp->nval);
			strfree(cp->sval);
			free(cp);
		}
	}
	xfree(tp);
}

cell *setsymtab(n, s, f, t, tab)
char *n, *s;
awkfloat f;
unsigned t;
cell **tab;
{
	register h;
	register cell *p;
	cell *lookup();

	if (n != NULL && (p = lookup(n, tab, 0)) != NULL) {
		if (s != EMPTY ) xfree(s); /* careful here */
		return(p);
	}
	p = (cell *) alloc(sizeof(cell));
	p->nval = tostring(n);
	p->sval = s;
	p->fval = f;
	p->tval = t;
	h = hash(n);
	p->nextval = tab[h];
	tab[h] = p;
	return(p);
}

hash(s)	/* form hash value for string s */
register unsigned char *s;
{
	register int hashval;

	for (hashval = 0; *s != '\0'; )
		hashval += *s++;
	return(hashval % MAXSYM);
}

cell *lookup(s, tab, flag)	/* look for s in tab, flag must match*/
register char *s;
cell **tab;
{
	register cell *p;

	for (p = tab[hash(s)]; p != NULL; p = p->nextval)
		if (strcmp(s, p->nval) == 0 &&
			(flag == 0 || flag == p->tval))
			return(p);	/* found it */
	return(NULL);	/* not found */
}

awkfloat setfval(vp, f)
register cell *vp;
awkfloat f;
{
	checkval(vp);
	if (vp == recloc)
		error(FATAL, "can't set $0");
	vp->tval &= ~STR;	/* mark string invalid */
	vp->tval |= NUM;	/* mark number ok */
	if ((vp->tval & FLD) && isnull(vp->nval))
		donerec = 0;
	return(vp->fval = f);
}

char *setsval(vp, s)
register cell *vp;
char *s;
{
	checkval(vp);
	if (vp == recloc)
		error(FATAL, "can't set $0");
	vp->tval &= ~NUM;
	vp->tval |= STR;
	if ((vp->tval & FLD) && isnull(vp->nval))
		donerec = 0;
	if (!(vp->tval&FLD))
		strfree(vp->sval);
	vp->tval &= ~FLD;
	return(vp->sval = tostring(s));
}

awkfloat getfval(vp)
register cell *vp;
{

	if (vp->sval == record && donerec == 0)
		recbld();
	checkval(vp);
	if ((vp->tval & NUM) == 0) {
		/* the problem is to make non-numeric things */
		/* have unlikely numeric variables, so that */
		/* $1 == $2 comparisons sort of make sense when */
		/* one or the other is numeric */
		if (isnumber(vp->sval)) {
			vp->fval = atof(vp->sval);
			if (!(vp->tval & CON))	/* don't change type of a constant */
				vp->tval |= NUM;
		}
		else
			vp->fval = 0.0;	/* not a very good idea */
	}
	return(vp->fval);
}

char *getsval(vp)
register cell *vp;
{
	char s[NUMLEN];

	if (vp->sval == record && donerec == 0)
		recbld();
	checkval(vp);
	if ((vp->tval & STR) == 0) {
		if (!(vp->tval&FLD))
			strfree(vp->sval);
		if (vp->fval > -MAXLONG && vp->fval < MAXLONG && (long)vp->fval==vp->fval)
			sprintf(s, "%ld", (long)vp->fval);
		else if (vp->fval > -MAXWHOLE && vp->fval < MAXWHOLE && floor(vp->fval)==vp->fval)
			sprintf(s, "%.0f", vp->fval);
		else
			numtext(s, *OFMT, vp->fval);
		vp->sval = tostring(s);
		vp->tval &= ~FLD;
		vp->tval |= STR;
	}
	return(vp->sval);
}

/*
 * The text of x for a %e, %f or %g format. Aztec's %g keeps the zeros
 * that end a fraction; they are taken out here, before any padding.
 */
numtext(out, fmt, x)
char *out, *fmt;
awkfloat x;
{
	char num[NUMLEN], spec[50];
	register char *p, *q;

	if (fmt[strlen(fmt) - 1] != 'g') {
		sprintf(out, fmt, x);
		return;
	}
	for (p = fmt; *p != '.' && *p != 'g'; p++)
		;
	spec[0] = '%';
	strcpy(spec + 1, p);		/* the precision alone */
	sprintf(num, spec, x);
	for (p = num; *p && *p != '.'; p++)
		;
	if (*p) {
		for (q = p + 1; isdigit(*q); q++)
			;		/* q: the exponent, or the end */
		for (p = q; p[-1] == '0'; p--)
			;
		if (p[-1] == '.')
			p--;
		while (*p++ = *q++)
			;
	}
	strcpy(spec, fmt);
	for (p = spec; *p != '.' && *p != 'g'; p++)
		;
	strcpy(p, "s");			/* the width, as for a string */
	sprintf(out, spec, num);
}

checkval(vp)
register cell *vp;
{
	if (vp->tval & ARR)
		error(FATAL, "illegal reference to array %s", vp->nval);
	if ((vp->tval & (NUM | STR)) == 0)
		error(FATAL, "funny variable %s", vp->nval);
}

/* Memory from the heap; the program stops when there is none left. */
char *alloc(n)
unsigned n;
{
	char *p;

	if ((p = malloc(n)) == NULL)
		error(FATAL, "out of memory");
	return(p);
}

char *tostring(s)
register char *s;
{
	register char *p;

	p = alloc(strlen(s)+1);
	strcpy(p, s);
	return(p);
}
