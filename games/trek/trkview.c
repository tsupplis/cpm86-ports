#include <string.h>
#include <stdio.h>
#include "board.h"
#include "conio.h"
#include "pace.h"
#include "trkmsg.h"
#include "trkview.h"

#define COLUMNS BOARD_COLUMNS

#define CELL 16                 /* pixels of a sector each way */
#define GRID_LEFT 12
#define GRID_TOP 12
#define NOTE_COLUMN 3           /* "Sensors out", in the middle of the grid */
#define NOTE_ROW 9
#define PANEL 22                /* text column of the gauges */
#define VALUE (PANEL + 10)
#define VALUE_WIDTH 8
/* Text rows of the gauges. The energy has a bar under it. */
enum {
    TITLE_ROW, CONDITION_ROW = 2, QUADRANT_ROW, SECTOR_ROW, YEARS_ROW, STARDATE_ROW,
    ENERGY_ROW, BAR_ROW, TORPEDOES_ROW, KLINGONS_ROW, GALAXY_ROW
};
#define BAR_LEFT (8 * PANEL)
#define BAR_TOP (8 * BAR_ROW + 2)
#define BAR_WIDTH 128
#define MAP_LEFT 184
#define MAP_TOP 96
#define MAP_ACROSS 16           /* pixels of a quadrant on the map */
#define MAP_DOWN 6
#define LOG_ROW 18
#define LOG_ROWS 5
#define PROMPT_ROW 23
#define LONG_PROMPT 30          /* a longer prompt goes to the messages */
#define TRACK_TICKS 2
#define ESC 27

enum ink {
    BLACK, SHIP_INK, FOE_INK, BASE_INK, STAR_INK, DOT_INK, FRAME_INK, LABEL_INK,
    VALUE_INK, CALM_INK, CAUTION_INK, TRACK_INK, KNOWN_INK, INKS
};
static const unsigned char sixteen[INKS] = { 0, 15, 12, 10, 14, 8, 9, 7, 15, 10, 14, 11, 1 };
static const unsigned char four[INKS] = { 0, 3, 2, 1, 3, 1, 1, 3, 3, 1, 3, 1, 0 };

/* By sector code, from ENT: sixteen rows of sixteen pixels. */
static const unsigned short icons[][CELL] = {
    { 0x0000, 0x07e0, 0x1ff8, 0x3ffc, 0x1ff8, 0x07e0, 0x0180, 0x0180,
      0x2184, 0x27e4, 0x3ffc, 0x27e4, 0x2184, 0x0000, 0x0000, 0x0000 },
    { 0x0000, 0x0000, 0x03c0, 0x07e0, 0x03c0, 0x0180, 0x0180, 0x8181,
      0xc3c3, 0xffff, 0xc3c3, 0x8181, 0x0000, 0x0000, 0x0000, 0x0000 },
    { 0x0000, 0x0000, 0x07e0, 0x1818, 0x2184, 0x2184, 0x4182, 0x4ff2,
      0x4ff2, 0x4182, 0x2184, 0x2184, 0x1818, 0x07e0, 0x0000, 0x0000 },
    { 0x0000, 0x0000, 0x0000, 0x0100, 0x0100, 0x0920, 0x07c0, 0x1ff0,
      0x07c0, 0x0920, 0x0100, 0x0100, 0x0000, 0x0000, 0x0000, 0x0000 }
};
static const unsigned char icon_ink[] = { SHIP_INK, FOE_INK, BASE_INK, STAR_INK };

static int colors;
/* What the screen shows now. 0 in `sector`: nothing, not even the dot of an
 * empty sector. NOT_SHOWN in `record`: nothing. */
#define NOT_SHOWN (-2)
static char sector[SIDE][SIDE];
static int record[SIDE][SIDE];
static int marked_row, marked_col;      /* the quadrant outlined on the map */
static int blind;

static int color(int ink)
{
    switch (colors) {
    case 16: return sixteen[ink];
    case 4: return four[ink];
    }
    return ink != BLACK && ink != KNOWN_INK;
}


static void fill(int left, int top, int right, int bottom, int ink)
{
    board_fill(left, top, right, bottom, color(ink));
}

static void text(int column, int row, char *s, int ink)
{
    board_text(column, row, s, color(ink), 0);
}

/* Text in a field of `width` cells, the rest of it blank. */
static void field(int column, int row, char *s, int width, int ink)
{
    char cells[COLUMNS + 1];
    int length = strlen(s);

    if (length > width)
        length = width;
    memcpy(cells, s, length);
    cells[length] = 0;
    text(column, row, cells, ink);
    if (length < width)
        fill(8 * (column + length), 8 * row, 8 * (column + width) - 1, 8 * row + 7, BLACK);
}

