/* Turns key presses into the controls of the two ships. A console reports
 * presses only, and not every keyboard repeats a held key, so a press sets
 * a control that lasts:
 *   a turn key starts the turn, the opposite key stops it;
 *   the thrust key burns for BURN_FRAMES, and again from each new press;
 *   the fire key launches one torpedo and the hyperspace key jumps once. */
#ifndef SWCTL_H
#define SWCTL_H

#define QUIT (-1)
#define BURN_FRAMES 36

/* Once a frame: the controls for game_step, or QUIT. */
int controls_read(void);

#endif
