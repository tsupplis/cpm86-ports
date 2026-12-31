#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "conio.h"
#include "sheet.h"
#include "keys.h"
#include "colors.h"
#include "entry.h"
#include "clip.h"
#include "sylk.h"
#include "structur.h"
#include "formula.h"
#include "report.h"
#include "fsave.h"
#include "overlay.h"

#include "view.h"

/* The command loop owns the selection and dirty flag. row/col are the
 * requested cursor position; view_select maps it into the active pane on
 * each loop. Split and pane commands copy the active cursor back here. */
static View view;
static NumberFormats formats;
static int row, col, dirty;
static int marking, anchor_r, anchor_c;
static char filename[16];
/* Results changed by the last committed entry, held until the grid shows
 * them. NULL when there was no memory to track them. */
static CellSet *changed;

/* Bounds describe the visible selection independently of drag direction.
 * An inverted row interval means that only the cursor is highlighted. */
typedef struct {
    int row, col, top, bottom, left, right, pane;
} Selection;

/* Commands share the painter's ordered bounds even when the user marks
 * from the bottom right. An unmarked command addresses just the cursor. */
static void current_selection(Selection *s)
{
    s->row = row;
    s->col = col;
    s->pane = view.active;
    s->top = marking && anchor_r < row ? anchor_r : row;
    s->bottom = marking && anchor_r > row ? anchor_r : row;
    s->left = marking && anchor_c < col ? anchor_c : col;
    s->right = marking && anchor_c > col ? anchor_c : col;
}

enum { PLAIN, RANGE_CELL, CURSOR_CELL };

static int cell_style(const Selection *s, int r, int c, int active)
{
    if (active && r == s->row && c == s->col)
        return CURSOR_CELL;
    if (r >= s->top && r <= s->bottom && c >= s->left && c <= s->right)
        return RANGE_CELL;
    return PLAIN;
}

/* Keep one screen of ordinary fields in DATA, leaving EXTRA for cells.
 * Modulo indexing lets overlapping rows and columns survive either scroll
 * direction. A collision simply replaces the entry. Store only text so
 * cursor and range attributes always follow the current selection. */
#define CACHE_COLS ((VIEW_COLS - ROW_HEADER) / DEFAULT_WIDTH)
typedef struct {
    unsigned char row, col;
    char text[DEFAULT_WIDTH + 1];
} DisplayField;

static DisplayField *display;

/* Navigation can keep formatted text between paints. Give the heap back
 * before commands that may need clipboard, load or calculation workspace.
 * Dropping the entire cache also invalidates off-screen formula results. */
static void release_display(void)
{
    if (display) {
        free(display);
        display = NULL;
    }
}

static void draw_cell(int r, int c, int width, int style)
{
    char part[MAX_WIDTH + 1], *text = part;
    DisplayField *field;

    if (display && width <= DEFAULT_WIDTH) {
        field = &display[(r % VIEW_ROWS) * CACHE_COLS + c % CACHE_COLS];
        text = field->text;
        /* format_cell pads every field to its displayed width. An empty
         * string is invalid even at A1, and clipping changes the width. */
        if (field->row != r || field->col != c || strlen(text) != width) {
            format_cell(text, width, r, c, &formats);
            field->row = r;
            field->col = c;
        }
    } else
        format_cell(text, width, r, c, &formats);
    if (style == CURSOR_CELL)
        cputs(COLOR_SELECTED);
    else if (style == RANGE_CELL)
        cputs("\033b@\033cC");
    cputs(text);
    if (style != PLAIN)
        cputs(COLOR_NORMAL);
}

static int draw_heading(const Pane *p)
{
    int c, width, len, spare = p->span - ROW_HEADER;
    char part[VIEW_COLS], name[3];
    cputs(COLOR_TITLE);
    cputs("    ");
    for (c = 0; c < p->count; ++c) {
        width = p->widths[c];
        spare -= width;
        memset(part, ' ', width);
        len = formula_column(name, p->cols[c]);
        memcpy(part + (width - len + 1) / 2, name, len);
        part[width] = 0;
        cputs(part);
    }
    memset(part, ' ', spare);
    if (spare >= 3 && p->cols[p->count - 1] < COLS - 1)
        memcpy(part + spare - 3, "...", 3);
    part[spare] = 0;
    cputs(part);
    return spare;
}

