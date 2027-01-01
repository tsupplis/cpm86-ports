/* Turns key presses into the controls of the two ships, through a lever
 * each:
 *   a turn key starts the turn, the opposite key stops it;
 *   the thrust key burns for BURN_FRAMES, and again from each new press;
 *   the fire and hyperspace keys ask once, in the next frame. As on the
 *   PDP-1, a press while the tube reloads or hyperspace recharges is lost. */
#ifndef SWCTL_H
#define SWCTL_H

#define QUIT (-1)
#define BURN_FRAMES 36          /* two seconds */

/* Once a frame: the controls for game_step, or QUIT. */
int controls_read(void);

#endif
