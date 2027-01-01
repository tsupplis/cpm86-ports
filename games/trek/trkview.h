/* The graphics screen of Trek: the sector, the ship's gauges, the galactic
 * records and a message area. */
#ifndef TRKVIEW_H
#define TRKVIEW_H

#include "trek.h"

struct scene {
    char sector[SIDE][SIDE];        /* by row and column */
    int blind;                      /* the short range sensors are out */
    int record[SIDE][SIDE];         /* klingons * 100 + bases * 10 + stars; negative: unknown */
    int no_records;                 /* the galactic records are out */
    int quad_row, quad_col;         /* from 0 */
    int ent_row, ent_col;
    int years, stardate;
    int energy, energy_max;
    int torpedoes, klingons;
    char *condition;
};

int view_open(int reduced);         /* 0 if no graphics mode works; reduced: CGA colors */
void view_close(void);              /* leaves an empty text screen */
void view_scene(const struct scene *s);
/* Adds to the messages. A newline ends a line; long lines are wrapped. When
 * the area is full of unread lines the player presses a key to go on. */
void view_say(char *text);
/* A line typed by the player, without its end. 0 if the player left. */
int view_input(char *prompt, char *line, int size);
void view_track(int row, int col);  /* a torpedo passes this sector */

#endif
