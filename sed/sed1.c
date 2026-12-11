#include <stdio.h>
#include <stdlib.h>
#include "sed.h"

#define PAGELEN 23
extern int oflag;
static int lookchar;

static void
conputs(s)
char *s;
{
	while (*s)
		bdos(2, *s++);
}

static void
pageline()
{
	int c;

	if (oflag || !pflag || ++plines < PAGELEN)
		return;
	plines = 0;
    fflush(stdout);
    conputs("[more]");
	while ((c = bdos(6, 0xFF) & 0xFF) == 0)
		continue;
	conputs("\r                                        \r");
	if (c == 3)
		exit(0);
}

/* Count every emitted newline, including N/H/G multi-line pattern spaces. */
static void
outchar(c)
int c;
{
    if (aputc(c, stdout) == EOF) exit(2);
    if (c == '\n') pageline();
}

static void
outstring(s)
char *s;
{
    while (*s) outchar(*s++);
}

int	 match(char *, int);
int	 advance(char *, char *);
int	 substitute(union reptr *);
void	 dosub(char *);
char	*place(char *, char *, char *);
void	 command(union reptr *);
char	*gline(char *, FILE *);
int	 ecmp(char *, char *, int);
void	 arout();

char	*trans[040]  = {
	"\\01",
	"\\02",
	"\\03",
	"\\04",
	"\\05",
	"\\06",
	"\\07",
	"<-",
	">-",
	"\n",
	"\\13",
	"\\14",
	"\\15",
	"\\16",
	"\\17",
	"\\20",
	"\\21",
	"\\22",
	"\\23",
	"\\24",
	"\\25",
	"\\26",
	"\\27",
	"\\30",
	"\\31",
	"\\32",
	"\\33",
	"\\34",
	"\\35",
	"\\36",
	"\\37"
};
char	rub[] = {"\177"};

/* Keep one character of lookahead across the input list. An empty
 * trailing file contributes no lines and cannot move the $ address. */
static void next_input(void)
{
	while (lookchar == EOF && eargc > 0) {
		if (finp != stdin)
			fclose(finp);
		finp = fopen(*eargv, "r");
		if (!finp) {
			fprintf(stderr, "Cannot open %s\n", *eargv);
			exit(2);
		}
		++eargv;
		--eargc;
		lookchar = agetc(finp);
	}
}

void
execute(void)
{
	register char *p1, *p2;
	register union reptr *ipc;
	int c;
	char *execp;

	finp = stdin;
	lookchar = eargc ? EOF : agetc(stdin);
	next_input();

	ebp = ibuf;
	cbp = ibuf;

	for(;;) {
		if((execp = gline(linebuf, finp)) == badp) {
			if (finp != stdin) fclose(finp);
			return;
		}
		spend = execp;

		for(ipc = ptrspace; ipc->A.command; ) {

			p1 = ipc->A.ad1;
			p2 = ipc->A.ad2;

			if(p1) {

				if(ipc->A.inar) {
					if(*p2 == CEND) {
						p1 = 0;
					} else if(*p2 == CLNUM) {
						c = p2[1];
						if(lnum > tlno[c]) {
							ipc->A.inar = 0;
							if(ipc->A.negfl)
								goto yes;
							ipc++;
							continue;
						}
						if(lnum == tlno[c]) {
							ipc->A.inar = 0;
						}
					} else if(match(p2, 0)) {
						ipc->A.inar = 0;
					}
				} else if(*p1 == CEND) {
					if(!dolflag) {
						if(ipc->A.negfl)
							goto yes;
						ipc++;
						continue;
					}

				} else if(*p1 == CLNUM) {
					c = p1[1];
					if(lnum != tlno[c]) {
						if(ipc->A.negfl)
							goto yes;
						ipc++;
						continue;
					}
					if(p2)
						ipc->A.inar = 1;
				} else if(match(p1, 0)) {
					if(p2)
						ipc->A.inar = 1;
				} else {
					if(ipc->A.negfl)
						goto yes;
					ipc++;
					continue;
				}
			}

			if(ipc->A.negfl) {
				ipc++;
				continue;
			}
	yes:
			command(ipc);

			if(delflag)
				break;

			if(jflag) {
				jflag = 0;
				if((ipc = ipc->B.lb1) == 0) {
					ipc = ptrspace;
					break;
				}
			} else
				ipc++;

		}
		if(!nflag && !delflag) {
			for(p1 = linebuf; p1 < spend; p1++)
				outchar(*p1);
			outchar('\n');

		}

		if(aptr > abuf) {
			arout();
		}

		delflag = 0;

	}
}

