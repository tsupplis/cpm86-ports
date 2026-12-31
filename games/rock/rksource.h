/* Where the text of the caves comes from. Each next function returns a
 * character, or a negative number at the end. */
#ifndef RKSOURCE_H
#define RKSOURCE_H

int group_open(void);       /* the EXTRA group of ROCK.CMD; 0 if missing */
int group_next(void);

int file_open(char *name);  /* 0 if it cannot be read */
int file_next(void);
void file_close(void);

#endif
