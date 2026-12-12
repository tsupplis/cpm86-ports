/*
 * This source herein may be modified and/or distributed by anybody who
 * so desires, with the following restrictions:
 *    1.)  No portion of this notice shall be removed.
 *    2.)  Credit shall not be taken for the creation of this source.
 *    3.)  This code is not to be traded, sold, or used for personal
 *         gain or profit.
 */
#ifdef CURSES

/* The following is a curses emulation package suitable for the rogue program
 * in which it is included.  No other suitability is claimed or suspected.
 * Only those routines currently needed by this rogue program are included.
 * This is being provided for those systems that don't have a suitable
 * curses package and want to run this rogue program.
 *
 * Compile the entire program with -DCURSES to incorporate this package.
 *
 * The following is NOT supported:
 *   "%D", "%B", "%n", or "%>" inside a cursor motion (cm) termcap string.
 *   Terminals in which the cursor motion addresses the row differently from
 *       the column, as in ":cm=\E%2,%3" or ":cm=\EY%+x;%+y"
 *   Termcap database stored in the TERMCAP environ variable as returned
 *       from md_getenv().  Only the termcap file name can be stored there.
 *       See the comments for md_getenv() in machdep.c.
 *   Terminals without non-destructive backspace.  Backspace (^H) is used
 *       for cursor motion regardless of any termcap entries.
 *   The ":tc=" termcap entry is ignored.
 *
 * Suggestions:
 *   Use line-feed as your termcap "do" entry: ":do=^J", ":do=\012" or
 *      ":do=\n"  This will help cursor motion optimization.  If line-feed
 *      won't work, then a short escape sequence will do.
 */
#include <string.h>
#include "rogue.h"

#define BS 010
#define LF 012
#define CR 015
#define ESC '\033'
#define TAB '\011'

#define ST_MASK 0x80

char terminal[DROWS][DCOLS];
char buffer[DROWS][DCOLS];
/* Store style with each cell: cursor-motion replay and full redraws must
 * reproduce the same colors, including neutral text over dungeon cells. */
static unsigned char terminal_color[DROWS][DCOLS];
static unsigned char buffer_color[DROWS][DCOLS];
static int text_output;
char text_only;
boolean tile_display;
#define MAP_CELL 0x10
static int term_color = -1;

/* PC palette numbers, also used by the CP/M-86 VT52 extension. */
#define NORMAL_COLOR 7

static int glyph_color(int row, int ch)
{
    ch &= 0x7f;
    if (text_output || row < MIN_ROW || row >= DROWS-1) return NORMAL_COLOR;
    if (ch == rogue.fchar) return 11;           /* bright cyan hero */
    if (ch >= 'A' && ch <= 'Z') return 12;      /* bright red creature */
    if (ch == '.') return 1;                   /* dark blue floor */
    if (ch == '-' || ch == '|' || ch == '+') return 14;
    if (ch && strchr("?!*:/])=,", ch)) return 10; /* bright green objects */
    return NORMAL_COLOR;
}

char cm_esc[16];
char cm_sep[16];
char cm_end[16];
boolean cm_reverse = 0;
boolean cm_two = 0;
boolean cm_three = 0;
boolean cm_char = 0;
short cm_inc = 0;

boolean screen_dirty;
boolean lines_dirty[DROWS];
boolean buf_stand_out = 0;
boolean term_stand_out = 0;

int LINES = DROWS;
int COLS = DCOLS;
WINDOW scr_buf;
WINDOW *curscr = &scr_buf;

char *CL = (char *) 0;
char *CM = (char *) 0;
char *UC = (char *) 0;	/* UP */
char *DO = (char *) 0;
char *VS = "";
char *VE = "";
char *TI = "";
char *TE = "";
char *SO = "";
char *SE = "";

short cur_row;
short cur_col;

/* A complete ANSI style avoids losing color when reverse video is reset.
 * VT52 uses the same save-cursor/color/restore-cursor sequence as conio.c. */
