/* The status and message lines, for any display. */
#ifndef SLPANEL_H
#define SLPANEL_H

#include "sldisp.h"

struct status {
    int level, pipes, needed, lives;
    long score;
};

/* Call after the display was opened: its lines are blank. */
void panel_open(const struct display *display);
void panel_status(const struct status *status);     /* draws what changed */
void panel_message(char *message);

#endif
