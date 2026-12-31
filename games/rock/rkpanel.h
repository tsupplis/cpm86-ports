/* The status and message lines, for any display. */
#ifndef RKPANEL_H
#define RKPANEL_H

#include "rkdisp.h"

struct status {
    int cave, gems, needed, seconds, lives;
    long score;
};

/* Call after the display was opened: its lines are blank. */
void panel_open(const struct display *display);
void panel_status(const struct status *status);
void panel_message(char *message);

#endif
