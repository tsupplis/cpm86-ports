/* Turns console input into the keys of a game. */
#ifndef KEYS_H
#define KEYS_H

void keys_open(void);
/* 0 when no key waits, otherwise the character typed. The cursor keys
 * arrive as w, a, s and d, and Ctrl-C as q. A terminal sends a cursor key
 * as ESC and a letter, so ESC typed before A, B, C, D, [ or O reads as one. */
int keys_read(void);
void keys_close(void);

#endif
