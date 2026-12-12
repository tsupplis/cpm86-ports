/* A 40-column status area sits below three independent card fans.
 * Each card exposes its rank and suit even when a later card overlaps it. */
#include <stdio.h>
#include <string.h>
#include "conio.h"
#include "gfx.h"
#include "util.h"
#include "bjtable.h"

extern int bjvideo(int bios);
extern void bjfill(unsigned segment, unsigned offset, int bytes, int rows,
                   int stride, int pattern);
extern void bjblit(unsigned offset, const unsigned char *pixels);
extern void bjefill(unsigned offset, int bytes, int rows, int color);
extern void bjglyph(unsigned offset, int ch, int color);
static int table_mode, native_vga;

static void table_text(int col, int row, char *message, int color)
{
    unsigned offset = 2560U*row + 8*col;
    if (!native_vga) {
        gfx_text(col, row, message, color);
        return;
    }
    while (*message && col++ < 40) {
        int ch = (unsigned char)*message++;
        bjglyph(offset, ch < 128 ? ch : '?', color);
        offset += 8;
    }
}
static int felt, paper, red, dark, gold;
static char last[41];
#define FELT_LEFT 16
#define FELT_RIGHT (319 - FELT_LEFT)
#define CARD_WIDTH 24
#define FELT_TOP 24
#define FELT_BOTTOM 127
#define CARD_STEP 11
/* Even the cheapest twelve cards in a single deck total 24 hard points.
 * No playing hand can take a thirteenth card. */
static int split;
static int hand_cards[3][12], hand_count[3];

static void line(int row, char *message)
{
    char field[41];
    int length = strlen(message);
    int left;
    if (length > 40) length = 40;
    left = (40 - length) / 2;
    memset(field, ' ', 40);
    memcpy(field + left, message, length);
    field[40] = 0;
    table_text(0, row, field, paper);
}

/* Felt rectangles start and end on byte boundaries and span an even
 * number of bytes. CGA packs four pixels per byte and interleaves rows
 * between two 8K banks, including on the Concurrent direct CGA renderer. */
static void fill_felt(int left, int top, int right, int bottom)
{
    int width = right - left + 1, height = bottom - top + 1;
    if (table_mode == MODE_CGA_320X200) {
        int bank, y, rows;
        for (bank = 0; bank < 2; ++bank) {
            y = top + ((top ^ bank) & 1);
            rows = (bottom - y + 2)/2;
            if (rows > 0)
                bjfill(0xb800, bank*8192 + (y/2)*80 + left/4,
                       width/4, rows, 80, felt*0x55);
        }
    } else if (table_mode == MODE_EGA_320X200) {
        bjefill(40U*top + left/8, width/8, height, felt);
    } else {
        /* After either backend accepts mode 13h it exposes the same linear page. */
        bjfill(0xa000, 320U*top + left, width, height, 320, felt);
    }
}

int table_open(int cga)
{
    int version = osver();
    int bios = version == 0x22 || version >= 0x60 ||
               (version == 0x41 && !(ostype() & OSTYPE_MULTIUSER));
    int adapter = bjvideo(bios);
    if (!cga && (!bios || adapter == MODE_VGA_320X200) &&
        gfx_mode(MODE_VGA_320X200) == 0)
        table_mode = MODE_VGA_320X200;
    else if (!cga && (!bios || adapter == MODE_EGA_320X200) &&
             gfx_mode(MODE_EGA_320X200) == 0)
        table_mode = MODE_EGA_320X200;
    else {
        if (!adapter || gfx_mode(MODE_CGA_320X200) != 0) return 0;
        table_mode = MODE_CGA_320X200;
        gfx_palette(0x10);
        gfx_palette(CGA_PALETTE_GRY);
    }
    cga = table_mode == MODE_CGA_320X200;
    native_vga = !bios && table_mode == MODE_VGA_320X200;
    felt = cga ? 1 : 2;
    paper = cga ? 3 : 15;
    red = cga ? 2 : 4;
    dark = cga ? 0 : 1;
    gold = cga ? 3 : 14;
    table_text(3, 0, "BLACKJACK", gold);
    table_text(14, 0, "Pays 3:2   Hits soft 17", paper);
    fill_felt(FELT_LEFT, FELT_TOP, FELT_RIGHT, FELT_BOTTOM);
    return 1;
}

void table_close(void)
{
    gfx_mode(MODE_TEXT);
}

/* A single hand and the dealer share the screen centerline. After a
 * split, each player fan and its caption share the center of a half. */
static int center_x(int lane)
{
    if (!lane || !split) return 160;
    return lane == 1 ? 88 : 232;
}

static void caption(int lane, int points)
{
    char label[18];
    char *name = !lane ? "Dealer" : !split ? "Your hand" :
                 lane == 1 ? "Hand 1" : "Hand 2";
    if (points) sprintf(label, "%s  %2d", name, points);
    else strcpy(label, name);
    table_text((center_x(lane) - 4*(int)strlen(label))/8,
             lane ? 16 : 2, label, paper);
}

void table_split(void)
{
    split = 1;
    hand_count[1] = 0;
    fill_felt(FELT_LEFT, 84, FELT_RIGHT, 115);
    line(16, "");
    caption(1, 0);
    caption(2, 0);
}

