#include "lever.h"

void lever_turn(struct lever *l, int way, int other)
{
    l->turn = l->turn == other ? 0 : way;
}

void lever_burn(struct lever *l, int frames)
{
    l->burn = frames;
}

void lever_once(struct lever *l, int control)
{
    l->once |= control;
}

int lever_frame(struct lever *l, int thrust)
{
    int controls = l->turn | l->once;

    l->once = 0;
    if (l->burn) {
        l->burn--;
        controls |= thrust;
    }
    return controls;
}