static void paint_cell(const Pane *p, int r, int c, int style)
{
    int y, x, width;
    if (view_position(p, r, c, &y, &x, &width)) {
        gotoxy(y, x);
        draw_cell(r, c, width, style);
    }
}

/* A committed entry changes only itself and the results that depend on it.
 * Every other cell keeps its text on the terminal. */
static void paint_values(const Pane *p, const Selection *now, int active)
{
    int i, r;
    unsigned cursor;
    Cell cell;
    for (i = 0; i < p->height; ++i) {
        r = p->rows[i];
        cursor = 0;
        while (cell_next(r, &cursor, &cell))
            if (cell.kind == FORMULA && (r != now->row || cell.col != now->col) &&
                (!changed || set_has(changed, r, cell.col)))
                paint_cell(p, r, cell.col, PLAIN);
    }
    paint_cell(p, now->row, now->col, active ? CURSOR_CELL : PLAIN);
}

/* Mark the occupied columns so that a cleared row can skip its blanks. */
static void occupied(int r, char *used)
{
    unsigned cursor = 0;
    Cell cell;
    memset(used, 0, COLS);
    while (cell_next(r, &cursor, &cell))
        used[cell.col] = 1;
}

/* Draw one pane row and its number. A row that reaches the edge of the
 * screen is erased first and skips its blanks. Otherwise pad spaces cover
 * what variable-width scrolling left of the old last cell. */
static void draw_row(const Pane *p, int line, const Selection *now, int active, int pad)
{
    int c, style, r = p->rows[line], x = p->x + ROW_HEADER;
    int clear = p->x + p->span == VIEW_COLS, placed = 1;
    char part[VIEW_COLS], used[COLS];
    gotoxy(p->y + line + 1, p->x);
    cputs(COLOR_TITLE);
    sprintf(part, "%3d ", r + 1);
    cputs(part);
    cputs(COLOR_NORMAL);
    if (clear) {
        clreol();
        occupied(r, used);
    }
    for (c = 0; c < p->count; ++c) {
        style = cell_style(now, r, p->cols[c], active);
        if (clear && style == PLAIN && !used[p->cols[c]])
            placed = 0;
        else {
            if (!placed)
                gotoxy(p->y + line + 1, x);
            draw_cell(r, p->cols[c], p->widths[c], style);
            placed = 1;
        }
        x += p->widths[c];
    }
    if (!clear) {
        memset(part, ' ', pad);
        part[pad] = 0;
        cputs(part);
    }
}

/* Redraw only the cells of a pane row whose highlight changed. */
static void restyle_row(const Pane *p, int line, const Selection *now, int active,
                        const Selection *old, int old_active)
{
    int c, style, r = p->rows[line], x = p->x + ROW_HEADER;
    for (c = 0; c < p->count; ++c) {
        style = cell_style(now, r, p->cols[c], active);
        if (style != cell_style(old, r, p->cols[c], old_active)) {
            gotoxy(p->y + line + 1, x);
            draw_cell(r, p->cols[c], p->widths[c], style);
        }
        x += p->widths[c];
    }
}

/* VT52 line operations extend to the bottom of the console. Delete
 * first, then insert at the opposite edge to restore the footer without
 * losing its last line. Only the unfrozen body of a full-width pane moves.
 * Return the pane index of the blank row, or -1 for a normal repaint. */
static int scroll_row(const Pane *p, int old_top)
{
    int first = view.layout.frozen_rows;
    int last = p->height - 1;
    int drop, expose;

    if (p->top == old_top + 1) {
        drop = first;
        expose = last;
    } else if (p->top == old_top - 1) {
        drop = last;
        expose = first;
    } else
        return -1;

    /* A page move clamped at the sheet boundary can also shift by
     * one line while leaving the cursor inside the retained rows. */
    if (p->rows[expose] != p->row)
        return -1;

    gotoxy(p->y + 1 + drop, 0);
    delline();
    gotoxy(p->y + 1 + expose, 0);
    insline();
    return expose;
}

