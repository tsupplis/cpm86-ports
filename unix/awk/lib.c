#include <stdio.h>
#include <ctype.h>
#include "awk.h"
#include "token.h"

static FILE	*infile	= NULL;
static int	inended;	/* the open file met its end */
static char	**innames;	/* input files not read yet */
static int	nnames;
static int	console;	/* no file was named: the console is the input */
char	record[RECSIZE];
static char	fields[RECSIZE + 2];	/* each field and its zero, and a last zero */
char	EMPTY[] = "";

int	donefld;	/* 1 = implies rec broken into fields */
int	donerec;	/* 1 = record is valid (no flds have changed) */
int	mustfld;	/* 1 = NF seen, so always break*/

#define	FINIT	{EMPTY, EMPTY, 0.0, FLD|STR}
static cell fldtab[MAXFLD] = {	/*room for fields */
	{ "$record", record, 0.0, STR|FLD},
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT,
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT,
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT,
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT,
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT,
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT,
	FINIT, FINIT, FINIT, FINIT, FINIT, FINIT, FINIT
};
static int	maxfld	= 0;	/* last used field */

/* a and b are what the message's % items name: strings or ints. */
error(f, s, a, b)
int f;
char *s, *a, *b;
{
	fprintf(stderr, "awk: ");
	fprintf(stderr, s, a, b);
	fprintf(stderr, "\n");
	if (NR && *NR > 0)
		fprintf(stderr, " record number %ld\n", (long)*NR);
	if (f)
		exit(2);
}

/* The files that getrec reads, in order; the console when there is none. */
setinput(names, n)
char **names;
int n;
{
	innames = names;
	console = n == 0;
	nnames = console ? 1 : n;
}

static int
rdchar()
{
	register c;

	/* Aztec agetc may resume after a text EOF marker on another call. */
	if (inended)
		return(EOF);
	if ((c = agetc(infile)) == EOF)
		inended = 1;
	return(c);
}

static char *
store(rr, c)
register char *rr;
int c;
{
	if (rr >= record + RECSIZE - 1) {
		*rr = 0;
		error(FATAL, "record `%.20s...' too long", record);
	}
	*rr++ = c;
	return(rr);
}

getrec()
{
	register char *rr;
	register c, sep;

	donefld = 0;
	donerec = 1;
	record[0] = 0;
	while (nnames > 0) {
		if (infile == NULL) {	/* have to open a new file */
			if (console)
				infile = stdin;
			else {
				*FILENAME = *innames;
				if ((infile = fopen(*innames, "r")) == NULL)
					error(FATAL, "cannot open %s", *innames);
			}
			inended = 0;
		}
		if ((sep = **RS) == 0)
			sep = '\n';
		for (rr = record; ; ) {
			while ((c=rdchar()) != sep && c != EOF)
				rr = store(rr, c);
			if (**RS == sep || c == EOF)
				break;
			if ((c = rdchar()) == '\n' || c == EOF)	/* 2 in a row */
				break;
			rr = store(rr, '\n');
			rr = store(rr, c);
		}
		*rr = 0;
		if (mustfld)
			fldbld();
		if (c != EOF || rr > record) {	/* normal record */
			recloc->tval &= ~NUM;
			recloc->tval |= STR;
			++nrloc->fval;
			nrloc->tval &= ~STR;
			nrloc->tval |= NUM;
			return(1);
		}
		/* EOF arrived on this file; set up next */
		if (!console)
			fclose(infile);
		infile = NULL;
		nnames--;
		innames++;
	}
	return(0);	/* true end of file */
}

