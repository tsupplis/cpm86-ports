/* A message area: lines wrapped to its width fill its rows from the top
 * and start again at the top when the rows are full. */
#ifndef TRKMSG_H
#define TRKMSG_H

#define MSG_COLUMNS 40      /* the widest area */

struct msg_area {
    int columns, rows;
    void (*row)(int row, char *text);   /* shows a line on an empty row */
    void (*clear)(void);                /* empties every row */
    /* The rows are full of lines the player has not read: waits for a key.
     * 0 if the player does not want to wait again before the next prompt. */
    int (*more)(void);
};

void msg_open(const struct msg_area *area);
void msg_say(char *text);   /* a newline ends a line; no blank starts one */
void msg_flush(void);       /* the unfinished line is shown as it is */
void msg_read(void);        /* the player has read what is shown: at a prompt */

#endif
