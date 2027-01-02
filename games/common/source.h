/* Where a text comes from. Each next function returns a
 * character, or a negative number at the end. */
#ifndef SOURCE_H
#define SOURCE_H

int group_open(void);       /* the EXTRA group of the program; 0 if missing */
int group_next(void);

int file_open(char *name);  /* 0 if it cannot be read */
int file_next(void);
void file_close(void);

#endif
