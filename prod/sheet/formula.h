#ifndef FORMULA_H
#define FORMULA_H

/* Worksheet coordinates before the edit. Bounds are ordered and inclusive.
 * For a move, dr/dc displace the source rectangle. For deletion they shift
 * survivors one row up or one column left. */
enum { EDIT_MOVE, EDIT_DELETE, EDIT_COPY, EDIT_INSERT };
typedef struct {
    int kind, top, left, bottom, right, dr, dc;
} SheetEdit;

#define LOST_REF "#REF!"

enum { FIX_ROW = 1, FIX_COL = 2 };

/* Successful scans advance the input pointer past one token. A1 coordinates
 * are zero based. Pass NULL for fixed when only the referenced cell matters. */
int formula_address(const char **at, int *row, int *col, int *fixed);
int formula_decimal(const char **at, double *value);
/* Consume a colon or VisiCalc's three-dot range separator. */
int formula_range(const char **at);

/* Write A..AZ and return the column name length. Allow three bytes
 * including the NUL. The caller supplies an in-range column. */
int formula_column(char *out, int col);

/* Allow eight bytes including the NUL for a fixed address such as $AZ$255. */
void formula_write_address(char *out, int row, int col, int fixed);
/* Preserve a source row's minimum digit count. Rewriting may need TEXTLEN+2
 * bytes when a padded address crosses Z/AA before the final length check. */
void formula_write_padded(char *out, int row, int col, int fixed, int digits);

/* Translate into a separate TEXTLEN+1 buffer. Discard its contents on
 * failure (a displaced reference or the resulting formula exceeded a limit).
 * Copy displaces relative axes. Insertion follows targets at or after at
 * on the chosen axis, including fixed references. */
const char *formula_edit(const char *source, char *out, const SheetEdit *edit);
int formula_copy(const char *source, char *out, int dr, int dc);
int formula_insert(const char *source, char *out, int at, int columns);

#endif
