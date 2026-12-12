#ifndef VIDEO_H
#define VIDEO_H
#include "ladder.h"

int video_open(int mono);
void video_close(void);
void video_board(const game_t *g);
void video_update(const game_t *g);
void video_status(int lives, int score, int bonus);
void video_message(char *message);
#endif
