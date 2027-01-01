#include "part.h"

int part(int v, int places)
{
    return v < 0 ? -(-v >> places) : v >> places;
}

long part_long(long v, int places)
{
    return v < 0 ? -(-v >> places) : v >> places;
}