/* Layout and block changes invalidate the whole grid. A single entry leaves
 * the layout alone. Navigation changes only the scrolled pane, or individual
 * highlights when its origin is stable. */
enum { NAVIGATION, ENTRY, WHOLE_GRID };

static void grid(int redraw)
{
    static Selection previous;
    static int top[2], left[2];
    Selection now;
    int i, r, repaint, spare, gutter;
    int first, end, exposed, full = redraw == WHOLE_GRID;

    /* A large clipboard may leave no room. A cache miss or allocation
     * failure only costs formatting time, never worksheet capacity. */
    if (!view.split && !display)
        display = calloc(VIEW_ROWS * CACHE_COLS, sizeof(DisplayField));
    current_selection(&now);
    if (!marking)
        now.bottom = -1;
    for (i = 0; i <= (view.split != 0); ++i) {
        Pane *p = &view.panes[i];
        repaint = full || p->top != top[i] || p->left != left[i];
        /* A whole repaint also blanks the separator between panes. */
        gutter = full && p->x + p->span < VIEW_COLS;
        if (!repaint && now.bottom < 0 && previous.bottom < 0) {
            if (previous.row != row || previous.col != col || previous.pane != now.pane) {
                if (i == previous.pane)
                    paint_cell(p, previous.row, previous.col, PLAIN);
                if (i == now.pane)
                    paint_cell(p, row, col, CURSOR_CELL);
            }
            if (redraw == ENTRY)
                paint_values(p, &now, i == now.pane);
            continue;
        }
        /* Split panes share console lines and range highlights may change
         * across many rows. Both need the ordinary painter. */
        first = 0;
        end = p->height;
        exposed = -1;
        if (repaint && !full && !view.split && p->left == left[i] &&
            now.bottom < 0 && previous.bottom < 0)
            exposed = scroll_row(p, top[i]);
        if (exposed >= 0) {
            /* view_position already uses the new origin. Clear the old
             * highlight after the shift, if that cell is still visible. */
            paint_cell(p, previous.row, previous.col, PLAIN);
            first = exposed;
            end = exposed + 1;
            spare = 0;
        } else if (repaint) {
            gotoxy(p->y, p->x);
            spare = draw_heading(p);
            if (gutter) {
                cputs(COLOR_NORMAL);
                cputs(" ");
            }
        }
        for (r = first; r < end; ++r) {
            if (repaint)
                draw_row(p, r, &now, i == now.pane, spare + gutter);
            else
                restyle_row(p, r, &now, i == now.pane, &previous, i == previous.pane);
        }
        if (redraw == ENTRY)
            paint_values(p, &now, i == now.pane);
        top[i] = p->top;
        left[i] = p->left;
    }
    previous = now;
}

static int cell_address(const char *s, int *rout, int *cout)
{
    int r, c, fixed;
    /* Commit both coordinates only after validating the whole command. */
    if (!formula_address(&s, &r, &c, &fixed) || fixed || *s)
        return 0;
    *rout = r;
    *cout = c;
    return 1;
}

static void move_cursor(int ch)
{
    Pane *p = &view.panes[view.active];
    if (ch == K_UP && row)
        row--;
    if (ch == K_DOWN && row < ROWS - 1)
        row++;
    if (ch == K_LEFT && col)
        col--;
    if (ch == K_RIGHT && col < COLS - 1)
        col++;
    if (ch == K_HOME)
        col = p->cols[0];
    if (ch == K_END)
        col = p->cols[p->count - 1];
    if (ch == K_PGUP || ch == K_PGDN) {
        view_move_page(&view, ch == K_PGUP ? -1 : 1);
        row = p->row;
    }
}

static const char ready_hint[] =
    "Arrows move   Enter edit   Ctrl-B range   Ctrl-V paste   / commands";

/* Prompts temporarily own the footer during editing and slash commands.
 * Otherwise only changed lines need terminal output. Restore the input
 * cursor after a grid or address update even when the status is unchanged. */
