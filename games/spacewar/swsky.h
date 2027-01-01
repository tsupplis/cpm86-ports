/* The catalogue of background stars. */
#ifndef SWSKY_H
#define SWSKY_H

#define SKY_STARS 469
#define SKY_WINDOW 1024     /* sky units across the screen */
#define SKY_CLASSES 4
#define SKY_AROUND 8192         /* the sky wraps after this many units */

struct sky_star {
    int along;                  /* 0 .. SKY_AROUND - 1; SKY_WINDOW units fill the screen */
    int up;                     /* -511 .. 511, in the same units */
};

extern const struct sky_star sky[SKY_STARS];
extern const int sky_ends[SKY_CLASSES];     /* one past the last star of each brightness */

#endif
