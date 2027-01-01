/* A small random sequence, the same on every machine. */
#ifndef DICE_H
#define DICE_H

/* The state after `state`, 1 to 65535; also the random number. state: not 0. */
unsigned dice_next(unsigned state);

#endif