static void draw_sector(int row, int col, int code)
{
    int left = GRID_LEFT + CELL * col, top = GRID_TOP + CELL * row, y, x, ink;
    unsigned char pixels[CELL];
    const unsigned short *icon;

    if (code < ENT) {
        fill(left, top, left + CELL - 1, top + CELL - 1, BLACK);
        if (code == EMPTY)
            fill(left + CELL / 2 - 1, top + CELL / 2 - 1, left + CELL / 2 - 1,
                top + CELL / 2 - 1, DOT_INK);
        return;
    }
    icon = icons[code - ENT];
    ink = color(icon_ink[code - ENT]);
    for (y = 0; y < CELL; y++) {
        for (x = 0; x < CELL; x++)
            pixels[x] = icon[y] & (0x8000u >> x) ? ink : 0;
        board_row(left, top + y, pixels, CELL);
    }
}

static void draw_sectors(const struct scene *s)
{
    int row, col, code;

    if ((s->blind != 0) != blind) {
        blind = s->blind != 0;
        fill(GRID_LEFT, GRID_TOP, GRID_LEFT + SIDE * CELL - 1, GRID_TOP + SIDE * CELL - 1,
            BLACK);
        memset(sector, 0, sizeof sector);
        if (blind)
            text(NOTE_COLUMN, NOTE_ROW, "Sensors out", FOE_INK);
    }
    if (blind)
        return;
    for (row = 0; row < SIDE; row++)
        for (col = 0; col < SIDE; col++) {
            code = s->sector[row][col];
            if (code != sector[row][col]) {
                draw_sector(row, col, code);
                sector[row][col] = code;
            }
        }
}

static void number(int row, int value, int ink)
{
    char digits[8];

    sprintf(digits, "%d", value);
    field(VALUE, row, digits, VALUE_WIDTH, ink);
}

static void place(int row, int first, int second)
{
    char digits[8];

    sprintf(digits, "%d-%d", first + 1, second + 1);
    field(VALUE, row, digits, VALUE_WIDTH, VALUE_INK);
}

static void draw_gauges(const struct scene *s)
{
    int energy = s->energy < 0 ? 0 : s->energy;
    int lit = (int)((long)energy * BAR_WIDTH / s->energy_max);
    static const unsigned char alarms[CONDITIONS] = { CALM_INK, CAUTION_INK, FOE_INK, TRACK_INK };
    int alarm = alarms[s->condition];

    field(VALUE, CONDITION_ROW, trek_conditions[s->condition], VALUE_WIDTH, alarm);
    place(QUADRANT_ROW, s->quad_row, s->quad_col);
    place(SECTOR_ROW, s->ent_row, s->ent_col);
    number(YEARS_ROW, s->years, VALUE_INK);
    number(STARDATE_ROW, s->stardate, VALUE_INK);
    number(ENERGY_ROW, energy, VALUE_INK);
    if (lit > BAR_WIDTH)
        lit = BAR_WIDTH;
    if (lit)
        fill(BAR_LEFT, BAR_TOP, BAR_LEFT + lit - 1, BAR_TOP + 3, alarm == FOE_INK ? FOE_INK : CALM_INK);
    if (lit < BAR_WIDTH)
        fill(BAR_LEFT + lit, BAR_TOP, BAR_LEFT + BAR_WIDTH - 1, BAR_TOP + 3, BLACK);
    number(TORPEDOES_ROW, s->torpedoes, VALUE_INK);
    number(KLINGONS_ROW, s->klingons, FOE_INK);
}

/* A quadrant of the map: a pip for each Klingon up to four, then a block for
 * a starbase. Without a color to spare a line under it tells known from
 * unknown. */
static void draw_record(int row, int col, int value, int marked)
{
    int left = MAP_LEFT + MAP_ACROSS * col, top = MAP_TOP + MAP_DOWN * row;
    int i;

    fill(left, top, left + MAP_ACROSS - 1, top + MAP_DOWN - 1, BLACK);
    if (value == UNKNOWN)
        fill(left + MAP_ACROSS / 2 - 1, top + MAP_DOWN / 2 - 1, left + MAP_ACROSS / 2,
            top + MAP_DOWN / 2 - 1, DOT_INK);
    else {
        fill(left + 1, top + 1, left + MAP_ACROSS - 2, top + MAP_DOWN - 2, KNOWN_INK);
        if (colors != 16)
            fill(left + 1, top + MAP_DOWN - 2, left + MAP_ACROSS - 2, top + MAP_DOWN - 2,
                LABEL_INK);
        for (i = 0; i < RECORD_KLINGONS(value) && i < 4; i++)
            fill(left + 1 + 3 * i, top + 1, left + 2 + 3 * i, top + 2, FOE_INK);
        if (RECORD_BASES(value))
            fill(left + MAP_ACROSS - 3, top + 1, left + MAP_ACROSS - 2, top + 3, BASE_INK);
    }
    if (marked)
        board_box(left, top, left + MAP_ACROSS - 1, top + MAP_DOWN - 1, color(VALUE_INK));
}

static void draw_records(const struct scene *s)
{
    int row, col, value, moved = s->quad_row != marked_row || s->quad_col != marked_col;

    for (row = 0; row < SIDE; row++)
        for (col = 0; col < SIDE; col++) {
            int here = row == s->quad_row && col == s->quad_col;
            int was = row == marked_row && col == marked_col;

            value = s->no_records ? UNKNOWN : s->record[row][col];
            if (value != record[row][col] || (moved && (here || was))) {
                draw_record(row, col, value, here);
                record[row][col] = value;
            }
        }
    marked_row = s->quad_row;
    marked_col = s->quad_col;
}

