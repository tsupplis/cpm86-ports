#ifndef KEYS_H
#define KEYS_H

/* ASCII codes used by the terminal decoder and editors. Decoded keys start at 256. */
enum {
    K_CTRL_B = 2,
    K_CTRL_C = 3,
    K_BACKSPACE = 8,
    K_LINEFEED = 10,
    K_ENTER = 13,
    K_CTRL_V = 22,
    K_CTRL_X = 24,
    K_CTRL_Z = 26,
    K_ESCAPE = 27,
    K_DEL_BYTE = 127
};

enum { K_UP = 256, K_DOWN, K_RIGHT, K_LEFT, K_HOME, K_END, K_PGUP, K_PGDN, K_IGNORE, K_DELETE };
void keys_open(void);
void keys_close(void);
int read_key(void);
#endif
