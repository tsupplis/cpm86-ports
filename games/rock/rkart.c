#include "rkart.h"

/* One hexadecimal digit per pixel. A kind without a frame 1 uses frame 0. */
struct art {
    unsigned char kind, frame;
    char *rows[8];
};

static struct art art[] = {
    {DIRT, 0, {"64666666","66666066","66666666","60666646",
               "66646666","66666660","66066666","66666466"}},
    {DIRT, 1, {"66666466","60666666","66666646","66640666",
               "66666666","46666606","66666666","66606664"}},
    {WALL, 0, {"CCC8CCCC","44484444","44484444","88888888",
               "CCCCCCC8","44444448","44444448","88888888"}},
    {STEEL, 0, {"99999991","91111110","91911910","91111110",
                "91111110","91911910","91111110","10000000"}},
    {OPEN, 0, {"EEEEEEEE","E222222E","E2AAAA2E","E2AFFA2E",
               "E2AFFA2E","E2AAAA2E","E222222E","EEEEEEEE"}},
    {ROCK, 0, {"00777700","07FF7770","7FF77778","7F777778",
               "77777788","77777788","08777880","00888800"}},
    {GEM, 0, {"000FF000","00FBBF00","0FBFBBB0","FBFBBBB3",
              "3BBBBB33","03BBB330","003B3300","00033000"}},
    {CLOSED, 0, {"77777777","78888887","78000087","78000087",
                 "78000E87","78000087","78000087","78888887"}},
    {MINER, 0, {"0EEEEEE0","EEEFFEEE","0CC0C0C0","0CCCCCC0",
                "99FFFF99","C0FFFF0C","09900990","77000077"}},
    {MINER, 1, {"0EEEEEE0","EEEFFEEE","0C0C0CC0","0CCCCCC0",
                "09FFFF90","0CFFFFC0","00999900","00777700"}},
    {BUG, 0, {"E000000E","0E0CC0E0","00CCCC00","CCFCCFCC",
              "00CCCC00","CC4444CC","004CC400","CC0000CC"}},
    {BUG, 1, {"0E0000E0","0E0CC0E0","C0CCCC0C","0CFCCFC0",
              "C0CCCC0C","0C4444C0","C04CC40C","0C0000C0"}},
    {MOTH, 0, {"DD0000DD","DFD00DFD","DDD55DDD","0DDFFDD0",
               "00D55D00","0DD55DD0","DFD55DFD","DD0000DD"}},
    {MOTH, 1, {"000DD000","00D00D00","00D55D00","0DDFFDD0",
               "0DD55DD0","0DD55DD0","00D55D00","000DD000"}},
    {SLIME, 0, {"2A222A22","AFA2AAA2","2A222A22","222A2222",
                "22AFA22A","A22A22AF","222222AA","2A222222"}},
    {SLIME, 1, {"222222A2","2A22222A","AFA22A22","2A22AFA2",
                "22222A22","2A222222","AAA2A222","2A222222"}},
    {BLAST, 0, {"E00CC00E","0EC44CE0","0CEFFEC0","C4FFFF4C",
                "C4FFFF4C","0CEFFEC0","0EC44CE0","E00CC00E"}}
};

/* CGA has black, cyan, magenta and white. These inks suit the small shapes.
 * The large surfaces have pictures of their own, in CGA colors. */
static unsigned char cga_ink[16] = {
    0, 1, 1, 1, 2, 2, 2, 3, 0, 1, 1, 1, 2, 2, 3, 3
};

static struct art cga_art[] = {
    {DIRT, 0, {"20002000","00200020","00000000","20002000",
               "00200020","00000002","02002000","00020000"}},
    {DIRT, 1, {"00200020","20000000","00020002","02000000",
               "00002000","20020002","00000200","02002000"}},
    {WALL, 0, {"22202222","22202222","22202222","00000000",
               "22222220","22222220","22222220","00000000"}},
    {ROCK, 0, {"00333300","03333330","33333313","33333131",
               "33331313","33313131","03131310","00313100"}},
    {OPEN, 0, {"33333333","30000003","30222203","30233203",
               "30233203","30222203","30000003","33333333"}},
    {SLIME, 0, {"01001001","10110110","01001001","10110100",
                "01001011","10110100","01001011","10110100"}}
};

static int ink(int digit)
{
    return digit <= '9' ? digit - '0' : digit - 'A' + 10;
}

/* inks translates the colors of the pictures unless it is null. */
static void paint(gfx_tile_t tiles[KINDS][FRAMES], struct art *from,
                  int count, unsigned char *inks)
{
    int x, y, color;

    for (; count > 0; --count, ++from) {
        for (y = 0; y < 8; ++y)
            for (x = 0; x < 8; ++x) {
                color = ink(from->rows[y][x]);
                tiles[from->kind][from->frame].pixels[y][x] =
                    inks ? inks[color] : color;
            }
        if (!from->frame)
            tiles[from->kind][1] = tiles[from->kind][0];
    }
}

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

void art_build(gfx_tile_t tiles[KINDS][FRAMES], int cga)
{
    int i;

    paint(tiles, art, COUNT(art), cga ? cga_ink : (unsigned char *)0);
    if (cga)
        paint(tiles, cga_art, COUNT(cga_art), (unsigned char *)0);
    for (i = 0; i < FRAMES; ++i)
        tiles[GEMBLAST][i] = tiles[BLAST][i];
}
