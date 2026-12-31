#ifndef EDITOR_H
#define EDITOR_H

/* Prompts on INPUT_ROW. The caller supplies capacity + 1 bytes with initial
 * contents. Zero means Esc, which leaves the scratch contents unspecified. */
int edit_line(const char *label, char *text, int capacity);
/* Nonzero for Y. Any other key declines. */
int confirm(const char *question);

#endif
