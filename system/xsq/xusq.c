static char *sccsid = "@(#)usq.c        1.7u (UCF) 82/12/15";
/*
 * 	usq.c - CP/M compatible file unsqueezer utility
 *
 *	compile as follows:
 *	cc [-DVAX] -O usq.c -o usq
 *	   (define VAX only if running on VAX)
 */

#include <stdio.h>
#include <signal.h>
#include <ctype.h>
#include "filename.h"
#include "stored.h"
#include "unsq.h"

#define TRUE 1
#define FALSE 0
#define ERROR (-1)
#define PATHLEN	312	/* Number of characters allowed in pathname */
#define OK 0

#ifdef VAX   /* then we don't want 32 bit integers */

typedef short INT;
typedef unsigned short UNSIGNED;

#else   /*  16 bit machines  */

typedef int INT;
typedef unsigned UNSIGNED;

#endif

INT MakeLCPathname=TRUE;	/* translate pathname to lc if all caps */
INT Nlmode=FALSE;		/* zap cr's if true */
INT Inbackground = FALSE;

main(argc, argv)
char *argv[];
{
	register char *cp;
	register INT npats=0;
	char **patts;
	INT n, errorstat;

	if (signal(SIGINT, SIG_IGN)==SIG_IGN)
		Inbackground++;
	else
		signal(SIGINT, SIG_DFL);
#ifdef SIGHUP	/* not in the Aztec CP/M-86 signal.h */
	signal(SIGHUP, SIG_IGN);
#endif
	errorstat=0;
	if(argc<2)
		goto usage;
	while (--argc) {
		cp = *++argv;
		if(*cp == '-') {
			while( *++cp) {
				switch(*cp) {
				case 'n':
				case 'N':
					Nlmode=TRUE; break;
				case 'u':
				case 'U':
					MakeLCPathname=FALSE; break;
				default:
					goto usage;
				}
			}
		}
		else if( !npats && argc>0) {
			if(argv[0][0]) {
				npats=argc;
				patts=argv;
			}
		}
	}
	if(npats < 1) {
usage:
		fprintf(stderr,"Usage: usq [-nu] file ...\n");
		fprintf(stderr,"\t-n Nlmode: remove carriage returns\n");
		fprintf(stderr,"\t-u preserve Uppercase pathnames\n");
		exit(1);
	}
	for(n=0; n<npats; ++n)
		errorstat |= squeeze(patts[n]);
	exit(errorstat != 0);
}

FILE *in, *out;
char *rindex();
squeeze(fname)
char *fname;
{
	register INT c;
	INT status;
	register char *p;
	register UNSIGNED crc;
	UNSIGNED filecrc;
	char stored[PATHLEN];		/* Original file name */
	char *origname;			/* ... without drive */

	crc=0;

	if((in=fopen( fname, "r"))==NULL) {
		fprintf(stderr, "usq: can't open %s\n", fname);
		return ERROR;
	}
	if((status = sq_open(in, stored, sizeof(stored), &filecrc)) != SQ_OK) {
		fprintf(stderr, "usq: %s %s\n", fname, sq_message(status));
		fclose(in);
		return ERROR;
	}
	/* Get translated output bytes and write file */
	origname = (p = rindex(stored, ':')) ? p + 1 : stored;
	if(MakeLCPathname && !IsAnyLower(origname))
		uncaps(origname);
	for(p=origname; *p; ++p)		/* change / to _ */
		if( *p == '/')
			*p = '_';
	if(!stored_name_ok(origname) || fs_same(origname, fname)) {
		fprintf(stderr, "usq: %s has unsafe original filename %s\n", fname, origname);
		fclose(in);
		return ERROR;
	}
	if (!Inbackground)
		fprintf(stderr, "usq: %s -> %s\n",fname,origname);
	if((out=fopen(origname, "w"))==NULL) {
		fprintf(stderr, "usq: can't create %s\n", origname);
		fclose(in);
		return ERROR;
	}
	status = OK;
	while ((c = sq_getc()) != EOF) {
		crc += (UNSIGNED) c;
		if ( c == '\r' && Nlmode)
			continue;
		if(putc(c, out) == EOF) {
			fprintf(stderr, "usq: write error in %s\n", origname);
			status = ERROR;
			break;
		}
	}
	if(ferror(in)) {
		fprintf(stderr, "usq: read error in %s\n", fname);
		status = ERROR;
	}
	fclose(in);
	if(fflush(out) != 0) {
		fprintf(stderr, "usq: flush error in %s\n", origname);
		status = ERROR;
	}
	if(fclose(out) != 0) {
		fprintf(stderr, "usq: close error in %s\n", origname);
		status = ERROR;
	}
	if(status != OK)
		return ERROR;
	if((status = sq_status()) != SQ_OK) {
		fprintf(stderr, "usq: %s %s\n", fname, sq_message(status));
		return ERROR;
	}
	if( crc != filecrc ) {
		fprintf(stderr, "usq: bad checksum in %s\n", fname);
		fflush(stdout);
		return(ERROR);
	}
	return(OK);
}

/* make string s lower case */
uncaps(s)
char *s;
{
	for( ; *s; ++s)
		if(isupper(*s))
			*s = tolower(*s);
}


/*
 * IsAnyLower returns TRUE if string s has lower case letters.
 */
IsAnyLower(s)
char *s;
{
	for( ; *s; ++s)
		if (islower(*s))
			return(TRUE);
	return(FALSE);
}
