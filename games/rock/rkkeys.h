/* Turns console input into the keys of the game. */
#ifndef RKKEYS_H
#define RKKEYS_H

void keys_open(void);
/* 0 when no key waits, otherwise a lower-case letter: the cursor keys
 * arrive as w, a, s and d, and Ctrl-C as q. */
int keys_read(void);
void keys_close(void);

#endif