static void put_style(int color, int reverse)
{
#ifdef VT52
    static char sequence[7] = {ESC, 'j', ESC, 'b', 0, ESC, 'k'};
#else
#ifdef ANSI
    static int ansi_colors[8] = {30, 34, 32, 36, 31, 35, 33, 37};
#endif
#endif
    if (color == term_color && reverse == term_stand_out) return;
#ifdef VT52
    if (reverse != term_stand_out || term_color < 0)
        printf("%s", reverse ? SO : SE);
    if (color != term_color) {
        /* Bright green is byte 10: printf/fputs would translate it to CR/LF. */
        sequence[4] = color;
        fwrite(sequence, 1, sizeof(sequence), stdout);
    }
#else
#ifdef ANSI
    printf("\033[0;%d;%d%sm", color >= 8 ? 1 : 0,
           ansi_colors[color & 7], reverse ? ";7" : "");
#else
    if (reverse != term_stand_out) printf("%s", reverse ? SO : SE);
#endif
#endif
    term_color = color;
    term_stand_out = reverse;
}

#if !defined(ANSI) && !defined(VT52)
#define BUFLEN 256

static boolean
tc_tname(fp, term, buf)
        FILE *fp;
        char *term;
        char *buf;
{
	int i, j;
	boolean found = 0;
	char *fg;

	while (!found) {
		i = 0;
		fg = fgets(buf, BUFLEN, fp);
		if (fg != NULL) {
			if ((buf[0] != '#') && (buf[0] != ' ') && (buf[0] != TAB) &&
					(buf[0] != CR) && (buf[0] != LF))
                        {
				while (buf[i] && (!found)) {
					j = 0;
					while (buf[i] == term[j]) {
						i++;
						j++;
					}
					if ((!term[j]) && ((buf[i] == '|') || (buf[i] == ':'))) {
						found = 1;
					} else {
						while (buf[i] && (buf[i] != '|') && (buf[i] != ':')) {
							i++;
						}
						if (buf[i]) {
							i++;
						}
					}
				}
			}
		} else {
			break;
		}
	}
	return(found);
}

static void
tc_gets(ibuf, tcstr)
        char *ibuf;
        char **tcstr;
{
	int i, j, k, n;
	char obuf[BUFLEN];

	i = 4;
	j = 0;

	while (ibuf[i] && is_digit(ibuf[i])) {
		i++;
	}

	while (ibuf[i] && (ibuf[i] != ':')) {
		if (ibuf[i] == '\\') {
			i++;
			switch(ibuf[i]) {
			case 'E':
				obuf[j] = ESC;
				i++;
				break;
			case 'n':
				obuf[j] = LF;
				i++;
				break;
			case 'r':
				obuf[j] = CR;
				i++;
				break;
			case 'b':
				obuf[j] = BS;
				i++;
				break;
			case 't':
				obuf[j] = TAB;
				i++;
				break;
			case '0':
			case '1':
			case '2':
			case '3':
			case '4':
			case '5':
			case '6':
			case '7':
			case '8':
			case '9':
				n = 0;
				k = 0;
				while (k < 3 && ibuf[i] && is_digit(ibuf[i])) {
					n = (8 * n) + (ibuf[i] - '0');
					i++;
					k++;
				}
				obuf[j] = (char) n;
				break;
			default:
				obuf[j] = ibuf[i];
				i++;
			}
		} else if (ibuf[i] == '^') {
			obuf[j] = ibuf[i+1] - 64;
			i += 2;
		} else {
			obuf[j] = ibuf[i++];
		}
		j++;
	}
	obuf[j] = 0;
	if (!(*tcstr = md_malloc(j + 1))) {
		clean_up("cannot alloc() memory");
	}
	(void) strcpy(*tcstr, obuf);
}

static void
tc_gnum(ibuf, n)
        char *ibuf;
        int *n;
{
	int i, r = 0;

	i = 4;

	while (is_digit(ibuf[i])) {
		r = (r * 10) + (ibuf[i] - '0');
		i++;
	}
	*n = r;
}