static void scene(const struct scene *s)
{
    draw_sectors(s);
    draw_gauges(s);
    draw_records(s);
}

static void draw_frame(void)
{
    static const struct { char row; char *text; } labels[] = {
        { CONDITION_ROW, "Condition" }, { QUADRANT_ROW, "Quadrant" }, { SECTOR_ROW, "Sector" },
        { YEARS_ROW, "Years" }, { STARDATE_ROW, "Stardate" }, { ENERGY_ROW, "Energy" },
        { TORPEDOES_ROW, "Torpedoes" }, { KLINGONS_ROW, "Klingons" }, { GALAXY_ROW, "Galaxy" }
    };
    char digit[2];
    int i;

    text(PANEL, TITLE_ROW, "STAR TREK", STAR_INK);
    board_box(GRID_LEFT - 2, GRID_TOP - 2, GRID_LEFT + SIDE * CELL + 1,
        GRID_TOP + SIDE * CELL + 1, color(FRAME_INK));
    digit[1] = 0;
    for (i = 0; i < SIDE; i++) {
        digit[0] = '1' + i;
        text(2 + 2 * i, 0, digit, DOT_INK);
        text(0, 2 + 2 * i, digit, DOT_INK);
    }
    for (i = 0; i < (int)(sizeof labels / sizeof *labels); i++)
        text(PANEL, labels[i].row, labels[i].text, LABEL_INK);
}

static void show_message(int row, char *line)
{
    text(0, LOG_ROW + row, line, VALUE_INK);
}

static void clear_messages(void)
{
    fill(0, 8 * LOG_ROW, 8 * COLUMNS - 1, 8 * (LOG_ROW + LOG_ROWS) - 1, BLACK);
}

static int left_with(int key)
{
    return key == 3 || key == 26 || key == ESC;
}

/* Esc shows what follows without another wait. */
static int more(void)
{
    int key;

    field(0, PROMPT_ROW, "-- more --", COLUMNS, CAUTION_INK);
    key = getch() & 255;
    field(0, PROMPT_ROW, "", COLUMNS, BLACK);
    return !left_with(key);
}

/* A line typed by the player, without its end. 0 if the player left. */
static int input(char *prompt, char *line, int size)
{
    int length = 0, start, c;

    if (strlen(prompt) > LONG_PROMPT) {
        msg_say(prompt);
        prompt = "? ";
    }
    msg_flush();
    start = strlen(prompt);
    field(0, PROMPT_ROW, prompt, COLUMNS, CAUTION_INK);
    msg_read();
    line[0] = 0;
    for (;;) {
        c = getch() & 255;
        if (left_with(c))
            return 0;
        if (c == '\r' || c == '\n')
            break;
        if (c == 8 || c == 127) {
            if (length)
                length--;
        } else if (c >= ' ' && length < size - 1 && start + length < COLUMNS - 1)
            line[length++] = c;
        line[length] = 0;
        field(start, PROMPT_ROW, line, COLUMNS - start, VALUE_INK);
    }
    field(0, PROMPT_ROW, "", COLUMNS, BLACK);
    return 1;
}

static int ask_line(char *prompt, char *line, int size, int blank_ok)
{
    do
        if (!input(prompt, line, size))
            return 0;
    while (!blank_ok && !line[0]);
    return 1;
}

static int ask_number(char *prompt, double *value)
{
    char line[16];

    return input(prompt, line, sizeof line) && sscanf(line, "%lf", value) == 1;
}

/* The map shows them all the time. */
static void records(const struct scene *s)
{
    (void)s;
    msg_say("The galactic records are on the galaxy map.\n");
}

/* The pace starts to count from here. */
static void aim(void)
{
    pace_frames();
}

/* A dot in the sector, for a moment. None on a grid without sensors. */
static void track(int row, int col)
{
    int x = GRID_LEFT + CELL * col + CELL / 2 - 1, y = GRID_TOP + CELL * row + CELL / 2 - 1;
    int ticks;

    if (blind)
        return;
    fill(x, y, x + 1, y + 1, TRACK_INK);
    sector[row][col] = 0;               /* to be drawn again */
    for (ticks = 0; ticks < TRACK_TICKS; )
        ticks += pace_frames();
}

const struct screen *view_open(int reduced)
{
    static const struct msg_area messages = {
        COLUMNS, LOG_ROWS, show_message, clear_messages, more
    };
    static const struct screen view = {
        msg_say, ask_line, ask_number, scene, records, aim, track
    };
    int row, col;

    colors = board_open(reduced);
    if (!colors)
        return 0;
    memset(sector, 0, sizeof sector);
    for (row = 0; row < SIDE; row++)
        for (col = 0; col < SIDE; col++)
            record[row][col] = NOT_SHOWN;
    marked_row = marked_col = -1;
    blind = 0;
    msg_open(&messages);
    draw_frame();
    return &view;
}

void view_close(void)
{
    board_close();
}
