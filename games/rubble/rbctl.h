/* Turns key presses into the controls of the ship. A console reports
 * presses only, and not every keyboard repeats a held key, so a press sets
 * a control that lasts:
 *   a turn key starts the turn, the opposite key stops it;
 *   the thrust key burns for BURN_FRAMES, and again from each new press;
 *   the fire key shoots once and the jump key jumps once. */
#ifndef RBCTL_H
#define RBCTL_H

#define QUIT (-1)
#define BURN_FRAMES 18

/* Once a frame: the controls for game_step, or QUIT. */
int controls_read(void);

#endif
