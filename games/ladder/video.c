#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "video.h"

/* Tile artists use three inks per shape: shadow, body and highlight.
 * Column zero in the palette is transparent on actors and black on scenery.
 * CGA has its own one-bit silhouette for each tile. */
typedef struct {
    char symbol;
    unsigned char ink[4];
    const char *rows[8];
    unsigned char mono[8];
} art_t;

static const art_t art[] = {
    {' ', {0,0,0,0}, {"00000000","00000000","00000000","00000000","00000000","00000000","00000000","00000000"},
     {0,0,0,0,0,0,0,0}},
    {'=', {0,1,8,7}, {"33333333","23222232","11111111","21000112","02101120","00211200","11111111","22222222"},
     {255,66,0,129,66,36,24,255}},
    {'H', {0,6,14,15}, {"03200210","02333310","02222210","03200210","03200210","02333310","02222210","03200210"},
     {66,126,66,66,66,126,66,66}},
    {'|', {0,1,8,7}, {"23333332","32111123","22000022","22000022","22000022","22000022","32111123","23333332"},
     {126,195,66,66,66,66,195,126}},
    {'V', {0,8,7,12}, {"22222222","21333312","23111132","23100132","21100112","12100121","01200210","00200200"},
     {255,129,189,165,165,66,66,36}},
    {'*', {0,8,7,12}, {"30000003","23033032","12322321","01211210","00211200","00211200","00222200","00111100"},
     {129,165,219,66,36,36,60,24}},
    {'$', {0,6,14,15}, {"00033000","00322300","03222230","22233222","22122122","02122120","00211200","00022000"},
     {24,36,66,255,90,36,36,24}},
    {'&', {0,6,14,15}, {"00033000","00322300","00022000","03222230","02222220","00022000","00211200","02222220"},
     {24,36,24,126,60,24,36,126}},
    {'@', {0,3,11,15}, {"00022000","00333200","00032000","00222210","03222202","00011000","00100100","03200220"},
     {24,60,24,62,90,24,36,102}},
    {'o', {0,4,12,15}, {"00122100","01233210","12322221","22221122","22211222","12222221","01222210","00111100"},
     {60,66,149,137,145,169,66,60}},
    {'O', {0,4,12,15}, {"00122100","01233210","12222221","22112222","22211222","12222221","01222210","00111100"},
     {60,66,169,145,137,149,66,60}}
};

#define ART_COUNT (sizeof(art) / sizeof(art[0]))
static unsigned char tiles[ART_COUNT][8][8];
static point_t last[ROCKS + 1];
static int monochrome;

static int index_of(char symbol)
{
    int i;
    for (i = 1; i < (int)ART_COUNT; ++i)
        if (art[i].symbol == symbol)
            return i;
    return 0;
}

int video_open(int mono)
{
    int i, x, y;
    if (gfx_mode(mono ? MODE_CGA_640X200 : MODE_EGA_640X200) != 0)
        return 0;
    monochrome = mono;
    for (i = 0; i < (int)ART_COUNT; ++i)
        for (y = 0; y < 8; ++y)
            for (x = 0; x < 8; ++x)
                tiles[i][y][x] = mono ? !!(art[i].mono[y] & (128 >> x)) :
                    art[i].ink[art[i].rows[y][x] - '0'];
    return 1;
}

void video_close(void)
{
    gfx_mode(MODE_TEXT);
}

static point_t actor(const game_t *g, int i)
{
    point_t p;
    if (!i)
        return g->player;
    p = g->rock[i - 1].pos;
    if (g->rock[i - 1].delay)
        p.x = -1;
    return p;
}

/* Draw count adjacent tiles. The library transfers a whole row of pixels
 * much faster than single tiles or pixels. */
static void draw_tiles(int x, int y, const unsigned char *kind, int count)
{
    static unsigned char line[8 * COLS];
    int row, i;
    for (row = 0; row < 8; ++row) {
        for (i = 0; i < count; ++i)
            memcpy(line + 8 * i, tiles[kind[i]][row], 8);
        gfx_scanline(8 * x, 16 + 8 * y + row, line, 8 * count);
    }
}

static void cell(const game_t *g, point_t p)
{
    char symbol = g->field[p.y][p.x];
    unsigned char kind;
    int i;
    if (p.x == g->player.x && p.y == g->player.y)
        symbol = '@';
    else
        for (i = 0; i < ROCKS; ++i) {
            const rock_t *r = &g->rock[i];
            if (!r->delay && r->pos.x == p.x && r->pos.y == p.y) {
                symbol = (p.x + p.y) & 1 ? 'o' : 'O';
                break;
            }
        }
    kind = index_of(symbol);
    draw_tiles(p.x, p.y, &kind, 1);
}

void video_update(const game_t *g)
{
    point_t p, old;
    int i;
    for (i = 0; i <= ROCKS; ++i) {
        p = actor(g, i);
        old = last[i];
        if (p.x != old.x || p.y != old.y) {
            if (old.x >= 0)
                cell(g, old);
            if (p.x >= 0)
                cell(g, p);
            last[i] = p;
        }
    }
}

void video_board(const game_t *g)
{
    unsigned char kind[COLS];
    int x, y, first, count, i;
    gfx_text(0, 0, "L A D D E R    /    EASY STREET", monochrome ? 1 : 14);
    for (y = 0; y < ROWS; ++y) {
        /* The screen is blank, so draw from the first to the last tile. */
        first = count = 0;
        for (x = 0; x < COLS; ++x)
            if (g->field[y][x] != ' ') {
                if (!count)
                    first = x;
                count = x - first + 1;
            }
        for (x = 0; x < count; ++x)
            kind[x] = index_of(g->field[y][first + x]);
        draw_tiles(first, y, kind, count);
    }
    for (i = 0; i <= ROCKS; ++i)
        last[i].x = -1;
    video_update(g);
}

void video_status(int lives, int score, int bonus)
{
    char line[64];
    sprintf(line, "LIVES %d     SCORE %5d     BONUS %2d", lives, score, bonus);
    gfx_text(0, 22, line, monochrome ? 1 : 11);
}

void video_message(char *message)
{
    char line[75];
    sprintf(line, "%-74s", message);
    gfx_text(0, 24, line, monochrome ? 1 : 7);
}