int
match(expbuf, gf)
char	*expbuf;
int	 gf;
{
	register char	*p1, *p2, c;

	if(gf) {
		if(*expbuf)	return(0);
		p1 = linebuf;
		p2 = genbuf;
		while(*p1++ = *p2++);
		locs = p1 = loc2;
	} else {
		p1 = linebuf;
		locs = 0;
	}

	p2 = expbuf;
	if(*p2++) {
		loc1 = p1;
		if(*p2 == CCHR && p2[1] != *p1)
			return(0);
		return(advance(p1, p2));
	}

	/* fast check for first character */

	if(*p2 == CCHR) {
		c = p2[1];
		do {
			if(*p1 != c)
				continue;
			if(advance(p1, p2)) {
				loc1 = p1;
				return(1);
			}
		} while(*p1++);
		return(0);
	}

	do {
		if(advance(p1, p2)) {
			loc1 = p1;
			return(1);
		}
	} while(*p1++);
	return(0);
}

int
advance(alp, aep)
char	*alp, *aep;
{
	register char *lp, *ep, *curlp;
	char	c;
	char *bbeg;
	int	ct;

/*fprintf(stderr, "*lp = %c, %o\n*ep = %c, %o\n", *lp, *lp, *ep, *ep);	/*DEBUG*/

	lp = alp;
	ep = aep;
	for (;;) switch (*ep++) {

	case CCHR:
		if (*ep++ == *lp++)
			continue;
		return(0);

	case CDOT:
		if (*lp++)
			continue;
		return(0);

	case CNL:
	case CDOL:
		if (*lp == 0)
			continue;
		return(0);

	case CEOF:
		loc2 = lp;
		return(1);

	case CCL:
		c = *lp++ & 0177;
		if(ep[c>>3] & bittab[c & 07]) {
			ep += 16;
			continue;
		}
		return(0);

	case CBRA:
		braslist[*ep++] = lp;
		continue;

	case CKET:
		braelist[*ep++] = lp;
		continue;

	case CBACK:
		bbeg = braslist[*ep];
		ct = braelist[*ep++] - bbeg;

		if(ecmp(bbeg, lp, ct)) {
			lp += ct;
			continue;
		}
		return(0);

	case CBACK|STAR:
		bbeg = braslist[*ep];
		ct = braelist[*ep++] - bbeg;
		curlp = lp;
		while(ecmp(bbeg, lp, ct))
			lp += ct;

		while(lp >= curlp) {
			if(advance(lp, ep))	return(1);
			lp -= ct;
		}
		return(0);


	case CDOT|STAR:
		curlp = lp;
		while (*lp++);
		goto star;

	case CCHR|STAR:
		curlp = lp;
		while (*lp++ == *ep);
		ep++;
		goto star;

	case CCL|STAR:
		curlp = lp;
		do {
			c = *lp++ & 0177;
		} while(ep[c>>3] & bittab[c & 07]);
		ep += 16;
		goto star;

	star:
		if(--lp == curlp) {
			continue;
		}

		if(*ep == CCHR) {
			c = ep[1];
			do {
				if(*lp != c)
					continue;
				if(advance(lp, ep))
					return(1);
			} while(lp-- > curlp);
			return(0);
		}

		if(*ep == CBACK) {
			c = *(braslist[ep[1]]);
			do {
				if(*lp != c)
					continue;
				if(advance(lp, ep))
					return(1);
			} while(lp-- > curlp);
			return(0);
		}

		do {
			if(lp == locs)	break;
			if (advance(lp, ep))
				return(1);
		} while (lp-- > curlp);
		return(0);

	default:
		fprintf(stderr, "RE botch, %o\n", *--ep);
	}
}

int
substitute(ipc)
union reptr	*ipc;
{
	if(match(ipc->A.re1, 0) == 0)	return(0);

	sflag = 1;
	dosub(ipc->A.rhs);