void table_round(int wager)
{
    char label[22];
    if (hand_count[0]) fill_felt(FELT_LEFT, 33, FELT_RIGHT, 64);
    if (hand_count[1]) fill_felt(FELT_LEFT, 84, FELT_RIGHT, 115);
    split = 0;
    memset(hand_count, 0, sizeof(hand_count));
    line(2, "");
    line(16, "");
    caption(0, 0);
    caption(1, 0);
    sprintf(label, "Wager $%d", wager);
    line(19, label);
    last[0] = 0;
    line(20, "");
    line(21, "");

}

/* Ranks use three bits per scanline. Ten has its own five-pixel glyph. */
static unsigned char ranks[][5] = {
    {2,5,7,5,5}, {6,1,2,4,7}, {6,1,2,1,6}, {5,5,7,1,1},
    {7,4,6,1,6}, {3,4,7,5,7}, {7,1,2,2,2}, {7,5,7,5,7},
    {7,5,7,1,6}, {23,21,21,21,23}, {1,1,1,5,2}, {2,5,5,7,3},
    {5,5,6,5,5}
};
static unsigned char suits[][7] = {
    {8,28,62,127,107,8,28}, {8,28,62,127,62,28,8},
    {54,127,127,62,28,8,0}, {28,28,107,127,107,8,28}
};

static void draw_card(int lane, int left, int card)
{
    gfx_tile_t tile;
    int tx, ty, x, y, px, py, col, ink = dark, rank = 0, suit = 0, width;
    if (card >= 0) {
        rank = card % 13;
        suit = card / 13;
        if (suit == 1 || suit == 2) ink = red;
    }
    width = rank == 9 ? 5 : 3;
    tile.mask = 0;
    for (ty = 0; ty < 4; ++ty)
        for (tx = 0; tx < 3; ++tx) {
            for (y = 0; y < 8; ++y)
                for (x = 0; x < 8; ++x) {
                    px = 8*tx + x;
                    py = 8*ty + y;
                    col = paper;
                    if ((px == 0 || px == 23) && (py == 0 || py == 31))
                        col = felt;
                    else if (px == 0 || px == 23 || py == 0 || py == 31)
                        col = 0;
                    else if (card < 0 && px >= 2 && px <= 20 && py >= 2 && py <= 28)
                        col = ((px + py) % 6 == 0 || (px - py + 30) % 6 == 0) ? paper : dark;
                    else if (card >= 0 && px >= 2 && px < 2+width && py >= 2 && py < 7 &&
                             (ranks[rank][py-2] & (1 << (width+1-px))))
                        col = ink;
                    else if (card >= 0 && px >= 2 && px < 9 && py >= 10 && py < 17 &&
                             (suits[suit][py-10] & (64 >> (px-2))))
                        col = ink;
                    else if (card >= 0 && px >= 12 && px < 19 && py >= 21 && py < 28 &&
                             (suits[suit][py-21] & (64 >> (px-12))))
                        col = ink;
                    tile.pixels[y][x] = col;
                }
            x = left + 8*tx;
            y = (lane ? 84 : 33) + 8*ty;
            if (table_mode == MODE_VGA_320X200)
                bjblit(320U*y + x, &tile.pixels[0][0]);
            else
                gfx_tile_draw(x, y, &tile, GFX_COPY);
        }
}

/* Reserve two positions for the opening deal. Recenter the fan on a hit;
 * revealing the dealer's hole card only repaints that position. */
void table_card(int lane, int slot, int card)
{
    int old = hand_count[lane], count, step = CARD_STEP, left, i;
    int span = split && lane ? 144 : FELT_RIGHT-FELT_LEFT+1;
    hand_cards[lane][slot] = card;
    if (slot >= old) hand_count[lane] = slot + 1;
    count = hand_count[lane];
    if (count < 2 && !(split && lane)) count = 2;
    if (CARD_WIDTH + step*(count-1) > span)
        step = (span-CARD_WIDTH)/(count-1);
    left = center_x(lane) - (CARD_WIDTH + step*(count-1))/2;
    if (slot >= old && (old >= 2 || (old == 1 && split && lane))) {
        for (i = 0; i < hand_count[lane]; ++i)
            draw_card(lane, left + i*step, hand_cards[lane][i]);
    } else
        draw_card(lane, left + slot*step, card);
}

void table_total(int lane, int points)
{
    caption(lane, points);
}

void table_balance(char *message)
{
    line(19, message);
}

void table_note(char *message)
{
    line(20, last);
    line(21, message);
    sprintf(last, "%.39s", message);
}

/* Use the established console input path but echo into the graphics row.
 * Consume the whole line, including invalid input, just like the text UI. */
int table_number(char *prompt)
{
    char buf[12];
    int n = 0, c, excess = 0, i, start, end, value = 0;
    line(22, prompt);
    line(23, "");
    for (;;) {
        c = getch() & 255;
        if (c == 3 || c == 26 || c == 27) return -1;
        if (c == '\r' || c == '\n') break;
        if (c == 8 || c == 127) {
            if (excess) --excess;
            else if (n) --n;
        } else if (n < 10) buf[n++] = c;
        else if (excess < 32767) ++excess;
        buf[n] = 0;
        line(23, buf);
    }
    start = 0;
    end = n;
    while (start < end && (buf[start]==' ' || buf[start]=='\t')) ++start;
    while (end > start && (buf[end-1]==' ' || buf[end-1]=='\t')) --end;
    if (excess || start == end) return -2;
    for (i = start; i < end; ++i) {
        if (buf[i] < '0' || buf[i] > '9' || value >= 1000) return -2;
        value = value * 10 + buf[i] - '0';
    }
    return value;
}
