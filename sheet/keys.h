#ifndef KEYS_H
#define KEYS_H

enum { K_UP = 256, K_DOWN, K_RIGHT, K_LEFT, K_HOME, K_END, K_PGUP, K_PGDN, K_IGNORE, K_DELETE };
void keys_open(void);
void keys_close(void);
int read_key(void);
#endif