	if(ipc->A.gfl) {
		while(*loc2) {
			if(match(ipc->A.re1, 1) == 0) break;
			dosub(ipc->A.rhs);
		}
	}
	return(1);
}

void
dosub(rhsbuf)
char	*rhsbuf;
{
	register char *lp, *sp, *rp;
	int c;

	lp = linebuf;
	sp = genbuf;
	rp = rhsbuf;
	while (lp < loc1)
		*sp++ = *lp++;
	while(c = *rp++) {
		if (c == '&') {
			sp = place(sp, loc1, loc2);
			continue;
		} else if (c&0200 && (c &= 0177) >= '1' && c < NBRA+'1') {
			sp = place(sp, braslist[c-'1'], braelist[c-'1']);
			continue;
		}
		*sp++ = c&0177;
		if (sp >= &genbuf[LBSIZE])
			fprintf(stderr, "output line too long.\n");
	}
	lp = loc2;
	loc2 = sp - genbuf + linebuf;
	while (*sp++ = *lp++)
		if (sp >= &genbuf[LBSIZE]) {
			fprintf(stderr, "Output line too long.\n");
		}
	lp = linebuf;
	sp = genbuf;
	while (*lp++ = *sp++);
	spend = lp-1;
}

char *
place(asp, al1, al2)
char	*asp, *al1, *al2;
{
	register char *sp, *l1, *l2;

	sp = asp;
	l1 = al1;
	l2 = al2;
	while (l1 < l2) {
		*sp++ = *l1++;
		if (sp >= &genbuf[LBSIZE])
			fprintf(stderr, "Output line too long.\n");
	}
	return(sp);
}

void
command(ipc)
union reptr	*ipc;
{
	register int	i;
	register char	*p1, *p2, *p3;
	char	*execp;


