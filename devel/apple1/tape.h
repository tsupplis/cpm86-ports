#ifndef TAPE_H
#define TAPE_H
/* Reads a text file in place of a cassette. A line of bytes in Woz Monitor
 * form, such as "0280: A9 C1" or ": 20 EF", goes straight to memory through
 * bus.h. Every other line is text to type on the keyboard. A line holds at
 * most 255 characters. */

/* Nonzero when the file is open. */
int tape_open(const char *name);
/* The next character to type, or -1 at the end. */
int tape_key(void);
void tape_close(void);
#endif