static void
tc_cmget()
{
	int i = 0, j = 0, rc_spec = 0;

	while (CM[i] && (CM[i] != '%') && (j < 15)) {
		cm_esc[j++] = CM[i++];
	}
	cm_esc[j] = 0;

	while (CM[i] && (rc_spec < 2)) {
		if (CM[i] == '%') {
			i++;
			switch(CM[i]) {
			case 'd':
				rc_spec++;
				break;
			case 'i':
				cm_inc = 1;
				break;
			case '2':
				cm_two = 1;
				rc_spec++;
				break;
			case '3':
				cm_three = 1;
				rc_spec++;
				break;
			case '.':
				cm_char = 1;
				rc_spec++;
				break;
			case 'r':
				cm_reverse = 1;
				break;
			case '+':
				i++;
				cm_inc = CM[i];
				cm_char = 1;
				rc_spec++;
				break;
			}
			i++;
		} else {
			j = 0;
			while (CM[i] && (CM[i] != '%')) {
				cm_sep[j++] = CM[i++];
			}
			cm_sep[j] = 0;
		}
	}

	j = 0;
	if (rc_spec == 2) {
		while (CM[i] && (j < 15)) {
			cm_end[j++] = CM[i++];
		}
	}
	cm_end[j] = 0;
}

static void
tc_gtdata(fp, buf)
        FILE *fp;
        char *buf;
{
	int i;
	boolean first = 1;

	do {
		if (!first) {
			if ((buf[0] != TAB) && (buf[0] != ' ')) {
				break;
			}
		}
		first = 0;
		i = 0;
		while (buf[i]) {
			while (buf[i] && (buf[i] != ':')) {
				i++;
			}
			if (buf[i] == ':') {
				if (!strncmp(buf + i, ":cl=", 4)) {
					tc_gets(buf + i, &CL);
				} else if (!strncmp(buf + i, ":cm=", 4)) {
					tc_gets(buf + i, &CM);
				} else if (!strncmp(buf + i, ":up=", 4)) {
					tc_gets(buf + i, &UC);
				} else if (!strncmp(buf + i, ":do=", 4)) {
					tc_gets(buf + i, &DO);
				} else if (!strncmp(buf + i, ":vs=", 4)) {
					tc_gets(buf + i, &VS);
				} else if (!strncmp(buf + i, ":ve=", 4)) {
					tc_gets(buf + i, &VE);
				} else if (!strncmp(buf + i, ":ti=", 4)) {
					tc_gets(buf + i, &TI);
				} else if (!strncmp(buf + i, ":te=", 4)) {
					tc_gets(buf + i, &TE);
				} else if (!strncmp(buf + i, ":so=", 4)) {
					tc_gets(buf + i, &SO);
				} else if (!strncmp(buf + i, ":se=", 4)) {
					tc_gets(buf + i, &SE);
				} else if (!strncmp(buf + i, ":li#", 4)) {
					tc_gnum(buf + i, &LINES);
				} else if (!strncmp(buf + i, ":co#", 4)) {
					tc_gnum(buf + i, &COLS);
				}
				i++;
			}
		}
	} while (fgets(buf, BUFLEN, fp) != NULL);

	if ((!CM) || (!CL)) {
		clean_up("Terminal and termcap must have cm and cl");
	}
	tc_cmget();
}
#endif /* !ANSI && !VT52 */

static void
get_term_info()
{
#ifdef VT52
        /* VT52 display (CP/M-86 console): cursor address is ESC Y row col,
         * both biased by 32.
         */
        LINES = DROWS;
        COLS  = DCOLS;

        CL = "\033E";		/* clear screen and home */
        UC = "\033A";		/* cursor up */
        DO = "\033B";		/* cursor down */
        SO = "\033p";		/* reverse video on */
        SE = "\033q";		/* reverse video off */
        TI = "\033w";		/* no wrap at end of line */
        TE = "\033v";		/* wrap at end of line */

        cm_inc = 32;
        cm_char = 1;
        strcpy (cm_esc, "\033Y");
        strcpy (cm_sep, "");
        strcpy (cm_end, "");
#else
#ifdef ANSI
        /* Generic ANSI display. */
        LINES = DROWS;
        COLS  = DCOLS;

        CL = "\33[H\33[2J";
        UC = "\33[A";
        DO = "\33[B";
        SO = "\33[7m";
        SE = "\33[m";

        cm_inc = 1;
        strcpy (cm_esc, "\33[");
        strcpy (cm_sep, ";");
        strcpy (cm_end, "H");
#else
	FILE *fp;
	char *term, *tcf;
	char buf[BUFLEN];
        char *tc_file = "/etc/termcap";

        tcf = md_getenv("TERMCAP");
	if (tcf) {
		if (strlen(tcf) > 40) {
			clean_up("TERMCAP file name too long");
		}
		tc_file = tcf;
	}

	term = md_getenv("TERM");
	if (! term) {
		clean_up("Cannot find TERM variable in environ");
	}
	fp = fopen(tc_file, "r");
	if (! fp) {
		sprintf(buf, "Cannot open TERMCAP file: %s", tc_file);
		clean_up(buf);
	}

	if (! tc_tname(fp, term, buf)) {
		sprintf(buf, "Cannot find TERM type: %s in TERMCAP file: %s", term,
			tc_file);
		clean_up(buf);
	}
	tc_gtdata(fp, buf);
	fclose(fp);
#endif
#endif /* VT52 */
}

