static char *sccsid = "@(#)type.c       1.7u (UCF) 82/12/15";
/*
 * 	TYPE - types regular or squeezed files
 *
 * 	Compile as follows:
 *      cc [-DVAX] -O type.c -o type
 *         (define VAX only if running on VAX)
 *
  Derived from cnode 'cat', typesq, and others. W. Earnest 5/28/82
  Credit to the following and others for parts of the software:
	Dick Greenlaw	(usq)
	Bob Mathias	(typesq)
	Steve Passe	(cnode)
	Joe Shannon	(cnode)
	Chuck Forsberg (Unix version)

Type recognizes CPMEOF (0x1A) on all files.  A header line is printed
for each file.  If the last text character of a file is not linefeed,
one is output before the header line for the next file.  If the file is
squeezed, the original filename is printed.  Quit causes type to
advance to the next file.

*/

#include <stdio.h>
#include <signal.h>
#include "unsq.h"
#define ERROR (-1)
#define OK 0
#define CPMEOF 0x1A
#define PATHLEN 128

#ifdef VAX	/*  simulate 16-bit integers and define type for uniformity */
typedef short INT;
#else		/*  if PDP-11 (or whatever), they were already 16 bits  */
typedef int INT;
#endif

INT early_exit = 0;
INT lastchar = '\n';	/* controls whether we need an extra nl after file */
FILE *infile;
char stobuf[BUFSIZ];	/* use buffered output for efficiency */

snextfil()
{
#ifdef SIGQUIT
	signal(SIGQUIT, snextfil);
#endif
	++early_exit;
}

main(p_argc, p_argv)
INT p_argc;
char **p_argv;
{
	char file[PATHLEN];
	register INT c, d, x;


#ifdef SIGQUIT	/* not in the Aztec CP/M-86 signal.h */
	if (signal(SIGQUIT, snextfil)==SIG_IGN)
		signal(SIGQUIT, SIG_IGN);
#endif
	setbuf(stdout, stobuf);
	setbuf(stderr, 0);

	if (p_argc < 2) {
		fprintf(stderr, "Usage: sqtype file ...\n");
		exit(1);
	}

	for (x = 1;x < p_argc;++x) {
		if(early_exit || lastchar != '\n')
			printf("\n");
		d= 39 - strlen(p_argv[x]);
		for (c=d; --c>=0 ;)
			putchar('=');
		printf(" %s ",p_argv[x]);
		for (c=d; --c>=0 ;)
			putchar('=');
		putchar('\n');
		fflush(stdout);
		early_exit = 0;
		switch (catvalid(file, p_argv[x])) {
		case 'q':
			switch (qsend(file)) {
			case ERROR:
				break;
			case 'a':
				send_text(file);
			}
			break;
		case 'a':
			send_text(file); break;
		case 'x':
			break;
		}
	}
	return (OK);
}

send_text(file)
char *file;
{
	register INT c, lc;

	while( ((c = getc(infile)) != EOF) && c != CPMEOF && (!early_exit) )
		putchar(lc=c);
	lastchar=c;
	fclose(infile);
	fflush(stdout);
	return (OK);
}

catvalid(pname, name)
char *pname;
char *name;
{
	if((infile=fopen(name, "r"))==NULL) {
		fprintf(stderr, "type: Can't open %s\n", name);
		return ERROR;
	}
	strcpy(pname, name);
	return ('q');
}

qsend(fname)
char *fname;
{
	register INT c, lc;
	INT status;
	unsigned sum;
	char origname[PATHLEN];		/* Original file name */

	status = sq_open(infile, origname, sizeof(origname), &sum);
	if(status == SQ_PLAIN) {
		fseek(infile, 0L, 0);	/* no rewind() in the Aztec CP/M-86 library */
		return 'a';			/* not squeezed after all */
	}
	if(status != SQ_OK) {
		fprintf(stderr, "type: %s %s\n", fname, sq_message(status));
		fclose(infile);
		return ERROR;
	}
	/* Get translated output bytes */
	printf("\n%s -> %s\n\n",fname,origname);
	lc = lastchar;
	while( ((c = sq_getc()) != EOF) && c != CPMEOF && (!early_exit) )
		putchar(lc=c);
	lastchar=lc;
	fclose(infile);
	fflush(stdout);
	if((status = sq_status()) != SQ_OK) {
		fprintf(stderr, "type: %s %s\n", fname, sq_message(status));
		return ERROR;
	}
	return OK;
}