static void status_line(int y, const char *text, int force)
{
    static char last[3][VIEW_COLS];
    char *saved = last[y - 21];
    if (force || strcmp(saved, text)) {
        footer(y, text);
        if (strlen(text) < VIEW_COLS)
            strcpy(saved, text);
        else
            saved[0] = 0;
    } else if (y == 23)
        gotoxy(y, strlen(text));
}

static int calculable(const Cell *cell)
{
    return cell->kind == NUMBER || cell->kind == FORMULA;
}

/* Formulas read a blank and a label alike: zero to an operator, nothing
 * to a list. Replacing one with the other cannot change any result. */
static int commit_cell(Cell *cell)
{
    Cell old;
    cell_get(row, col, &old);
    if (!cell_put(row, col, cell))
        return 0;
    dirty = 1;
    changed = calloc(1, sizeof(CellSet));
    if (calculable(&old) || calculable(cell)) {
        if (changed)
            recalc_cell(row, col, changed);
        else
            recalc();
    }
    return 1;
}

static void clear_cell(void)
{
    Cell cell;
    cell_get(row, col, &cell);
    if (cell.kind != BLANK) {
        cell.kind = BLANK;
        cell.text[0] = 0;
        commit_cell(&cell);
    }
}

static const char *edit_structure(int id, const char *arg)
{
    Selection s;
    SheetEdit e;
    const char *error;
    int r = row, c = col;
    if (id == CMD_MOVE) {
        if (!cell_address(arg, &r, &c))
            return "Use /move A1 through AZ255";
        current_selection(&s);
        e.kind = EDIT_MOVE;
        e.top = s.top;
        e.left = s.left;
        e.bottom = s.bottom;
        e.right = s.right;
        e.dr = r - s.top;
        e.dc = c - s.left;
        if (!e.dr && !e.dc)
            return "Already at destination";
    } else {
        e.kind = EDIT_DELETE;
        e.dr = id == CMD_DELROW ? -1 : 0;
        e.dc = id == CMD_DELCOL ? -1 : 0;
        e.top = e.dr ? row : 0;
        e.bottom = e.dr ? row : ROWS - 1;
        e.left = e.dc ? col : 0;
        e.right = e.dc ? col : COLS - 1;
    }
    error = structural_edit(&e, &formats);
    if (error)
        return error;
    marking = 0;
    dirty = 1;
    row = r;
    col = c;
    recalc();
    return id == CMD_MOVE ? "Moved" : "Deleted";
}