void
initscr()
{
	tile_display = !text_only && open_tiles();
	get_term_info();
    term_color = -1;
	clear();
	if (!tile_display) {
		printf("%s%s", TI, VS);
	}
}

void
endwin()
{
	if (tile_display) {
		close_tiles();
		tile_display = 0;
		md_cbreak_no_echo_nonl(0);
		return;
	}
    term_color = -1;
    put_style(NORMAL_COLOR, 0);
	printf("%s%s", TE, VE);
    fflush(stdout);
	md_cbreak_no_echo_nonl(0);
}

void
move(row, col)
        int row, col;
{
	curscr->_cury = row;
	curscr->_curx = col;
	screen_dirty = 1;
}

void
mvaddstr(row, col, str)
        int row, col;
        char *str;
{
	move(row, col);
	addstr(str);
}

void
addstr(str)
        char *str;
{
    text_output = 1;
	while (*str) {
		addch((int) *str++);
	}
    text_output = 0;
}

void
addch(ch)
        register int ch;
{
	int row, col;

	row = curscr->_cury;
	col = curscr->_curx++;

	if (buf_stand_out) {
		ch |= ST_MASK;
	}
	buffer[row][col] = (char) ch;
	buffer_color[row][col] = glyph_color(row, ch);
	if (tile_display && !text_output && row >= MIN_ROW && row < DROWS-1) {
		buffer_color[row][col] |= MAP_CELL;
	}
	lines_dirty[row] = 1;
	screen_dirty = 1;
}

void
mvaddch(row, col, ch)
        int row, col, ch;
{
	move(row, col);
	addch(ch);
}

static void
put_st_char(int ch, int color)
{
    put_style(color, (ch & ST_MASK) != 0);
    putchar(ch & 0x7f);
}

static void
put_cursor(row, col)
        register int row, col;
{
	register int i, rdif, cdif;
	int ch, t;

	rdif = (row > cur_row) ? row - cur_row : cur_row - row;
	cdif = (col > cur_col) ? col - cur_col : cur_col - col;

	if (((row > cur_row) && DO) || ((cur_row > row) && UC)) {
		if ((rdif < 4) && (cdif < 4)) {
			for (i = 0; i < rdif; i++) {
				printf("%s", ((row < cur_row) ? UC : DO));
			}
			cur_row = row;
			if (col == cur_col) {
				return;
			}
		}
	}
	if (row == cur_row) {
		if (cdif <= 6) {
		for (i = 0; i < cdif; i++) {
				ch = (col < cur_col) ? BS :
						terminal[row][cur_col + i];
                if (col < cur_col) putchar(BS);
                else put_st_char(ch, terminal_color[row][cur_col + i]);
			}
			cur_row = row;
			cur_col = col;
			return;
		}
	}
	cur_row = row;
	cur_col = col;

	row += cm_inc;
	col += cm_inc;

	if (cm_reverse) {
		t = row;
		row = col;
		col = t;
	}
	if (cm_two) {
		printf("%s%02d%s%02d%s", cm_esc, row, cm_sep, col, cm_end);
	} else if (cm_three) {
		printf("%s%03d%s%03d%s", cm_esc, row, cm_sep, col, cm_end);
	} else if (cm_char) {
		printf("%s%c%s%c%s", cm_esc, row, cm_sep, col, cm_end);
	} else {
		printf("%s%d%s%d%s", cm_esc, row, cm_sep, col, cm_end);
	}
}

