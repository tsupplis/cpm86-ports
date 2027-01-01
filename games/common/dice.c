#include "dice.h"

/* Xorshift over 16 bits; wider unsigneds are cut back after each shift left. */
unsigned dice_next(unsigned state)
{
    state = (state ^ state << 7) & 0xffffu;
    state ^= state >> 9;
    return (state ^ state << 8) & 0xffffu;
}
