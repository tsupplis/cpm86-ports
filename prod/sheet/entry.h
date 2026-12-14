#ifndef ENTRY_H
#define ENTRY_H
/* Footer rows use zero-based screen coordinates. Editors return zero on Esc.
 * command needs a 128-byte output buffer, edit needs limit+1 bytes. */
void footer(int row, const char *text);
/* Edits the caller's scratch buffer in place, starting at its current end.
 * On Esc the buffer may contain tentative text. Only commit on success. */
int edit(char *line, int limit, const char *prompt);
enum CommandId {
    CMD_CANCEL,
    CMD_VIEW, CMD_WIDTH, CMD_FREEZE, CMD_SPLIT, CMD_PANE, CMD_SYNC,
    CMD_UNKNOWN,
    CMD_GOTO,
    CMD_SAVE,
    CMD_LOAD,
    CMD_CLEAR,
    CMD_QUIT,
    CMD_ROW,
    CMD_COL,
    CMD_RANGE, CMD_FORMAT,
    CMD_DELROW, CMD_DELCOL, CMD_MOVE, CMD_PRINT, CMD_EXPORT,
    CMD_FILLDOWN, CMD_FILLRIGHT,
    CMD_DISCARD,
    CMD_HELP,
    CMD_LEFT,
    CMD_RIGHT,
    CMD_UP,
    CMD_DOWN
};
/* Menu selection and typed input produce the same ID and a separate argument. */
int command(char *arg, const char *filename, int dirty);
#endif