static void
put_char_at(row, col, ch)
        register int row, col, ch;
{
	if (tile_display) {
		int style = buffer_color[row][col];

		draw_cell(row, col, ch, style & 15, style & MAP_CELL);
	} else {
		put_cursor(row, col);
		put_st_char(ch, buffer_color[row][col]);
		cur_col++;
	}
	terminal[row][col] = (char) ch;
	terminal_color[row][col] = buffer_color[row][col];
}

void
refresh()
{
	register int i, j, line;
	int old_row, old_col, first_row;

	if (screen_dirty) {

		old_row = curscr->_cury;
		old_col = curscr->_curx;
		first_row = cur_row;

		for (i = 0; i < DROWS; i++) {
			line = (first_row + i) % DROWS;
			if (lines_dirty[line]) {
				for (j = 0; j < DCOLS; j++) {
					if (buffer[line][j] != terminal[line][j] ||
                        buffer_color[line][j] != terminal_color[line][j]) {
						put_char_at(line, j, buffer[line][j]);
					}
				}
				lines_dirty[line] = 0;
			}
		}
		if (!tile_display) {
			put_cursor(old_row, old_col);
			put_style(NORMAL_COLOR, 0);
			fflush(stdout);
		}
		screen_dirty = 0;
	}
}

void
wrefresh(scr)
        WINDOW *scr;
{
	int i, col;

	if (tile_display) {
		clear_tiles();
		memset(terminal, ' ', sizeof(terminal));
		memset(terminal_color, NORMAL_COLOR, sizeof(terminal_color));
		memset(lines_dirty, 1, sizeof(lines_dirty));
		screen_dirty = 1;
		refresh();
		return;
	}
    put_style(NORMAL_COLOR, 0);
	printf("%s", CL);
	cur_row = cur_col = 0;
    /* Cursor motion can replay cells even during a full redraw. */
    memcpy(terminal, buffer, sizeof(terminal));
    memcpy(terminal_color, buffer_color, sizeof(terminal_color));

	for (i = 0; i < DROWS; i++) {
		col = 0;
		while (col < DCOLS) {
			while ((col < DCOLS) && (buffer[i][col] == ' ')) {
				col++;
			}
			if (col < DCOLS) {
				put_cursor(i, col);
			}
			while ((col < DCOLS) && (buffer[i][col] != ' ')) {
				put_st_char((int) buffer[i][col], buffer_color[i][col]);
				cur_col++;
				col++;
			}
		}
	}
    memset(lines_dirty, 0, sizeof(lines_dirty));
    screen_dirty = 0;
	put_cursor(curscr->_cury, curscr->_curx);
    put_style(NORMAL_COLOR, 0);
	fflush(stdout);
	scr = scr;		/* make lint happy */
}

int
mvinch(row, col)
        int row, col;
{
	move(row, col);
	return((int) buffer[row][col]);
}

static void
clear_buffers()
{
	register int i, j;

	screen_dirty = 0;

	for (i = 0; i < DROWS; i++) {
		lines_dirty[i] = 0;
		for (j = 0; j < DCOLS; j++) {
			terminal[i][j] = ' ';
			buffer[i][j] = ' ';
            terminal_color[i][j] = buffer_color[i][j] = NORMAL_COLOR;
		}
	}
}

void
clear()
{
	if (tile_display) {
		clear_tiles();
	} else {
		put_style(NORMAL_COLOR, 0);
		printf("%s", CL);
		fflush(stdout);
	}
	cur_row = cur_col = 0;
	move(0, 0);
	clear_buffers();
}

void
clrtoeol()
{
	int row, col;

	row = curscr->_cury;

	for (col = curscr->_curx; col < DCOLS; col++) {
		buffer[row][col] = ' ';
        buffer_color[row][col] = NORMAL_COLOR;
	}
	lines_dirty[row] = 1;
    screen_dirty = 1;
}

void
standout()
{
	buf_stand_out = 1;
}

void
standend()
{
	buf_stand_out = 0;
}

void
crmode()
{
	md_cbreak_no_echo_nonl(1);
}

void
noecho()
{
	/* crmode() takes care of this */
}

void
nonl()
{
	/* crmode() takes care of this */
}

void
tstp()
{
	if (tile_display) {
		return;		/* CP/M has no suspend/resume. */
	}
	endwin();
	md_tstp();

	start_window();
	printf("%s%s", TI, VS);
	wrefresh(curscr);
	md_slurp();
}

#endif /* CURSES */
