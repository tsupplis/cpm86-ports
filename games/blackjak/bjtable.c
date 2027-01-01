/* A felt table with three independent card fans above a 40-column status
 * area. Each card exposes its rank and suit even when a later card overlaps
 * it. */
#include <stdio.h>
#include <string.h>
#include <x86.h>
#include "conio.h"
#include "gfx.h"
#include "util.h"
#include "bjtable.h"

extern int bjvideo(int bios);
extern void bjfill(unsigned segment, unsigned offset, int bytes, int rows,
                   int stride, int pattern);
extern void bjefill(unsigned offset, int bytes, int rows, int color);
static int table_mode;

/* The table is laid out for 320 x 200 pixels and 40 x 25 text cells. A
 * Hercules card shows it in the middle of 720 x 348: two pixels for one
 * across, three lines for two down. */
#define HERCULES_LEFT 40
static int hercules;

static int across(int x)
{
    return hercules ? HERCULES_LEFT + 2*x : x;
}

static int down(int y)
{
    return hercules ? y + y/2 : y;
}

static int felt, paper, red, rim, gold, back, lattice, trim;
static char last[41];
#define FELT_TOP 10
#define FELT_BOTTOM 157
#define LANE_LEFT 8             /* cards and captions stay between these */
#define LANE_RIGHT 311
#define CARD_WIDTH 40
#define CARD_HEIGHT 52
#define SHADOW 2                /* to the right of and below a card */
#define CARD_STEP 16
#define DEALER_TOP 25
#define PLAYER_TOP 90
#define DEALER_ROW 2            /* text rows of the captions */
#define PLAYER_ROW 18
#define HOUSE_ROW 10            /* the wager and the house rules, between the fans */
#define BALANCE_COLUMN 11       /* the balance takes the rest of the title row */
#define CHIP_WIDTH 24
#define CHIP_HEIGHT 8
/* Even the cheapest twelve cards in a single deck total 24 hard points.
 * No playing hand can take a thirteenth card. */
static int split;
static int hand_cards[3][12], hand_count[3];

/* Felt rectangles start and end on byte boundaries and span an even
 * number of bytes. CGA packs four pixels per byte and interleaves rows
 * between two 8K banks, including on the Concurrent direct CGA renderer. */