static const char *apply_command(int id, char *arg)
{
    const char *error;
    switch (id) {
    case CMD_WIDTH:
    case CMD_FREEZE: {
        SheetLayout before;
        before = view.layout;
        error = view_command(&view, id, arg);
        if (memcmp(&before, &view.layout, sizeof(before)))
            dirty = 1;
        return error;
    }
    case CMD_SPLIT:
    case CMD_PANE:
    case CMD_SYNC:
        error = view_command(&view, id, arg);
        row = view.panes[view.active].row;
        col = view.panes[view.active].col;
        return error;
    case CMD_QUIT:
        return "Save first or use /quit! to discard changes";
    case CMD_HELP:
        return ready_hint;
    case CMD_CLEAR:
        clear_cell();
        break;
    case CMD_RANGE:
        marking = 1;
        anchor_r = row;
        anchor_c = col;
        break;
    case CMD_FORMAT: {
        Selection s;
        current_selection(&s);
        error = format_apply(&formats, s.top, s.left, s.bottom, s.right, arg);
        if (error)
            return error;
        marking = 0;
        dirty = 1;
        return "Formatted";
    }
    case CMD_DELROW:
    case CMD_DELCOL:
    case CMD_MOVE:
        return edit_structure(id, arg);
    case CMD_EXPORT: {
        Selection s;
        current_selection(&s);
        error = export_sheet(arg, &formats, s.top, s.left, s.bottom, marking ? s.right : -1);
        return error ? error : "Exported";
    }
    case CMD_PRINT: {
        Selection s;
        current_selection(&s);
        error = print_range(arg, filename, &view.layout, &formats,
                            s.top, s.left, s.bottom, s.right);
        return error ? error : "Report written";
    }
    case CMD_FILLDOWN:
    case CMD_FILLRIGHT: {
        Selection s;
        current_selection(&s);
        error = fill_range(s.top, s.left, s.bottom, s.right,
                           id == CMD_FILLDOWN ? FILL_DOWN : FILL_RIGHT);
        if (error)
            return error;
        marking = 0;
        dirty = 1;
        recalc();
        return "Filled";
    }
    case CMD_ROW:
    case CMD_COL:
        error = insert_axis(id == CMD_COL ? col : row, id == CMD_COL);
        if (error)
            return error;
        format_insert(&formats, id == CMD_COL ? col : row, id == CMD_COL);
        dirty = 1;
        recalc();
        break;
    case CMD_GOTO:
        if (!cell_address(arg, &row, &col))
            return "Use /goto A1 through AZ255";
        break;
    case CMD_LEFT:
        if (col)
            col--;
        break;
    case CMD_RIGHT:
        if (col < COLS - 1)
            col++;
        break;
    case CMD_UP:
        if (row)
            row--;
        break;
    case CMD_DOWN:
        if (row < ROWS - 1)
            row++;
        break;
    case CMD_LOAD:
        if (dirty)
            return "Save first, or quit and discard changes";
        error = load_sheet(arg, &view.layout, &formats);
        if (error)
            return error;
        view_loaded(&view);
        strcpy(filename, arg);
        row = col = 0;
        return "Loaded";
    case CMD_SAVE: {
        const char *ext;
        if (!*arg)
            arg = filename;
        if (strlen(arg) >= sizeof(filename) || !fs_valid_name(arg))
            return "Use /save FILE.SLK";
        /* Protect the program and overlays, including drive/user aliases. */
        ext = strchr(arg, '.');
        if (ext && (fs_same(ext + 1, "CMD") || fs_same(ext + 1, "OVR")))
            return "Use /save FILE.SLK";
        error = save_sheet(arg, &view.layout, &formats);
        if (error)
            return error;
        if (arg != filename)
            strcpy(filename, arg);
        dirty = 0;
        return "Saved";
    }
    default:
        return "Unknown command. Press / to choose.";
    }
    return "";
}