fldbld()
{
	register char *r, *fr, sep;
	int i, j;

	r = record;
	fr = fields;
	i = 0;	/* number of fields accumulated here */
	if ((sep = **FS) == ' ')
		for (i = 0; ; ) {
			while (*r == ' ' || *r == '\t' || *r == '\n')
				r++;
			if (*r == 0)
				break;
			i++;
			if (i >= MAXFLD)
				error(FATAL, "record `%.20s...' has too many fields", record);
			if (!(fldtab[i].tval&FLD))
				strfree(fldtab[i].sval);
			fldtab[i].sval = fr;
			fldtab[i].tval = FLD | STR;
			do
				*fr++ = *r++;
			while (*r != ' ' && *r != '\t' && *r != '\n' && *r != '\0');
			*fr++ = 0;
		}
	else if (*r != 0)	/* if 0, it's a null field */
		for (;;) {
			i++;
			if (i >= MAXFLD)
				error(FATAL, "record `%.20s...' has too many fields", record);
			if (!(fldtab[i].tval&FLD))
				strfree(fldtab[i].sval);
			fldtab[i].sval = fr;
			fldtab[i].tval = FLD | STR;
			while (*r != sep && *r != '\n' && *r != '\0')	/* \n always a separator */
				*fr++ = *r++;
			*fr++ = 0;
			if (*r++ == 0)
				break;
		}
	*fr = 0;
	for (j=MAXFLD-1; j>i; j--) {	/* clean out junk from previous record */
		if (!(fldtab[j].tval&FLD))
			strfree(fldtab[j].sval);
		fldtab[j].tval = STR | FLD;
		fldtab[j].sval = EMPTY;
	}
	maxfld = i;
	donefld = 1;
	for(i=1; i<=maxfld; i++)
		if(isnumber(fldtab[i].sval)) {
			fldtab[i].fval = atof(fldtab[i].sval);
			fldtab[i].tval |= NUM;
		}
	setfval(lookup("NF", symtab, 0), (awkfloat) maxfld);
}

recbld()
{
	int i;
	register char *r, *p;

	if (donefld == 0 || donerec == 1)
		return;
	r = record;
	for (i = 1; i <= *NF && i < MAXFLD; i++) {
		p = getsval(&fldtab[i]);
		if (r + strlen(p) + 1 > record + RECSIZE) {
			*r = 0;
			error(FATAL, "built giant record `%.20s...'", record);
		}
		while (*r++ = *p++)
			;
		*(r-1) = **OFS;
	}
	if (r > record)
		r--;
	*r = '\0';
	recloc->tval = STR | FLD;
}

cell *fieldadr(n)
{
	if (n < 0 || n >= MAXFLD)
		error(FATAL, "trying to access field %d", n);
	return(&fldtab[n]);
}

int	errorflag	= 0;

yyerror(s)
        char *s;
{
	fprintf(stderr, "awk: %s near line %d\n", s, lineno);
	errorflag = 2;
}

#define	MAXEXPON	38	/* maximum exponenet for fp number */

isnumber(s)
register char *s;
{
	register d1, d2;
	int point;
	char *es;

	if (s == NULL)
		return (0);
	d1 = d2 = point = 0;
	while (*s == ' ' || *s == '\t' || *s == '\n')
		s++;
	if (*s == '\0')
		return(0);	/* empty stuff isn't number */
	if (*s == '+' || *s == '-')
		s++;
	if (!isdigit(*s) && *s != '.')
		return(0);
	if (isdigit(*s)) {
		do {
			d1++;
			s++;
		} while (isdigit(*s));
	}
	if(d1 >= MAXEXPON)
		return(0);	/* too many digits to convert */
	if (*s == '.') {
		point++;
		s++;
	}
	if (isdigit(*s)) {
		d2++;
		do {
			s++;
		} while (isdigit(*s));
	}
	if (!(d1 || point && d2))
		return(0);
	if (*s == 'e' || *s == 'E') {
		s++;
		if (*s == '+' || *s == '-')
			s++;
		if (!isdigit(*s))
			return(0);
		es = s;
		do {
			s++;
		} while (isdigit(*s));
		if (s - es > 2)
			return(0);
		else if (s - es == 2 && 10 * (*es-'0') + *(es+1)-'0' >= MAXEXPON)
			return(0);
	}
	while (*s == ' ' || *s == '\t' || *s == '\n')
		s++;
	if (*s == '\0')
		return(1);
	else
		return(0);
}