	switch(ipc->A.command) {

		case ACOM:
			*aptr++ = ipc;
			if(aptr >= &abuf[ABUFSIZE]) {
				fprintf(stderr, "Too many appends after line %ld\n",
					lnum);
			}
			*aptr = 0;
			break;

		case CCOM:
			delflag = 1;
			if(!ipc->A.inar || dolflag) {
				for(p1 = ipc->A.re1; *p1; )
					outchar(*p1++);
				outchar('\n');

			}
			break;
		case DCOM:
			delflag++;
			break;
		case CDCOM:
			p1 = p2 = linebuf;

			while(*p1 != '\n') {
				if(*p1++ == 0) {
					delflag++;
					return;
				}
			}

			p1++;
			while(*p2++ = *p1++);
			spend = p2-1;
			jflag++;
			break;

		case EQCOM:
			sprintf(genbuf, "%ld", lnum);
            outstring(genbuf); outchar('\n');

			break;

		case GCOM:
			p1 = linebuf;
			p2 = holdsp;
			while(*p1++ = *p2++);
			spend = p1-1;
			break;

		case CGCOM:
			*spend++ = '\n';
			p1 = spend;
			p2 = holdsp;
			while(*p1++ = *p2++)
				if(p1 >= lbend)
					break;
			spend = p1-1;
			break;

		case HCOM:
			p1 = holdsp;
			p2 = linebuf;
			while(*p1++ = *p2++);
			hspend = p1-1;
			break;

		case CHCOM:
			*hspend++ = '\n';
			p1 = hspend;
			p2 = linebuf;
			while(*p1++ = *p2++)
				if(p1 >= hend)
					break;
			hspend = p1-1;
			break;

		case ICOM:
			for(p1 = ipc->A.re1; *p1; )
				outchar(*p1++);
			outchar('\n');

			break;

		case BCOM:
			jflag = 1;
			break;

		case LCOM:
			p1 = linebuf;
			p2 = genbuf;
			genbuf[72] = 0;
			while(*p1)
				if(*p1 >= 040) {
					if(*p1 == 0177) {
						p3 = rub;
						while(*p2++ = *p3++)
							if(p2 >= lcomend) {
								*p2 = '\\';
								outstring(genbuf); outchar('\n');

									p2 = genbuf;
								}
							p2--;
							p1++;
							continue;
						}
						*p2++ = *p1++;
						if(p2 >= lcomend) {
							*p2 = '\\';
							outstring(genbuf); outchar('\n');

							p2 = genbuf;
						}
					} else {
						p3 = trans[*p1-1];
						while(*p2++ = *p3++)
							if(p2 >= lcomend) {
								*p2 = '\\';
								outstring(genbuf); outchar('\n');

								p2 = genbuf;
							}
						p2--;
						p1++;
					}
				*p2 = 0;
				outstring(genbuf); outchar('\n');

				break;

		case NCOM:
			if(!nflag) {
				for(p1 = linebuf; p1 < spend; p1++)
					outchar(*p1);
				outchar('\n');

			}

			if(aptr > abuf)
				arout();
			if((execp = gline(linebuf, finp)) == badp) {
				/* End of the complete input stream. */
				delflag = 1;
				break;
			}
			spend = execp;

			break;
		case CNCOM:
			if(aptr > abuf)
				arout();
			*spend++ = '\n';
			if((execp = gline(spend, finp)) == badp) {
				/* End of the complete input stream. */
				delflag = 1;
				break;
			}
			spend = execp;
			break;

		case PCOM:
			for(p1 = linebuf; p1 < spend; p1++)
				outchar(*p1);
			outchar('\n');

			break;
		case CPCOM:
	cpcom:
			for(p1 = linebuf; *p1 != '\n' && *p1 != '\0'; )
				outchar(*p1++);
			outchar('\n');

			break;

		case QCOM:
			if(!nflag) {
				for(p1 = linebuf; p1 < spend; p1++)
					outchar(*p1);
				outchar('\n');

			}
			if(aptr > abuf)	arout();
			fclose(stdout);
			exit(0);
		case RCOM:

			*aptr++ = ipc;
			if(aptr >= &abuf[ABUFSIZE])
				fprintf(stderr, "Too many reads after line%ld\n",
					lnum);

			*aptr = 0;

			break;

		case SCOM:
			i = substitute(ipc);
			if(ipc->A.pfl && i)
				if(ipc->A.pfl == 1) {
					for(p1 = linebuf; p1 < spend; p1++)
						outchar(*p1);
					outchar('\n');

				}
				else
					goto cpcom;
			if(i && ipc->A.fcode)
				goto wcom;
			break;

		case TCOM:
			if(sflag == 0)	break;
			sflag = 0;
			jflag = 1;
			break;

		wcom:
		case WCOM:
			fprintf(ipc->A.fcode, "%s\n", linebuf);
			fflush(ipc->A.fcode);
			break;
		case XCOM:
			p1 = linebuf;
			p2 = genbuf;
			while(*p2++ = *p1++);
			p1 = holdsp;
			p2 = linebuf;
			while(*p2++ = *p1++);
			spend = p2 - 1;
			p1 = genbuf;
			p2 = holdsp;
			while(*p2++ = *p1++);
			hspend = p2 - 1;
			break;

		case YCOM:
			p1 = linebuf;
			p2 = ipc->A.re1;
			while(*p1 = p2[*p1])	p1++;
			break;
	}

}

/* A one-character lookahead preserves $ and the last unterminated line.
 * Never read again after Aztec reports a text EOF marker. */
char *
gline(addr, fin)
char *addr;
FILE *fin;
{
    char *p;
    int c;
    if (lookchar == EOF) return(badp);
    p = addr;
    while (lookchar != EOF) {
        c = lookchar;
        lookchar = agetc(fin);
        if (c == '\n') break;
        if (c && p < lbend) *p++ = c;
    }
    next_input();
    dolflag = lookchar == EOF;
    lnum++;
    *p = 0;
    return(p);
}

int
ecmp(a, b, count)
char	*a, *b;
int count;
{
	while(count--)
		if(*a++ != *b++)	return(0);
	return(1);
}

void
arout()
{
	register char	*p1;
	FILE	*fi;
	char	c;
	int	t;

	aptr = abuf - 1;
	while(*++aptr) {
		if((*aptr)->A.command == ACOM) {
			for(p1 = (*aptr)->A.re1; *p1; )
				outchar(*p1++);
			outchar('\n');

		} else {
			if((fi = fopen((*aptr)->A.re1, "r")) == NULL)
				continue;
			while((t = agetc(fi)) != EOF) {
				c = t;
				outchar(c);

			}
			fclose(fi);
		}
	}
	aptr = abuf;
	*aptr = 0;
}
