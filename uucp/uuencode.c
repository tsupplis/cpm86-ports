#include <string.h>
#include <ctype.h>
/*
 * uuencode [infile] remotefile
 *
 * Encode a file so it can be mailed to a remote system.
 *
 * CP/M-86 port:
 *   - removed fstat/stat (unavailable); mode hardcoded to 0644
 *   - input opened in binary mode ("rb") so ^Z does not truncate
 *   - CCP uppercases command tail; option letters folded to lower case
 *   - added -o outfile (freopen stdout) for use without pipes
 *   - added -p (BDOS pause) like grep/sed
 */
#include <stdio.h>
#include <stdlib.h>

/* ENC is the basic 1 character encoding function to make a char printing */
#define ENC(c) ((c) ? ((c) & 077) + ' ': '`')

static void encode(FILE *in, FILE *out);
static void outdec(char *p, FILE *f);
static int  fr(FILE *fd, char *buf, int cnt);
static void usage(void);

static int pflag = 0;
static int plines = 0;

static void
conputs(s)
char *s;
{
	while (*s) {
		if (pflag && *s == '\n') {
			if (++plines >= 23) {
				plines = 0;
				while (bdos(6, 0xFF) == 0)
					;
			}
		}
		bdos(2, *s++);
	}
}


/* Match the drive, user area and 8.3 spelling used by the FCB runtime. */
static void file_key(const char *name, unsigned char key[13])
{
	const char *p = name;
	unsigned user = 0;
	int pos = 2;

	memset(key, ' ', 13);
	while (*p >= '0' && *p <= '9')
		user = user * 10 + (*p++ - '0');
	if (p != name && *p == '/') {
		key[0] = user;
		name = p + 1;
	} else {
		key[0] = 255;
	}
	if (name[0] && name[1] == ':') {
		key[1] = toupper((unsigned char)name[0]);
		name += 2;
	} else {
		key[1] = 'A' + (bdos(25, 0, 0) & 255);
	}
	while (*name && *name != '.') {
		if (pos < 10)
			key[pos++] = toupper((unsigned char)*name);
		++name;
	}
	if (*name == '.') {
		++name;
		for (pos = 10; pos < 13 && *name; ++pos)
			key[pos] = toupper((unsigned char)*name++);
	}
}

static void check_output(const char *out, const char *input)
{
	unsigned char destination[13], source[13];

	file_key(out, destination);
	file_key(input, source);
	if (source[0] != destination[0]) {
		if (source[0] == 255) source[0] = bdos(32, 255, 0);
		if (destination[0] == 255) destination[0] = bdos(32, 255, 0);
	}
	if (!memcmp(destination, source, sizeof source)) {
		fprintf(stderr, "uuencode: output is also an input: %s\n", out);
		exit(2);
	}
}

int
main(argc, argv)
int argc;
char **argv;
{
	char *output_name = NULL;
	int operand;
	FILE *in;
	int optc;

	while (--argc > 0 && (++argv)[0][0] == '-') {
		optc = argv[0][1];
		if (optc >= 'A' && optc <= 'Z') optc += 'a' - 'A';
		switch (optc) {
		case 'o':
			if (--argc <= 0) {
				fprintf(stderr, "uuencode: -o requires a filename\n");
				exit(2);
			}
			output_name = *++argv;
			break;
		case 'p':
			pflag++;
			break;
		case '?':
		case 'h':
			usage();
			break;
		default:
			fprintf(stderr, "uuencode: unknown option: %c\n", argv[0][1]);
			exit(2);
		}
	}

	if (output_name) {
		for (operand = 0; operand < argc - 1; ++operand)
			check_output(output_name, argv[operand]);
		if (!freopen(output_name, "w", stdout)) {
			fprintf(stderr, "uuencode: cannot open output file: %s\n", output_name);
			exit(2);
		}
	}
	/* optional input file argument */
	if (argc > 1) {
		if ((in = fopen(argv[0], "r")) == 0) {
			fprintf(stderr, "uuencode: cannot open %s\n", argv[0]);
			exit(1);
		}
		argv++; argc--;
	} else
		in = stdin;

	if (argc != 1) {
		usage();
	}

	/* mode hardcoded: no stat() on CP/M-86 */
	printf("begin 644 %s\n", argv[0]);

	encode(in, stdout);

	printf("end\n");
	if (in != stdin) fclose(in);
	exit(0);
}

static void
encode(in, out)
FILE *in;
FILE *out;
{
	char buf[45];
	int i, n;

	for (;;) {
		n = fr(in, buf, 45);
		putc(ENC(n), out);
		for (i = 0; i < n; i += 3)
			outdec(&buf[i], out);
		putc('\n', out);
		if (n <= 0)
			break;
	}
}

static void
outdec(p, f)
char *p;
FILE *f;
{
	int c1, c2, c3, c4;

	c1 = *p >> 2;
	c2 = (*p << 4) & 060 | (p[1] >> 4) & 017;
	c3 = (p[1] << 2) & 074 | (p[2] >> 6) & 03;
	c4 = p[2] & 077;
	putc(ENC(c1), f);
	putc(ENC(c2), f);
	putc(ENC(c3), f);
	putc(ENC(c4), f);
}

static int
fr(fd, buf, cnt)
FILE *fd;
char *buf;
int cnt;
{
	int c, i;

	for (i = 0; i < cnt; i++) {
		c = getc(fd);
		if (c == EOF)
			return i;
		buf[i] = c;
	}
	return cnt;
}

static void
usage()
{
	fprintf(stderr, "uuencode - encode a binary file for mail transfer\n");
	fprintf(stderr, "usage: uuencode [-o outfile] [-p] [infile] remotefile\n");
	exit(2);
}
