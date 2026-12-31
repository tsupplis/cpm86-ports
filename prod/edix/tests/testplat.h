/* File and stream operations that differ between the test systems. */
#ifndef TESTPLAT_H
#define TESTPLAT_H
#include <stdio.h>
/* Make ferror report a failure on an open stream. */
void setReadError(FILE *file);
/* Replace a file as another program would, with its exact length where the
 * system records one. Return nonzero on success. */
int writeText(const char *name, const char *text);
/* Return nonzero if the file holds text, at most 64 bytes. A system that
 * stores whole records may pad it. */
int holdsText(const char *name, const char *text);
#endif
