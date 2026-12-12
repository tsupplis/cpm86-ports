#ifndef FORMULA_H
#define FORMULA_H
/* Successful scans advance the input pointer past one token. */
/* Consume a colon or VisiCalc's three-dot range separator. */
int formula_range(const char **at);
int formula_address(const char **at, int *row, int *col);
int formula_decimal(const char **at, double *value);
/* Translate references at or beyond each threshold into a TEXTLEN+1 buffer.
 * Reject an out-of-sheet reference or an unrepresentable result. */
int relocate(const char *text, char *out, int dr, int dc, int fromrow, int fromcol);
#endif
