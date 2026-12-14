#ifndef DBUNK_SCREEN_H
#define DBUNK_SCREEN_H

#include "table.h"
#include "syntax.h"

/* Return 1 to create, 0 to cancel or -1 on end of input. */
int screen_create(const char *path, schema_t *s);
int screen_help(const char *topic);
void screen_reference(const char **text, int count, int top);

int screen_append(table_t *t);
int screen_edit(table_t *t, int field);
int screen_browse(table_t *t);

/* The shell owns one console session. Tests link a stream driver instead
 * of the interactive screen so the same command parser accepts scripts. */
int screen_open(void);
void screen_close(void);
void screen_text(const char *text);
void screen_line(const char *text);
int screen_key(char *line, int capacity, int *pos, int key);
int screen_read(const char *prompt, char *line, int capacity);

#endif
