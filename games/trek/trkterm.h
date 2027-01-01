/* The terminal screen of Trek: lines written and read in order. */
#ifndef TRKTERM_H
#define TRKTERM_H

#include "trek.h"

/* colored: the terminal takes the VT52 color sequences of CP/M-86. */
const struct screen *terminal_open(int colored);

#endif
