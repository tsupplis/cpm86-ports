#ifndef DBUNK_SYNTAX_H
#define DBUNK_SYNTAX_H

#include "dbf.h"

/* In-place token reader. Returned words live as long as the input line.
 * A syntax error is sticky and makes end_of_line fail. */
typedef struct {
    char *next;
    int bad;
} input_t;

/* The command language uses ASCII even when field data contains CP437. */
int ascii_digit(char c);
char ascii_upper(char c);
void begin_line(input_t *in, char *line);
char *word(input_t *in);
int end_of_line(input_t *in);
int equal_word(const char *a, const char *b);
int integer(const char *s, long *number);
int field_spec(input_t *in, const char *name, dbf_field_t *field);

#define SCHEMA_MAX 128
typedef struct {
    dbf_field_t fields[SCHEMA_MAX];
    int count, width;
} schema_t;

/* Parse in place at an existing row or at count. NULL means success. */
const char *schema_set(schema_t *s, int row, char *line);

#endif
