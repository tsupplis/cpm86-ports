/* xlio - xlisp i/o routines */

#include <stdio.h>

#include "xlisp.h"

/* global variables */
int (*xlgetc)();
int xlpvals;
int xlplevel;

/* local variables */
static int prompt;
static FILE *ifp;

/* tgetc - get a character from the terminal */
static int tgetc()
{
    int ch;

    /* prompt if necessary */
    if (prompt) {
	if (xlplevel > 0)
	    printf("%d> ",xlplevel);
	else
	    printf("> ");
	prompt = FALSE;
    }

    /* get the character */
    ch = getc(stdin);

    /* CP/M EOF (^Z) and Unix EOF (^D) both signal end-of-input */
    if (ch == '\032' || ch == '\004')
	return (EOF);

    if (ch == '\n')
	prompt = TRUE;

    /* return the character */
    return (ch);
}

/* closein - close the input file, if any */
static closein()
{
    if (ifp != 0)
	fclose(ifp);
    ifp = 0;
}

/* xltin - setup terminal input */
int xltin(flag)
  int flag;
{
    /* flush line if flag is set */
    if (flag & !prompt)
	while (tgetc() != '\n')
	    ;

    /* initialize */
    closein();
    prompt = TRUE;
    xlplevel = 0;
    xlgetc = tgetc;
    xlpvals = TRUE;
}

/* fgetcx - get a character from a file */
static int fgetcx()
{
    int ch;

    /* get a character -- ^Z or a null pads the last record of a CP/M file */
    if ((ch = getc(ifp)) <= 0 || ch == '\032') {
	closein();
	xlgetc = tgetc;
	xlpvals = TRUE;
	return (tgetc());
    }

    /* return it */
    return (ch);
}

/* xlfin - setup file input */
xlfin(str)
  char *str;
{
    FILE *fp;
#ifdef DEFEXT
    char fname[100];

    if (strlen(str) >= sizeof(fname) ||
	(strchr(str,'.') == 0 && strlen(str) > sizeof(fname)-5)) {
	printf("can't open input: file name too long\n");
	return;
    }

    /* create the file name */
    strcpy(fname,str);

    /* check for extension */
    if (strchr(fname,'.') == 0)
	strcat(fname,".lsp");
#else
#define fname str
#endif

    /* open the input file */
    if ((fp = fopen(fname,"r")) == 0) {
	printf("can't open \"%s\" for input\n",fname);
	return;
    }

    /* setup input from the file, which replaces one still being read */
    closein();
    ifp = fp;
    xlgetc = fgetcx;
    xlpvals = FALSE;
}
