#ifndef UNSQ_H
#define UNSQ_H
/* Reader of squeezed files, one file at a time. */
#include <stdio.h>

#define SQ_OK 0
#define SQ_PLAIN 1	/* not a squeezed file */
#define SQ_NAME 2	/* original name missing or too long */
#define SQ_TREE 3	/* invalid decoding tree */
#define SQ_SHORT 4	/* file ends before its end token */

/* Read the header up to the first data byte. Returns a status. On success
 * name receives the original name and sum the sum of the original bytes. */
int sq_open(FILE *fp, char *name, int namesize, unsigned *sum);
/* Next original byte, or EOF at the end token or an error. */
int sq_getc(void);
/* Status once sq_getc has returned EOF. */
int sq_status(void);
/* Message for a status. */
char *sq_message(int status);
#endif
