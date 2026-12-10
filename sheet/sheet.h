#ifndef SHEET_H
#define SHEET_H
#include <stdio.h>

/* SHEET coordinates are zero based. Input text excludes '=' for formulas. */
#define ROWS 255
#define COLS 26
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

typedef struct {
    int col, kind, state;
    double value;
    char text[TEXTLEN+1];
} Cell;

#define CELL_BYTES 65520UL
int cell_bytes(Cell *cell);
const char *insert_axis(int at,int columns);
int cells_open(void);
void cells_clear(void);
unsigned long cells_used(void);
void cell_get(int row, int col, Cell *cell);
int cell_put(int row, int col, Cell *cell);
/* The cursor is a byte offset within one packed row. Start at zero.
 * A successful cell_next advances it past the returned record. */
int cell_next(int row, unsigned *cursor, Cell *cell);
/* Pass the cursor saved BEFORE cell_next for this formula. Updating its
 * cached result leaves the record size and all cursors unchanged. */
void cell_result(int row, unsigned cursor, int state, double value);
void recalc(void);
int number(const char *text, double *value);
int formula_syntax(const char *text);
int calc_expr(const char *text, double *value);
const char *save_sheet(char *name);
const char *load_sheet(char *name);

int cells_backup(int fd);
int cells_restore(int fd);

int convert_expr(const char *source, char *out, unsigned capacity, int to_sylk, int row, int col);
#endif
