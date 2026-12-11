#ifndef BJ_TABLE_H
#define BJ_TABLE_H

/* Lane zero belongs to the dealer, lanes one and two to the player. */
int table_open(int cga);
void table_close(void);
void table_round(int wager);
void table_card(int lane, int slot, int card);
void table_total(int lane, int points);
void table_split(void);
void table_balance(char *message);
void table_note(char *message);
int table_number(char *prompt);

#endif
