#ifndef ENTRY_H
#define ENTRY_H
/* Footer rows use zero-based screen coordinates. Editors return zero on Esc.
 * command needs a 128-byte output buffer, edit needs limit+1 bytes. */
void footer(int row, const char *text);
int edit(char *line, int limit, const char *prompt);
int command(char *line, const char *filename, int dirty);
#endif
