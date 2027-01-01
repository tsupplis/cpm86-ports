/* The graphics screen of Trek: the sector, the ship's gauges, the galactic
 * records as a map and a message area. */
#ifndef TRKVIEW_H
#define TRKVIEW_H

#include "trek.h"

/* Null if no graphics mode works. reduced: CGA colors. */
const struct screen *view_open(int reduced);
void view_close(void);              /* leaves an empty text screen */

#endif
