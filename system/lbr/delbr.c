/*
 * A program to extract all files from a "Novosielski" archive (foo.LBR)
 *
 *	Jeff Martin, 10/9/82
 *
 *	01/02/27 - Extracts any number of members, never onto the library
 *		   or to a name with wildcards. Aztec C only.
 *
 *	07/28/84 - Fixed __AZTEC__ conditional defines.  (Tried it this
 *		   time, instead of guessing). Removed DESMET stuff,
 *		   as the Read() function dosen't always know how many
 *		   bytes it has read!  That didn't work too well. <pjh>
 *
 *	06/10/84 - Kludged up to work with a variety of unix-like compilers.
 *		   BUFFERING added. <pjh>
 *
 *	04/07/84 - reworked to compile under DeSmet 'C' Compiler
 *		   for use under CP/M-86   Peter A. Polansky
 *
 *	01/01/83 - Bug in large LBR files removed. --JEC
 *
 *	11/12/83 - CP/M 68k version created.  Jim Cathey
 *
 *	01/03/83 - BDS version reworked to provide the generally-useful
 *		   getldir() function --JCM
 *
 *	01/02/83 - BDS C version created --JCM
 *
 *	11/27/82 - Fixed bug that was causing one-sector files to
 *		   be rejected as invalid directory entries  --JCM
 */

#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include "filename.h"
#include "stored.h"

#define	VERSION		"1.2 02-Jan-27 Aztec"
long	lseek();
unsigned getword();

#define NAMESIZE 	13	/* Max chars in filename.typ, plus null */
#define SECSIZ		128
#define BUFFSIZ		16384	/* be sure this is a multiple of 128 */
#define MAXDIR		1024	/* Assume dir is bad if > this many sectors */
#define ERR		(-1)

main(argc, argv)
int	argc;
char	*argv[];
{
	char	*s, *buf;
	char	filename[128 + 4];	/* command tail + type */
	char	name[NAMESIZE];
	FILE	*dir;
	int	fdi, fdo;		/* file descriptors */
	int	left, status;
	long	offset;
	unsigned size;

	while (--argc > 0 && (*++argv)[0] == '-') {
		for (s = argv[0]+1; *s != '\0'; s++) {
			switch (*s) {
				default:
					printf("Illegal Option: '%c'\n", *s);
					argc = 0;
					break;
			}
		}
	}
	if (argc != 1) {
		printf("delbr v%s\n",VERSION);
		printf("Usage: delbr filename(.LBR assumed)\n");
		printf("Strip all files from a \"Novosielski\" archive.\n");
		exit(1);
	}
	
	if (!(buf=malloc(BUFFSIZ)))	/* get memory for buffer */
	{
		printf("Not enough memory.  ALLOC returned NULL\n");
		exit(2);
	}
	strcpy(filename,argv[0]);
	strcat(filename,".lbr");
	upcase(filename);

	if ((dir = fopen(filename, "r")) == 0 ||
	    (fdi = open(filename, O_RDONLY)) == ERR) {
		printf("Cannot open %s.\n", filename);
		exit(2);
	}
	left = opendir(dir);
	status = 0;
	while (getentry(dir, &left, name, &offset, &size)) {
		if (!stored_name_ok(name) || fs_same(name, filename)) {
			printf("Unsafe name, not extracted: %s\n", name);
			status = 2;
			continue;
		}
		if ((fdo = creat(name, 0666)) == ERR) {
			printf("Cannot create %s.\n", name);
			exit(2);
		}
		printf("Extracting: %-12s\n", name);
		copy(fdi, fdo, offset, size, buf);
		if (close(fdo) == ERR) {
			printf("\nError closing this entry - aborting.\n");
			exit(2);
		}
	}
	printf("\n");
	fclose(dir);
	close(fdi);
	exit(status);
}

/*
 * Copy size sectors at a byte offset of the library to the open file fdo.
 */
copy(fdi, fdo, offset, size, buf)
int	fdi, fdo;
long	offset;
unsigned size;
char	*buf;
{
	int	didRead;
	unsigned toRead;

	if (lseek(fdi, offset, 0) == ERR) {
		printf("\nError seeking this entry - aborting.\n");
		exit(2);
	}
	for ( ; size != 0; size -= toRead / SECSIZ) {
		toRead = size < BUFFSIZ / SECSIZ ? size * SECSIZ : BUFFSIZ;
		if ((didRead= read(fdi, buf, toRead)) != toRead) {
		  printf("\nError reading this entry - aborting.  Read %u bytes\n",didRead);
		  exit (2);
		}
		if (write(fdo, buf, toRead) != toRead) {
		  printf("\nError writing this entry - aborting.\n");
		  exit (2);
		}
	}
}

/*
 * Read the directory's own entry. Returns the number of entries after it.
 */
opendir(dir)
FILE *dir;
{
	unsigned sectors;

	if (getc(dir) != 0)
		damaged();
	fskip(dir, 13); /* Point to dir size */
	sectors = getword(dir);
	if (sectors == 0 || sectors > MAXDIR)
		damaged();
	fskip(dir, 16); /* Skip unused dir bytes */
	return sectors * 4 - 1;
}

/*
 * Read entries up to the next live one.
 *
 *   dir - library, positioned after the previous entry.
 *   left - number of entries not read yet, updated.
 *   name, offset, size - the entry's file name, position in bytes and
 *	length in CP/M sectors.
 *
 *   Returns 0 when there are no more entries.
 */
getentry(dir, left, name, offset, size)
FILE *dir;
int *left;
char *name;
long *offset;
unsigned *size;
{
	int	c, i;

	while (*left > 0) {
		--*left;
		if ((c = getc(dir)) != 0) {  /* Ignore defunct entries in dir */
			if (c == EOF)
				damaged();
			fskip(dir, 31);
			continue;
		}
		for (i=1; i<=11; i++) {
			if (i == 9)
				*name++ = '.';
			c = getc(dir) & 0x7f;
			if(c != ' ')
				*name++ = c == ';' ? '.' : toupper(c);
		}
		*name = '\0';
		*offset = (long) getword(dir) * SECSIZ;
		*size = getword(dir);
		fskip(dir, 16); /* Skip unused dir bytes */
		if (feof(dir))
			damaged();
		return 1;
	}
	return 0;
}

/*
 * Read a 16-bit value, low byte first
 */
unsigned getword(file)
FILE *file;
{
	unsigned low;

	low = getc(file) & 0xff;
	return low | (getc(file) & 0xff) << 8;
}

damaged()
{
	printf("The library directory is damaged.\n");
	exit(2);
}

/*
 * Skip specified number of bytes in the specified file
 */
fskip(file, bytes)
FILE *file;
int bytes;
{
	while (bytes-- > 0)
		getc(file);
}

/*
 * Uppercase a string
 */
upcase(str)
char *str;
{
	for ( ; *str; ++str)
		*str = toupper(*str);
}
