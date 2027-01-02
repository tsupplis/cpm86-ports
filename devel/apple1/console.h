#ifndef CONSOLE_H
#define CONSOLE_H
/* The 40 by 24 Apple 1 screen in the middle of an 80-column console, and
 * the keyboard. It implements display_char() of machine.h. */

#define KEY_EXIT 24             /* ^X */
#define KEY_RESET 18            /* ^R */
#define KEY_CLEAR 12            /* ^L */

/* Returns 0 when the memory is too small. */
int console_open(void);
void console_close(void);
/* Show new output and return the next ASCII key, or 0 when none waits. */
int console_key(void);
/* The CLEAR SCREEN key. */
void console_clear(void);
/* Give up the processor for a moment. */
void console_pause(void);
#endif
