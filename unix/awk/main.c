/*
 * awk: run the program in a file over the records of text files.
 */
#include <stdio.h>
#include "awk.h"
#include "token.h"

#define PAGELEN 23

int pflag;
static int plines;

/* Same direct-console paging convention as sed/sed1.c. */
static
conputs(s)
char *s;
{
	while (*s) bdos(2, *s++);
}

/* Called for each line written to the console. */
pageline()
{
	int c;

	if (++plines < PAGELEN)
		return;
	plines = 0;
	fflush(stdout);
	conputs("[more]");
	while ((c = bdos(6, 0xFF) & 0xFF) == 0)
		continue;
	conputs("\r                                        \r");
	if (c == 3) exit(0);
}

static
usage(rc)
int rc;
{
	fprintf(stderr, "usage: awk [-p] [-o file] program [file ...]\n");
	fprintf(stderr, "program is a file of awk statements, -p page, -? help\n");
	exit(rc);
}

main(argc, argv)
int argc;
char *argv[];
{
	char *out, *prog, *opt;
	char **files;		/* the input files, moved to the front of argv */
	int c, nfiles;

	out = prog = 0;
	nfiles = 0;
	files = argv;
	while (--argc > 0) {
		opt = *++argv;
		if (*opt == '-' && opt[1]) {
			while (*++opt) {
				c = *opt;
				if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
				switch (c) {
				case 'p': pflag = 1; break;
				case 'o':
					if (--argc <= 0) usage(2);
					out = *++argv; break;
				case '?': usage(0); break;
				default: usage(2);
				}
			}
		} else if (!prog) prog = opt;
		else files[nfiles++] = opt;
	}
	if (!prog) usage(2);
	syminit();
	if (!lexopen(prog))
		error(FATAL, "cannot open %s", prog);
	yyparse();
	if (errorflag)
		exit(errorflag);
	/* Only a program that can run creates the output file. */
	if (out) {
		pflag = 0;
		if (freopen(out, "w", stdout) == NULL)
			error(FATAL, "cannot create %s", out);
	}
	setinput(files, nfiles);
	run();
	exit(errorflag);
}
