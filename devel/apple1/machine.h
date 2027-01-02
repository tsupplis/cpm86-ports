#ifndef MACHINE_H
#define MACHINE_H
/* The Apple 1 board: RAM below FF00 with Integer BASIC loaded at E000, the
 * Woz Monitor in ROM at FF00, and a keyboard and display behind a 6820 PIA
 * in page D0. It implements bus.h. */

/* Install the memory. Returns 0 when the program has no EXTRA group. */
int machine_open(void);

/* The RESET key. Memory keeps its contents. */
void machine_reset(void);
/* Execute this many instructions. */
void machine_run(unsigned count);
/* Nonzero when the last run mostly waited for a key. */
int machine_idle(void);
/* Nonzero when the program has read the last key. */
int machine_ready(void);
/* Press a key, in ASCII. It replaces a key that was not read. */
void machine_press(int key);

/* The screen supplies this. It receives 7-bit ASCII. */
void display_char(int ch);
#endif
