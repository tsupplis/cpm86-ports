/*
 * Reader of squeezed files, by Dick Greenlaw (usq), Bob Mathias (typesq)
 * and others. getuhuff.asm decodes the bits.
 */
#include "unsq.h"

#define RECOGNIZE 0xFF76	/* unlikely pattern */
#define DLE 0x90		/* repeat byte flag */
#define SPEOF 256		/* special endfile token */
#define NUMVALS 257		/* 256 data values plus SPEOF*/

/* Shared with getuhuff.asm */
int Dnode[NUMVALS - 1][2];	/* decoding tree: left, right */
int Bpos;			/* last bit position read */
int Curin;			/* last byte value read */
int Sqerr;			/* status */
int getuhuff(void);

static FILE *in;
static int Repct;		/* number of times to return Value */
static int Value;		/* current byte value or EOF */

/* Next byte of the file, for getuhuff */
int nextin(void)
{
	int c;

	if((c = getc(in)) == EOF)
		Sqerr = SQ_SHORT;
	return c;
}

/* Read a 16-bit value, low byte first */
static int portgetw(void)
{
	int c;

	c = getc(in) & 0377;
	return c | (getc(in) << 8);
}

static int badchild(int child, int numnodes)
{
	return child < -(SPEOF + 1) || child >= numnodes;
}

int sq_open(FILE *fp, char *name, int namesize, unsigned *sum)
{
	int c, i, numnodes;

	in = fp;
	Repct = 0;
	Bpos = 99;	/* force initial read */
	Sqerr = SQ_OK;

	if(portgetw() != (int) RECOGNIZE)
		return SQ_PLAIN;
	*sum = portgetw();
	do {
		if((c = getc(in)) == EOF || --namesize < 0)
			return SQ_NAME;
		*name++ = c;
	} while(c != '\0');

	numnodes = portgetw();
	if(numnodes < 0 || numnodes >= NUMVALS)
		return SQ_TREE;
	/* Initialize for possible empty tree (SPEOF only) */
	Dnode[0][0] = Dnode[0][1] = -(SPEOF + 1);
	for(i = 0; i < numnodes; ++i) {
		Dnode[i][0] = portgetw();
		Dnode[i][1] = portgetw();
		if(feof(in) || badchild(Dnode[i][0], numnodes) ||
		   badchild(Dnode[i][1], numnodes))
			return SQ_TREE;
	}
	return feof(in) || ferror(in) ? SQ_TREE : SQ_OK;
}

/* Decodes repetition, and calls getuhuff to decode the file into a byte
 * level code with only repetition encoding.
 *
 * The code is simple passing through of bytes except
 * that DLE is encoded as DLE-zero and other values
 * repeated more than twice are encoded as value-DLE-count.
 */
int sq_getc(void)
{
	int c;

	if(Repct > 0) {
		/* Expanding a repeated char */
		--Repct;
		return Value;
	}
	if((c = getuhuff()) != DLE)
		return Value = c;
	if((Repct = getuhuff()) == 0)
		/* DLE, zero represents DLE */
		return DLE;
	Repct -= 2;	/* 2nd time */
	return Value;
}

int sq_status(void)
{
	return Sqerr;
}

char *sq_message(int status)
{
	static char *text[] = {
		"is complete", "is not a SQueezed file",
		"has invalid original filename", "has invalid decode tree",
		"is truncated"
	};

	return text[status];
}