static void fill_felt(int left, int top, int right, int bottom)
{
    int width = right - left + 1, height = bottom - top + 1;
    if (hercules) {
        gfx_fill_rect(across(left), down(top), across(right + 1) - 1,
                      down(bottom + 1) - 1, felt);
    } else if (table_mode == MODE_CGA_320X200) {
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

/* Ink the set bits of a mark, the leftmost of width bits first, each
 * `scale` pixels wide. */
static void mark(unsigned char *line, int bits, int width, int scale, int ink)
{
    for (; width--; line += scale)
        if (bits & (1 << width))
            memset(line, ink, scale);
}

/* A row of pixels of the layout. */
static void scan(int left, int y, unsigned char *row, int count)
{
    static unsigned char twice[2*320];
    int i, line;
    if (!hercules) {
        gfx_scanline(left, y, row, count);
        return;
    }
    for (i = 0; i < count; ++i)
        twice[2*i] = twice[2*i + 1] = row[i];
    for (line = down(y); line < down(y + 1); ++line)
        gfx_scanline(across(left), line, twice, 2*count);
}

/* The IBM PC ROM holds the 8 x 8 shapes of characters 0 to 127. */
#define FONT_SEGMENT 0xf000
#define FONT_OFFSET 0xfa6e

/* Text on a ground of one color, at a cell of the 40 x 25 grid. */
static void table_text(int col, int row, char *message, int color, int ground)
{
    static unsigned char pixels[320];
    int length = strlen(message), y, i;
    if (length > 40 - col) length = 40 - col;
    for (y = 0; y < 8; ++y) {
        memset(pixels, ground, 8*length);
        for (i = 0; i < length; ++i)
            mark(pixels + 8*i, peekb(FONT_OFFSET + 8*(message[i] & 127) + y, FONT_SEGMENT),
                 8, 1, color);
        scan(8*col, 8*row + y, pixels, 8*length);
    }
}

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
    table_text(0, row, field, paper, 0);
}

/* A rectangle of lines, `inset` pixels inside the felt. */
static void frame(int inset, int color)
{
    int left = inset, right = 319 - inset;
    int top = FELT_TOP + inset, bottom = FELT_BOTTOM - inset;
    gfx_line(across(left), down(top), across(right), down(top), color);
    gfx_line(across(left), down(bottom), across(right), down(bottom), color);
    gfx_line(across(left), down(top), across(left), down(bottom), color);
    gfx_line(across(right), down(top), across(right), down(bottom), color);
}

/* A gaming chip seen from the side, with a black outline. */
static void chip(int left, int top, int color)
{
    static unsigned char inset[CHIP_HEIGHT] = { 4, 2, 0, 0, 0, 0, 2, 4 };
    unsigned char row[CHIP_WIDTH];
    int y, width;
    for (y = 0; y < CHIP_HEIGHT; ++y) {
        width = CHIP_WIDTH - 2*inset[y];
        memset(row, y == 0 || y == CHIP_HEIGHT - 1 ? 0 : color, width);
        row[0] = row[width - 1] = 0;
        scan(left + inset[y], top + y, row, width);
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
    else if (adapter && gfx_mode(MODE_CGA_320X200) == 0) {
        table_mode = MODE_CGA_320X200;
        gfx_palette(0x10);
        gfx_palette(CGA_PALETTE_GRY);
    } else if (gfx_mode(MODE_HERCULES) == 0)
        table_mode = MODE_HERCULES;
    else
        return 0;
    cga = table_mode == MODE_CGA_320X200;
    hercules = table_mode == MODE_HERCULES;
    /* On a Hercules card the felt is black and everything else white. */
    felt = hercules ? 0 : cga ? 1 : 2;
    paper = hercules ? 1 : cga ? 3 : 15;
    red = hercules ? 0 : cga ? 2 : 4;
    rim = cga || hercules ? 0 : 8;
    gold = hercules ? 1 : cga ? 3 : 14;
    back = hercules ? 0 : cga ? 2 : 1;
    lattice = hercules ? 1 : cga ? 3 : 9;
    trim = hercules ? 1 : cga ? 2 : 6;
    table_text(1, 0, "BLACKJACK", gold, 0);
    fill_felt(0, FELT_TOP, 319, FELT_BOTTOM);
    frame(2, gold);
    frame(4, trim);
    chip(16, 81, hercules ? 1 : cga ? 2 : 9);
    chip(16, 78, paper);
    chip(16, 75, hercules ? 1 : cga ? 2 : 12);
    table_text(16, HOUSE_ROW, "Pays 3:2  Hits soft 17", gold, felt);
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

/* A caption only grows during a round, so it covers its last text. */
static void caption(int lane, int points)
{
    char label[20];
    char *name = !lane ? "Dealer" : !split ? "Your hand" :
                 lane == 1 ? "Hand 1" : "Hand 2";
    if (points) sprintf(label, "%s  %2d", name, points);
    else strcpy(label, name);
    table_text((center_x(lane) - 4*(int)strlen(label))/8,
             lane ? PLAYER_ROW : DEALER_ROW, label, paper, felt);
}

static void clear_caption(int row)
{
    fill_felt(LANE_LEFT, 8*row, LANE_RIGHT, 8*row + 7);
}

static void clear_fan(int top)
{
    fill_felt(LANE_LEFT, top, LANE_RIGHT, top + CARD_HEIGHT + SHADOW - 1);
}

void table_split(void)
{
    split = 1;
    hand_count[1] = 0;
    clear_fan(PLAYER_TOP);
    clear_caption(PLAYER_ROW);
    caption(1, 0);
    caption(2, 0);
}

void table_round(int wager)
{
    char label[10];
    if (hand_count[0]) clear_fan(DEALER_TOP);
    if (hand_count[1]) clear_fan(PLAYER_TOP);
    split = 0;
    memset(hand_count, 0, sizeof(hand_count));
    clear_caption(DEALER_ROW);
    clear_caption(PLAYER_ROW);
    caption(0, 0);
    caption(1, 0);
    fill_felt(48, 8*HOUSE_ROW, 103, 8*HOUSE_ROW + 7);
    sprintf(label, "$%d", wager);
    table_text(6, HOUSE_ROW, label, gold, felt);
    last[0] = 0;
    line(20, "");
    line(21, "");
}

/* Ranks use five bits per scanline, ace first. Ten takes nine. */
#define RANK_HEIGHT 7
#define SUIT_SIZE 7
/* The middle suit is BIG times larger and starts right of what the next
 * card of a fan leaves visible. */
#define BIG 3
static unsigned short ranks[][RANK_HEIGHT] = {
    {14,17,17,31,17,17,17}, {14,17,1,6,8,16,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,30,1,1,17,14}, {6,8,16,30,17,17,14},
    {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},
    {142,401,145,145,145,145,462}, {7,2,2,2,2,18,12},
    {14,17,17,17,21,18,13}, {17,18,20,24,20,18,17}
};
static unsigned char suits[][SUIT_SIZE] = {
    {8,28,62,127,107,8,28}, {8,28,62,127,62,28,8},
    {54,127,127,62,28,8,0}, {28,28,107,127,107,8,28}
};

/* One scanline of a card's face or back, between its side edges. */
static void card_row(unsigned char *line, int y, int card)
{
    int x, rank = card % 13, suit = card / 13;
    int ink = suit == 1 || suit == 2 ? red : 0;
    if (card < 0) {
        if (y >= 3 && y < CARD_HEIGHT - 3)
            for (x = 3; x < CARD_WIDTH - 3; ++x)
                line[x] = (x + y) % 6 == 0 || (x - y + 60) % 6 == 0 ? lattice : back;
    } else if (y >= 3 && y < 3 + RANK_HEIGHT)
        mark(line + 3, ranks[rank][y - 3], rank == 9 ? 9 : 5, 1, ink);
    else if (y >= 12 && y < 12 + SUIT_SIZE)
        mark(line + 3, suits[suit][y - 12], SUIT_SIZE, 1, ink);
    else if (y >= 24 && y < 24 + BIG*SUIT_SIZE)
        mark(line + CARD_STEP + 1, suits[suit][(y - 24)/BIG], SUIT_SIZE, BIG, ink);
}

/* over: the card lies on the one to its left, whose face and shadow show
 * where this card's left corners are cut out. */
static void draw_card(int lane, int left, int card, int over)
{
    unsigned char line[CARD_WIDTH + SHADOW];
    int y, corner, top = lane ? PLAYER_TOP : DEALER_TOP;
    for (y = 0; y < CARD_HEIGHT + SHADOW; ++y) {
        if (y < CARD_HEIGHT) {
            corner = y == 0 || y == CARD_HEIGHT - 1;
            memset(line, corner ? rim : paper, CARD_WIDTH);
            line[0] = corner ? (over ? paper : felt) : rim;
            line[CARD_WIDTH - 1] = !corner ? rim : y ? 0 : felt;
            memset(line + CARD_WIDTH, y < SHADOW ? felt : 0, SHADOW);
            card_row(line, y, card);
        } else {
            memset(line, 0, CARD_WIDTH + SHADOW);
            if (!over) memset(line, felt, SHADOW);
        }
        scan(left, top + y, line, CARD_WIDTH + SHADOW);
    }
}

/* Reserve two positions for the opening deal. Recenter the fan on a hit;
 * revealing the dealer's hole card only repaints that position. */
void table_card(int lane, int slot, int card)
{
    int old = hand_count[lane], count, step = CARD_STEP, left, i;
    int span = split && lane ? 144 : LANE_RIGHT - LANE_LEFT + 1 - SHADOW;
    hand_cards[lane][slot] = card;
    if (slot >= old) hand_count[lane] = slot + 1;
    count = hand_count[lane];
    if (count < 2 && !(split && lane)) count = 2;
    if (CARD_WIDTH + step*(count-1) > span)
        step = (span-CARD_WIDTH)/(count-1);
    left = center_x(lane) - (CARD_WIDTH + step*(count-1))/2;
    if (slot >= old && (old >= 2 || (old == 1 && split && lane))) {
        for (i = 0; i < hand_count[lane]; ++i)
            draw_card(lane, left + i*step, hand_cards[lane][i], i > 0);
    } else
        draw_card(lane, left + slot*step, card, slot > 0);
}

void table_total(int lane, int points)
{
    caption(lane, points);
}

/* Right-aligned in the title row. */
void table_balance(char *message)
{
    char field[41 - BALANCE_COLUMN];
    int width = 40 - BALANCE_COLUMN, length = strlen(message);
    if (length > width) length = width;
    memset(field, ' ', width);
    memcpy(field + width - length, message, length);
    field[width] = 0;
    table_text(BALANCE_COLUMN, 0, field, paper, 0);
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
