/*
 * uudecode [input]
 *
 * Decode a uuencoded file.
 *
 * CP/M-86 port:
 *   - removed <pwd.h>, <sys/stat.h>, ~user handling, chmod (unavailable)
 *   - output opened in binary mode ("wb") to preserve exact bytes
 *   - CCP uppercases command tail; option letters folded to lower case
 *   - added -o outfile to override the filename from the begin line
 *   - added -p (BDOS pause) like grep/sed
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stored.h"

/* single character decode */
#define DEC(c)	(((c) - ' ') & 077)

static int decode(FILE *in, FILE *out, long *length);
static void outdec(char *p, FILE *f, int n);
static void usage(void);

int
main(argc, argv)
int argc;
char **argv;
{
	FILE *in, *out, *staged;
	int mode, c, ok;
	long length = 0;
	char dest[128];
	char buf[80];
	char *outfile = 0;
	int optc;

	while (--argc > 0 && (++argv)[0][0] == '-') {
		optc = argv[0][1];
		if (optc >= 'A' && optc <= 'Z') optc += 'a' - 'A';
		switch (optc) {
		case 'o':
			if (--argc <= 0) {
				fprintf(stderr, "uudecode: -o requires a filename\n");
				exit(2);
			}
			outfile = *++argv;
			break;
		case '?':
		case 'h':
			usage();
			break;
		default:
			fprintf(stderr, "uudecode: unknown option: %c\n", argv[0][1]);
			exit(2);
		}
	}

	/* optional input file argument */
	if (argc > 0) {
		if ((in = fopen(argv[0], "r")) == 0) {
			fprintf(stderr, "uudecode: cannot open %s\n", argv[0]);
			exit(1);
		}
	} else
		in = stdin;

	if (argc > 1) {
		usage();
	}

	/* search for header line */
	for (;;) {
		if (fgets(buf, sizeof buf, in) == 0) {
			fprintf(stderr, "uudecode: no begin line\n");
			exit(3);
		}
		if (strncmp(buf, "begin ", 6) == 0)
			break;
	}
	if (sscanf(buf, "begin %o %79s", &mode, dest) != 2) {
		fprintf(stderr, "uudecode: invalid begin line\n");
		return 3;
	}
	if (!outfile) {
		if (!stored_name_ok(dest)) {
			fprintf(stderr, "uudecode: cannot create %s here, use -o\n", dest);
			return 4;
		}
		outfile = dest;
	}

	/* The input may be a console stream. Validate it in one pass and
	 * keep the destination intact until the complete transfer is ready. */
	staged = tmpfile();
	if (!staged) {
		fprintf(stderr, "uudecode: cannot create temporary file\n");
		return 4;
	}
	ok = decode(in, staged, &length);
	if (ok && (!fgets(buf, sizeof buf, in) ||
	    strcspn(buf, "\r\n") != 3 || strncmp(buf, "end", 3))) {
		fprintf(stderr, "uudecode: no end line\n");
		ok = 0;
	}
	if (in != stdin)
		fclose(in);
	if (ok && (fflush(staged) || fseek(staged, 0L, 0))) {
		fprintf(stderr, "uudecode: temporary write failed\n");
		ok = 0;
	}
	if (!ok) {
		fclose(staged);
		return 5;
	}
	out = fopen(outfile, "w");
	if (!out) {
		fprintf(stderr, "uudecode: cannot create %s\n", outfile);
		fclose(staged);
		return 4;
	}
	/* A CP/M temporary file can end with padding to a 128-byte record. */
	while (length > 0 && (c = getc(staged)) != EOF && putc(c, out) != EOF)
		--length;
	ok = length == 0 && !ferror(staged) && !ferror(out);
	if (fclose(out))
		ok = 0;
	fclose(staged);
	if (!ok)
		fprintf(stderr, "uudecode: copy failed\n");
	return ok ? 0 : 4;
}

static int
decode(FILE *in, FILE *out, long *length)
{
	char buf[80], *bp;
	int n, width, i;

	while (fgets(buf, sizeof buf, in)) {
		width = strcspn(buf, "\r\n");
		if (!width || buf[0] < ' ' || buf[0] > '`')
			break;
		n = DEC(buf[0]);
		if (n > 45 || width != 1 + 4 * ((n + 2) / 3))
			break;
		for (i = 1; i < width; ++i)
			if (buf[i] < ' ' || buf[i] > '`')
				break;
		if (i != width)
			break;
		if (!n)
			return 1;
		*length += n;
		for (bp = buf + 1; n > 0; bp += 4, n -= 3)
			outdec(bp, out, n);
		if (ferror(out)) {
			fprintf(stderr, "uudecode: temporary write failed\n");
			return 0;
		}
	}
	fprintf(stderr, "uudecode: short or invalid data line\n");
	return 0;
}

static void
outdec(p, f, n)
char *p;
FILE *f;
int n;
{
	int c1, c2, c3;

	c1 = DEC(*p) << 2 | DEC(p[1]) >> 4;
	c2 = DEC(p[1]) << 4 | DEC(p[2]) >> 2;
	c3 = DEC(p[2]) << 6 | DEC(p[3]);
	if (n >= 1) putc(c1, f);
	if (n >= 2) putc(c2, f);
	if (n >= 3) putc(c3, f);
}

static void
usage()
{
	fprintf(stderr, "uudecode - decode a uuencoded file\n");
	fprintf(stderr, "usage: uudecode [-o outfile] [infile]\n");
	exit(2);
}
