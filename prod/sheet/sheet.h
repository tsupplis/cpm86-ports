#ifndef SHEET_H
#define SHEET_H
#include <stdio.h>

/* SHEET coordinates are zero based. Input text excludes '=' for formulas. */
#define ROWS 255
#define COLS 52
#define ADDRESS_LEN 5 /* AZ255, without formula markers */
#define TEXTLEN 70
#define BLANK 0
#define NUMBER 1
#define LABEL 2
#define FORMULA 3
#define READY 0
#define PENDING 1
#define INVALID 2
#define CIRCLE 3
#define UNAVAILABLE 4
#define BADREF 5

/* An unpacked copy of one cell. text preserves the entry for editing and
 * saving. For a formula, state says whether value is a usable cached result.
 * An absent record reads as BLANK with value zero. */
typedef struct {
    int col, kind, state;
    double value;
    char text[TEXTLEN+1];
} Cell;

#define CELL_BYTES 65520UL
int cell_bytes(Cell *cell);
/* Insert before at on the chosen axis (nonzero selects columns). Updates
 * references throughout the sheet. NULL means success; the caller recalculates. */
const char *insert_axis(int at,int columns);
/* The caller has checked that the far edge is empty. */
void cells_open_axis(int at, int columns);
/* Close an already empty row/column and leave a blank at the far edge. */
void cells_close_axis(int at, int columns);
int cells_open(void);
void cells_clear(void);
/* Erase a rectangle of the given height and width at an in-range origin. */
void cells_clear_rect(int row, int col, int rows, int cols);
/* Fill an ordered, inclusive selection from its top row or left column.
 * A diagnostic leaves the worksheet intact. Recalculate once on success. */
enum { FILL_RIGHT, FILL_DOWN };
const char *fill_range(int top, int left, int bottom, int right, int direction);
unsigned long cells_used(void);
/* Supply in-range coordinates. cell_get fills caller-owned storage.
 * cell_put uses the supplied coordinates even when cell->col differs, as
 * happens on paste. BLANK erases. A capacity failure returns zero before
 * moving any records. Sized writes can invalidate cursors into that row. */
void cell_get(int row, int col, Cell *cell);
int cell_put(int row, int col, Cell *cell);
/* The cursor is a byte offset within one packed row. Start at zero.
 * A successful cell_next advances it past the returned record. */
int cell_next(int row, unsigned *cursor, Cell *cell);
/* Pass the cursor saved BEFORE cell_next for this formula. Updating its
 * cached result leaves the record size and all cursors unchanged. */
void cell_result(int row, unsigned cursor, int state, double value);
/* After a batch of edits, rebuild formula states and values from the cell
 * texts. calc_expr reads those caches and returns a state; use its numeric
 * result only for READY. formula_syntax accepts well-formed expressions
 * that currently evaluate to an error, such as a division by zero. */
void recalc(void);
/* Recalculate only what can depend on one edited cell. Changed starts empty
 * and receives that cell and every formula recalculated because of it. */
typedef struct {
    unsigned char bits[ROWS][(COLS + 7) / 8];
} CellSet;
int set_has(const CellSet *set, int row, int col);
void recalc_cell(int row, int col, CellSet *changed);
int number(const char *text, double *value);
int formula_syntax(const char *text);
int calc_expr(const char *text, double *value);
/* Per-worksheet geometry. Width includes the one-character cell gutter. */
#define DEFAULT_WIDTH 11
#define MIN_WIDTH 4
#define MAX_WIDTH 76
typedef struct {
    int width[COLS], frozen_rows, frozen_cols;
} SheetLayout;

void layout_defaults(SheetLayout *layout);
/* Private load rollback format, including native row offsets and cached
 * values. The caller owns the open descriptor and supplies its position.
 * A failed restore may have populated only part of the store. */
int cells_backup(int fd);
int cells_restore(int fd);

#endif