int main(int argc, char **argv)
{
    char line[128], *s;
    const char *message = "";
    int ch, redraw = WHOLE_GRID, prompts = 1, editing, id;
    char info[80], original[TEXTLEN + 2], address[ADDRESS_LEN + 1], anchor[ADDRESS_LEN + 1];
    Cell cell;
    /* Aztec shares DATA between the heap and stack. Its default 2 KiB
     * margin can be exhausted by SYLK I/O after a large clipboard copy. */
    rsvstk(8192);
    if (!cells_open()) {
        puts("SHEET requires its reserved EXTRA group");
        return 1;
    }
    view_open(&view);
    if (argc > 1) {
        if (strlen(argv[1]) >= sizeof(filename) || !fs_valid_name(argv[1])) {
            puts("Use a CP/M 8.3 worksheet name");
            return 1;
        }
        overlay_init(argv[1]);
        strcpy(filename, argv[1]);
        message = load_sheet(filename, &view.layout, &formats);
        if (message) {
            puts(message);
            return 1;
        }
        view_loaded(&view);
    }
    keys_open();
    clrscr();
    for (;;) {
        view_select(&view, row, col);
        grid(redraw);
        free(changed);
        changed = NULL;
        prompts = prompts || redraw;
        cell_get(row, col, &cell);
        formula_write_address(address, row, col, 0);
        sprintf(info, "%s  %s%s", address, cell.kind == FORMULA ? "=" : "", cell.text);
        status_line(21, info, prompts);
        status_line(22, message && *message ? message : ready_hint, prompts);
        if (marking) {
            formula_write_address(anchor, anchor_r, anchor_c, 0);
            sprintf(info, "Range %s:%s   Ctrl-C copy   Ctrl-X cut   Esc cancel", anchor, address);
            status_line(23, info, prompts);
        } else
            status_line(23, "Ready", prompts);
        redraw = NAVIGATION;
        prompts = 0;
        ch = read_key();
        message = "";
        if (ch == K_IGNORE)
            continue;
        if (ch == K_CTRL_B || (ch == K_ESCAPE && marking)) {
            marking = !marking;
            anchor_r = row;
            anchor_c = col;
            continue;
        }
        if (ch >= K_UP && ch <= K_PGDN) {
            move_cursor(ch);
            continue;
        }
        if (ch != '/')
            release_display();
        /* Clipboard commands consume the marked rectangle before ordinary
         * typing cancels it. A failed operation leaves the mark available. */
        if (ch == K_CTRL_C || ch == K_CTRL_X || ch == K_CTRL_V) {
            if (ch == K_CTRL_V)
                message = clip_paste(row, col);
            else {
                Selection s;
                current_selection(&s);
                message = clip_take(s.top, s.left, s.bottom, s.right, ch == K_CTRL_X);
            }
            if (!message) {
                if (ch != K_CTRL_C) {
                    dirty = 1;
                    recalc();
                }
                message = ch == K_CTRL_C ? "Copied" : ch == K_CTRL_X ? "Cut" : "Pasted";
                marking = 0;
                redraw = ch != K_CTRL_C ? WHOLE_GRID : NAVIGATION;
            }
            continue;
        }
        if (ch != '/')
            marking = 0;
        if (ch == K_BACKSPACE || ch == K_DELETE) {
            clear_cell();
            redraw = ENTRY;
            continue;
        }
        editing = (ch == K_ENTER);
        if (ch == '/') {
            prompts = 1;
            id = command(line, filename, dirty);
            if (id == CMD_DISCARD || (id == CMD_QUIT && !dirty))
                break;
            /* Go to can set the opposite corner of a large selection.
             * Fill needs both corners and retains them on a failed check. */
            if (id != CMD_GOTO && id != CMD_MOVE && id != CMD_FORMAT && id != CMD_PRINT &&
                id != CMD_EXPORT && id != CMD_FILLDOWN && id != CMD_FILLRIGHT)
                marking = 0;
            if (id != CMD_CANCEL) {
                if (id != CMD_GOTO && id != CMD_LEFT && id != CMD_RIGHT &&
                    id != CMD_UP && id != CMD_DOWN)
                    release_display();
                message = apply_command(id, line);
                if (id == CMD_CLEAR)
                    redraw = ENTRY;
                else if (id == CMD_LOAD || id == CMD_ROW || id == CMD_COL ||
                         id == CMD_WIDTH || id == CMD_FREEZE || id == CMD_DELROW ||
                         id == CMD_DELCOL || id == CMD_MOVE || id == CMD_SPLIT ||
                         id == CMD_FORMAT || id == CMD_FILLDOWN || id == CMD_FILLRIGHT)
                    redraw = WHOLE_GRID;
            }
            continue;
        } else {
            /* Reconstruct the entry prefix from the stored kind. In
             * particular a label containing digits must survive Enter/Edit
             * as a label. All edits stay in line until the editor accepts. */
            if (editing) {
                strcpy(line, cell.kind == FORMULA ? "=" : cell.kind == LABEL ? "'" : "");
                strcat(line, cell.text);
            } else if (ch >= 32 && ch < 256 && ch != K_DEL_BYTE) {
                line[0] = ch;
                line[1] = 0;
            } else
                continue;
            strcpy(original, line);
            prompts = 1;
            footer(22, "EDIT   Left/Right move   Enter accept   Esc cancel");
            if (!edit(line, TEXTLEN + 1, "Edit: "))
                continue;
            if (editing && !strcmp(original, line))
                continue;
        }
        memset(&cell, 0, sizeof(cell));
        {
            s = line;
            if (!*s)
                cell.kind = BLANK;
            else if (*s == '=') {
                cell.kind = FORMULA;
                s++;
            } else if (*s == '\'') {
                cell.kind = LABEL;
                s++;
            } else
                cell.kind = number(s, &cell.value) ? NUMBER : LABEL;
            if (strlen(s) > TEXTLEN) {
                message = "Cell entry exceeds 70 characters";
                continue;
            }
            strcpy(cell.text, s);
        }
        cell.state = READY;
        if (commit_cell(&cell))
            redraw = ENTRY;
        else
            message = "Worksheet full";
    }
    release_display();
    clip_close();
    keys_close();
    cputs("\r\n");
    return 0;
}
