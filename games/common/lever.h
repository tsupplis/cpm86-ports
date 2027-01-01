/* Turns key presses into the controls of a ship. A console reports presses
 * only, and not every keyboard repeats a held key, so a press sets a
 * control that lasts. Controls are the bits a game gives them. */
#ifndef LEVER_H
#define LEVER_H

struct lever {
    int turn;           /* the control of the turn under way, or 0 */
    int burn;           /* frames of thrust left */
    int once;           /* controls asked for, for one frame */
};

/* The key of a turn starts it and the key of the other turn stops it. A
 * key that repeats while held must not undo itself: pressing it again
 * changes nothing. */
void lever_turn(struct lever *l, int way, int other);
void lever_burn(struct lever *l, int frames);   /* thrust from now, for so long */
void lever_once(struct lever *l, int control);  /* in the next frame only */
/* Once a frame: the controls of that frame. thrust: its control. */
int lever_frame(struct lever *l, int thrust);

#endif
