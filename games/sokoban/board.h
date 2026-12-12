#ifndef SOK_BOARD_H
#define SOK_BOARD_H

/* The tile renderer owns the display between board_open and board_close. */
int board_open(int cga);
void board_palette(void);
void board_close(void);
void board_frame(int rows, int cols, int level, int packets);
void board_counts(int saved, int moves, int pushes);
void board_cell(char symbol, int row, int col);

#endif
