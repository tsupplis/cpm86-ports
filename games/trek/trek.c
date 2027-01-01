/*
 * trek.c  -  C port of STARTREK.BAS
 *
 * Build:  aztec43_acc -target=cpm86 -squeeze -o trek.cmd trek.c -lm
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include "trek.h"
#if defined(__CPM86__)
#include "trkview.h"
static int graphics;
#else
#define graphics 0
#define view_say(text) ((void)0)
#define view_input(prompt, line, size) 0
#define view_track(row, col) ((void)0)
#endif

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */
#define G               SIDE    /* grid size (quadrants and sectors)  */
#define KLINGON_SHIELDS 400     /* initial klingon shield strength     */

/* by sector map code, less one */
static char glyphs[] = ".\xE8\xD8\x7F*";   /* glyphs[code-1] */

static char *subsystem[6] = {
    "Warp engines",
    "Short range sensors",
    "Long range sensors",
    "Phasers",
    "Photon torpedoes",
    "Galactic records"
};

/* ------------------------------------------------------------------ */
/* Game context                                                        */
/* ------------------------------------------------------------------ */
typedef struct {
    double  damage[6];                      /* subsystem damage timers        */
    double  klingon_row[G];                 /* klingon positions (row)        */
    double  klingon_col[G];                 /* klingon positions (col)        */
    double  klingon_shields[G];             /* klingon shield levels          */
    int     sector[G][G];                   /* current sector map             */
    int     quadrant[G][G];                 /* galaxy quadrant data K*100+B*10+stars */
    int     galaxy_record[G][G];            /* known galaxy map (-1=unknown)  */
    double  stardate;                       /* current stardate               */
    double  stardate_start;                 /* mission start stardate         */
    double  stardate_end;                   /* mission deadline               */
    double  energy;                         /* enterprise energy              */
    double  energy_max;                     /* max / docked-restore energy    */
    double  torps;                          /* photon torpedoes remaining     */
    double  torps_max;                      /* max / docked-restore torpedoes */
    int     quad_row;                       /* current quadrant row (0-7)     */
    int     quad_col;                       /* current quadrant col (0-7)     */
    int     ent_row;                        /* enterprise sector row (0-7)    */
    int     ent_col;                        /* enterprise sector col (0-7)    */
    int     klingons;                       /* klingons in current quadrant   */
    int     bases;                          /* starbases in current quadrant  */
    int     stars;                          /* stars in current quadrant      */
    int     total_klingons;                 /* galaxy-wide klingon count      */
    int     total_bases;                    /* galaxy-wide starbase count     */
    int     initial_klingons;              /* klingons at mission start      */
    char    condition[16];                  /* GREEN/YELLOW/RED/DOCKED        */
} game_context_t;


/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static double rnd()
{
    return rand() / 32768.0;
}

/* A message, on whichever screen is in use. */
static void say(char *format, ...)
{
    char text[200];
    va_list args;

    va_start(args, format);
    vsprintf(text, format, args);
    va_end(args);
    if (graphics) view_say(text);
    else fputs(text, stdout);
}

/* A line from the player; 0 at the end of input. The terminal skips empty
 * lines unless blank_ok. */
static int ask_line(char *prompt, char *buf, int size, int blank_ok)
{
    do {
        if (graphics) {
            if (!view_input(prompt, buf, size)) return 0;
        } else {
            if (prompt) say("%s", prompt);
            prompt = 0;
            if (!fgets(buf, size, stdin)) return 0;
        }
    } while (!blank_ok && (buf[0] == '\n' || buf[0] == '\r' || !buf[0]));
    return 1;
}

/* A number from the player; 0 if there is none. */
static int ask_number(char *prompt, double *value)
{
    char buf[16];

    if (!graphics) {
        say("%s", prompt);
        return scanf("%lf", value) == 1;
    }
    return view_input(prompt, buf, sizeof(buf)) && sscanf(buf, "%lf", value) == 1;
}

/* distance from klingon i to enterprise */
static double kdist(game_context_t *g,int i)
{
    double dr = g->klingon_row[i] - g->ent_row;
    double dc = g->klingon_col[i] - g->ent_col;
    return sqrt(dr*dr + dc*dc);
}

/* random sector coords 0-7 */
static void rxy(game_context_t *g,int *x, int *y)
{
    *x = (int)(rnd() * G);
    *y = (int)(rnd() * G);
}

/* random empty sector */
static void exy(game_context_t *g,int *x, int *y)
{
    do { rxy(g, x, y); } while (g->sector[*x][*y] != EMPTY);
}

/* ------------------------------------------------------------------ */
/* Klingon attack                                                      */
/* ------------------------------------------------------------------ */
static void kattack(game_context_t *g)
{
    int i;
    double h, d;
    if (g->klingons < 1) return;
    if (strcmp(g->condition, "DOCKED") == 0) {
        say("Starbase protects Enterprise\n");
        return;
    }
    for (i = 0; i < G; i++) {
        if (g->klingon_shields[i] <= 0) continue;
        h = g->klingon_shields[i] * 0.4 * rnd();
        g->klingon_shields[i] -= h;
        d = kdist(g, i);
        if (d < 0.5) d = 0.5;
        h = h / pow(d, 0.4);
        g->energy -= h;
        say("%.0f unit hit on Enterprise from sector %.0f-%.0f  (%.0f left)\n",
               h, g->klingon_row[i]+1.0, g->klingon_col[i]+1.0, g->energy);
    }
}

/* ------------------------------------------------------------------ */
/* Condition                                                           */
/* ------------------------------------------------------------------ */
static void chkcond(game_context_t *g)
{
    int i, j;
    for (i = g->ent_row-1; i <= g->ent_row+1; i++) {
        for (j = g->ent_col-1; j <= g->ent_col+1; j++) {
            if (i < 0 || i >= G || j < 0 || j >= G) continue;
            if (g->sector[i][j] == BASE) {
                strcpy(g->condition, "DOCKED");
                g->energy = g->energy_max;
                g->torps  = g->torps_max;
                for (j = 0; j < 6; j++) g->damage[j] = 0;
                return;
            }
        }
    }
    if (g->klingons > 0)              { strcpy(g->condition, "RED");    return; }
    if (g->energy < g->energy_max*0.1) { strcpy(g->condition, "YELLOW"); return; }
    strcpy(g->condition, "GREEN");
}

/* ------------------------------------------------------------------ */
/* Short-range display                                                 */
/* ------------------------------------------------------------------ */
static void srs(game_context_t *g)
{
    int i, j;
    #if defined(__CPM86__)
            say("%cE",27);
    #endif 
    for (i = 0; i < G; i++) {
        for (j = 0; j < G; j++) {
            if(g->sector[i][j]-1) {
            #if defined(__CPM86__)
                    say("%cb%c",27,12);
            #endif  
            } else {
            #if defined(__CPM86__)
                    say("%cb%c",27,2);
            #endif  
            }
            say("%c ", glyphs[g->sector[i][j]-1]);
        }
        #if defined(__CPM86__)
                say("%cb%c",27,3);
        #endif
        say("  ");
        switch (i) {
        case 0: say("Years             : %.0f",   g->stardate_end - g->stardate); break;
        case 1: say("Stardate          : %.0f",   g->stardate); break;
        case 2: say("Condition         : %s",    g->condition); break;
        case 3: say("Quadrant          : %d-%d",  g->quad_row+1, g->quad_col+1); break;
        case 4: say("Sector            : %d-%d",  g->ent_row+1,  g->ent_col+1); break;
        case 5: say("Energy            : %.0f", g->energy); break;
        case 6: say("Photon torpedoes  : %.0f", g->torps); break;
        case 7: say("Klingons left     : %d",g->total_klingons); break;
        }
        say("\n");
        #if defined(__CPM86__)
                say("%cu",27);
        #endif
    }
    g->galaxy_record[g->quad_row][g->quad_col] = g->quadrant[g->quad_row][g->quad_col];
}

#if defined(__CPM86__)
/* The same facts on the graphics screen. The gauges stay when the short
 * range sensors are out; the sector does not. */
static void show(game_context_t *g)
{
    static struct scene s;
    int i, j;

    s.blind = g->damage[1] > 0;
    if (!s.blind)
        g->galaxy_record[g->quad_row][g->quad_col] = g->quadrant[g->quad_row][g->quad_col];
    for (i = 0; i < G; i++)
        for (j = 0; j < G; j++) {
            s.sector[i][j] = g->sector[i][j];
            s.record[i][j] = g->galaxy_record[i][j];
        }
    s.no_records = g->damage[5] > 0;
    s.quad_row = g->quad_row; s.quad_col = g->quad_col;
    s.ent_row = g->ent_row;   s.ent_col = g->ent_col;
    s.years = (int)(g->stardate_end - g->stardate);
    s.stardate = (int)g->stardate;
    s.energy = (int)g->energy;
    s.energy_max = (int)g->energy_max;
    s.torpedoes = (int)g->torps;
    s.klingons = g->total_klingons;
    s.condition = g->condition;
    view_scene(&s);
}
#else
#define show(g) ((void)0)
#endif

/* ------------------------------------------------------------------ */
/* Enter quadrant (lines 330-410)                                      */
/* ------------------------------------------------------------------ */
static void enter_quad(game_context_t *g)
{
    int i, n, sx, sy;

    if (g->quad_row < 0 || g->quad_row >= G || g->quad_col < 0 || g->quad_col >= G) {
        g->quad_row = (int)(rnd()*G); g->quad_col = (int)(rnd()*G);
    }

    /* decode quadrant: klingons*100 + bases*10 + stars */
    n         = g->quadrant[g->quad_row][g->quad_col];
    g->klingons = n / 100;
    g->bases    = (n / 10) % 10;
    g->stars    = n % 10;

    /* clear sector map */
    for (i = 0; i < G; i++) {
        int j; for (j = 0; j < G; j++) g->sector[i][j] = EMPTY;
    }

    /* place enterprise */
    rxy(g, &sx, &sy);
    g->ent_row = sx; g->ent_col = sy;
    g->sector[g->ent_row][g->ent_col] = ENT;

    /* place klingons */
    for (i = 0; i < G; i++) {
        g->klingon_shields[i] = 0;
        g->klingon_row[i] = 8; g->klingon_col[i] = 8;
        if (i < g->klingons) {
            exy(g, &sx, &sy);
            g->sector[sx][sy] = KLING;
            g->klingon_shields[i] = KLINGON_SHIELDS;
            g->klingon_row[i] = sx; g->klingon_col[i] = sy;
        }
    }

    /* place starbase */
    if (g->bases > 0) { exy(g, &sx, &sy); g->sector[sx][sy] = BASE; }

    /* place stars */
    for (i = 0; i < g->stars; i++) { exy(g, &sx, &sy); g->sector[sx][sy] = STAR; }

    chkcond(g);
    if (strcmp(g->condition, "DOCKED") != 0) kattack(g);
}

/* ------------------------------------------------------------------ */
/* Galaxy initialisation                                              */
/* ------------------------------------------------------------------ */
static void init_game(game_context_t *g)
{
    int i, j, k, b, stars;
    double n;

    memset(g->damage, 0, sizeof(g->damage));
    for (i = 0; i < G; i++)
        for (j = 0; j < G; j++) g->galaxy_record[i][j] = -1;

    g->stardate_start = 3421; g->stardate = g->stardate_start;
    g->energy_max = 4000;     g->energy   = g->energy_max;
    g->torps_max  = 10;       g->torps    = g->torps_max;
    g->total_klingons = 0;    g->total_bases = 0;
    g->stardate_end = 3451;

    /* lines 250-260: build galaxy
       In MBASIC boolean TRUE=-1, FALSE=0.
       Line 250: K=(N<Y1)-Y = (-1 or 0) - 1, so k in [-2,-1]
       Line 230: adds up to 6 more MBASIC booleans (-1 each), so k in [-8,0]
       total_klingons = total_klingons - k  with k<=0  => grows positively.
       total_bases    = total_bases - b     with b in {0,1} => goes negative, flip needed.
       quadrant stored as (-k)*100 + b*10 + stars, all positive. */
    for (i = 0; i < G; i++) {
        for (j = 0; j < G; j++) {
            k = 0;
            n = rnd();
            if (n < 0.2075) {
                n = n * 64.0;
                k = (n < 6.28 ? -1 : 0) - 1;
                if (n < 3.28) k--;
                if (n < 1.8)  k--;
                if (n < 0.28) k--;
                if (n < 0.08) k--;
                if (n < 0.03) k--;
                if (n < 0.01) k--;
                g->total_klingons = g->total_klingons - k;
            }
            b = (rnd() > 0.96) ? 1 : 0;
            g->total_bases = g->total_bases - b;
            stars = (int)(rnd() * 8.0) + 1;
            g->quadrant[i][j] = (-k) * 100 + b * 10 + stars;
        }
    }
    g->total_bases = -g->total_bases;

    if (g->total_klingons > (int)(g->stardate_end - g->stardate_start))
        g->stardate_end = g->stardate_start + g->total_klingons;

    if (g->total_bases < 1) {
        int x, y;
        rxy(g, &x, &y);
        g->quadrant[x][y] += 10;
        g->total_bases = 1;
    }

    g->initial_klingons = g->total_klingons;

    say("A new StarTrek adventure ...\n");
    say("Objective: destroy %d Klingon battle cruisers in %d years.\n",
           g->total_klingons, (int)(g->stardate_end - g->stardate_start));
    say("The number of starbases is %d.\n", g->total_bases);
}

/* ------------------------------------------------------------------ */
/* Print 3-digit zero-padded int                                      */
/* ------------------------------------------------------------------ */
static void p3(int v)
{
    if (v < 0) v = -v;
    v = v % 1000;
    say("%d%d%d", v/100, (v/10)%10, v%10);
}

/* ------------------------------------------------------------------ */
/* Long range sensors                                                 */
/* ------------------------------------------------------------------ */
static void lrs(game_context_t *g)
{
    int i, j;
    if (g->damage[2] > 0) {
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[2], g->damage[2]);
        return;
    }
    for (i = g->quad_row-1; i <= g->quad_row+1; i++)
        for (j = g->quad_col-1; j <= g->quad_col+1; j++)
            if (i >= 0 && i < G && j >= 0 && j < G)
                g->galaxy_record[i][j] = g->quadrant[i][j];
    if (graphics) {
        say("Long range scan of quadrant %d-%d is on the galaxy map.\n",
            g->quad_row+1, g->quad_col+1);
        return;
    }
    say("%s for quadrant %d-%d\n", subsystem[2], g->quad_row+1, g->quad_col+1);
    for (i = g->quad_row-1; i <= g->quad_row+1; i++) {
        say("   ");
        for (j = g->quad_col-1; j <= g->quad_col+1; j++) {
            if (i < 0 || i >= G || j < 0 || j >= G) {
                say("***");
            } else {
                p3(g->quadrant[i][j]);
            }
            say(" ");
        }
        say("\n");
    }
}

/* ------------------------------------------------------------------ */
/* Galactic records                                                   */
/* ------------------------------------------------------------------ */
static void galactic(game_context_t *g)
{
    int i, j;
    if (g->damage[5] > 0) {
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[5], g->damage[5]);
        return;
    }
    if (graphics) {
        say("The galactic records are on the galaxy map.\n");
        return;
    }
    say("Cumulative galactic map for stardate %.0f\n", g->stardate);
    for (i = 0; i < G; i++) {
        for (j = 0; j < G; j++) {
            if (i == g->quad_row && j == g->quad_col) say(" +");
            else                                     say("  ");
            if (g->galaxy_record[i][j] < 0) say("***");
            else                            p3(g->galaxy_record[i][j]);
        }
        say("\n");
    }
}

/* ------------------------------------------------------------------ */
/* Movement (warp and torpedo)                                        */
/* ------------------------------------------------------------------ */
static void do_move(game_context_t * g, int is_torp, double course, double warp)
{
    double yp, xp, dy, dx, ang;
    int n, i, yr, xr, crossed;

    n  = is_torp ? 15 : (int)(warp * G);
    yp = g->ent_row + 0.5;
    xp = g->ent_col + 0.5;

    ang = (course - 1.0) * 0.785398;
    dx  =  cos(ang);
    dy  = -sin(ang);

    if (!is_torp) {
        g->energy -= (double)(n + n) - 0.5;
        g->stardate += 1.0;
        g->sector[g->ent_row][g->ent_col] = EMPTY;
    }

    if (is_torp && !graphics) say("Track:  ");

    crossed = 0;
    for (i = 1; i <= n; i++) {
        yp += dy; xp += dx;
        yr = (int)yp; xr = (int)xp;

        if (xr < 0 || xr >= G || yr < 0 || yr >= G) {
            crossed = 1; break;
        }

        if (is_torp) {
            if (graphics) view_track(yr, xr);
            else say("%d-%d  ", yr+1, xr+1);
        }

        if (g->sector[yr][xr] == EMPTY) continue;

        /* hit something */
        say("\n");
        if (!is_torp) say("Blocked by ");

        switch (g->sector[yr][xr]) {
        case KLING:
            say("Klingon");
            if (!is_torp) {
                say(" at sector %d-%d\n", yr+1, xr+1);
                g->ent_row = (int)(yp-dy); g->ent_col = (int)(xp-dx);
                g->sector[g->ent_row][g->ent_col] = ENT;
                chkcond(g);
                return;
            }
            for (i = 0; i < G; i++)
                if ((int)g->klingon_row[i]==yr && (int)g->klingon_col[i]==xr)
                    g->klingon_shields[i] = 0;
            g->klingons--; g->total_klingons--;
            break;

        case STAR:
            say("Star");
            if (!is_torp) {
                say(" at sector %d-%d\n", yr+1, xr+1);
                g->ent_row = (int)(yp-dy); g->ent_col = (int)(xp-dx);
                g->sector[g->ent_row][g->ent_col] = ENT;
                chkcond(g);
                return;
            }
            g->stars--;
            break;

        case BASE:
            say("Starbase");
            if (!is_torp) {
                say(" at sector %d-%d\n", yr+1, xr+1);
                g->ent_row = (int)(yp-dy); g->ent_col = (int)(xp-dx);
                g->sector[g->ent_row][g->ent_col] = ENT;
                chkcond(g);
                return;
            }
            g->bases = 2;   /* flag: starbase destroyed */
            break;

        default:
            return;
        }

        /* torpedo destroyed something */
        say(" destroyed!");
        if (g->bases == 2) {
            g->bases = 0; g->total_bases--;
            if      (g->total_bases > 1) say(" %d starbases left....", g->total_bases);
            else if (g->total_bases == 1) say(" 1 starbase left....");
            else                         say(" No starbases left....");
        }
        say("\n");
        g->sector[yr][xr] = EMPTY;
        g->quadrant[g->quad_row][g->quad_col] = g->klingons*100 + g->bases*10 + g->stars;
        if (g->total_klingons < 1) return;
        kattack(g);
        chkcond(g);
        return;
    }

    /* nothing hit */
    if (is_torp) {
        say("\nMissed!\n");
        kattack(g);
        return;
    }

    if (crossed) {
        g->quad_row = (int)(g->quad_row + warp*dy + (g->ent_row+0.5)/G);
        g->quad_col = (int)(g->quad_col + warp*dx + (g->ent_col+0.5)/G);
        if (g->quad_row < 0 || g->quad_row >= G || g->quad_col < 0 || g->quad_col >= G) {
            g->quad_row = (int)(rnd()*G); g->quad_col = (int)(rnd()*G);
        }
        enter_quad(g);
    } else {
        g->ent_row = yr; g->ent_col = xr;
        g->sector[g->ent_row][g->ent_col] = ENT;
        chkcond(g);
    }
}

/* ------------------------------------------------------------------ */
/* Space storm / repair                                               */
/* ------------------------------------------------------------------ */
static void warp_events(game_context_t *g)
{
    int i, x;

    if (rnd() > 0.25) goto decay;

    x = (int)(rnd() * 6);
    if (rnd() > 0.5) {
        g->damage[x] += (int)(6.0 - rnd()*5.0);
        say("** Space storm, %s damage **\n", subsystem[x]);
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[x], g->damage[x]);
        g->damage[x] += 1.0;
    } else {
        int found = -1;
        for (i = x; i <= 5; i++) if (g->damage[i] > 0) { found = i; break; }
        if (found < 0)
            for (i = 0; i <= x; i++) if (g->damage[i] > 0) { found = i; break; }
        if (found >= 0) {
            g->damage[found] = 0.5;
            say("** Spock used a new repair technique **\n");
        }
    }

decay:
    for (i = 0; i < 6; i++) {
        if (g->damage[i] == 0.0) continue;
        g->damage[i] -= 1.0;
        if (g->damage[i] <= 0.0) {
            g->damage[i] = 0.0;
            say("%s are fixed!\n", subsystem[i]);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Phasers                                                            */
/* ------------------------------------------------------------------ */
static void phasers(game_context_t *g)
{
    double x, h, d;
    int i;

    if (g->damage[3] > 0) {
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[3], g->damage[3]);
        return;
    }
    if (!ask_number("Phasers ready: energy units to fire? ", &x) || x <= 0) return;
    if (x > g->energy) { say("Only got %.0f\n", g->energy); phasers(g); return; }

    g->energy -= x;
    for (i = 0; i < G; i++) {
        if (g->klingon_shields[i] <= 0) continue;
        d = kdist(g,i);
        if (d < 0.5) d = 0.5;
        h = x / (g->klingons * pow(d, 0.4));
        g->klingon_shields[i] -= h;
        say("%.0f unit hit on Klingon at sector %.0f-%.0f  (%.0f left)\n",
               h, g->klingon_row[i]+1.0, g->klingon_col[i]+1.0, g->klingon_shields[i]);
        if (g->klingon_shields[i] <= 0) {
            say("** Klingon destroyed **\n");
            g->klingons--; g->total_klingons--;
            g->sector[(int)g->klingon_row[i]][(int)g->klingon_col[i]] = EMPTY;
            g->quadrant[g->quad_row][g->quad_col] -= 100;
        }
    }
    if (g->total_klingons < 1) return;
    kattack(g);
}

/* ------------------------------------------------------------------ */
/* Torpedo                                                           */
/* ------------------------------------------------------------------ */
static void torpedo(game_context_t *g)
{
    double course;

    if (g->damage[4] > 0) {
        say("Space crud blocking tubes ");
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[4], g->damage[4]);
        return;
    }
    if (g->torps < 1) { say("No torpedoes left\n"); return; }

    say("Torpedo ");
get_tc:
    if (!ask_number("Course (1-8.9)? ", &course) || course < 1) return;
    if (course > 9) goto get_tc;

    g->torps -= 1.0;
    do_move(g, 1, course, 0.0);
}

/* ------------------------------------------------------------------ */
/* Warp                                                               */
/* ------------------------------------------------------------------ */
static void warp(game_context_t *g)
{
    double course, w;

get_wc:
    if (!ask_number("Course (1-8.9)? ", &course) || course < 1) return;
    if (course > 9) goto get_wc;

    if (!ask_number("Warp (0.125-12)? ", &w) || w <= 0) {
        if (graphics) return;       /* the player left the prompt */
        goto get_wc;
    }

    if (w < 1.0 / G || w > 12.0) {
        say("Warp must be between 0.125 and 12.\n");
        goto get_wc;
    }

    if (w > 0.2 && g->damage[0] > 0) {
        say("%s damaged, max is .2\n", subsystem[0]);
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[0], g->damage[0]);
        goto get_wc;
    }

    kattack(g);
    if (g->energy <= 0) return;

    warp_events(g);
    if (g->stardate > g->stardate_end) return;

    do_move(g, 0, course, w);
}

/* ------------------------------------------------------------------ */
/* Main                                                               */
/* ------------------------------------------------------------------ */
static void play(void)
{
    char buf[64];
    int seed, cmd, i;
    static game_context_t g;

restart:
    if (!ask_line("Please enter a random number? ", buf, sizeof(buf), 1)) return;
    seed = (int)(unsigned char)buf[0];
    seed = seed - 11*(seed/11);
    srand((unsigned int)((unsigned long)seed * 1234567UL + 1UL));
    for (i = 0; i <= seed; i++) rnd();
    say("Working...\n");

    { int x, y; rxy(&g,&x, &y); g.quad_row=x; g.quad_col=y; }

    init_game(&g);
    enter_quad(&g);

game_loop:
    if (g.energy <= 0)                  goto lose;
    if (g.stardate > g.stardate_end)    goto lose;
    if (g.total_klingons < 1)           goto win;

    i = 1;
    if (graphics) {
        show(&g);
    } else if (g.damage[i] > 0) {
        say("%s damaged. %.0f years estimated for repair.\n\n", subsystem[i], g.damage[i]);
    } else {
        srs(&g);
    }

    if (!ask_line("Command? ", buf, sizeof(buf), 0)) return;
    cmd = buf[0] - '0';

    switch (cmd) {
    case 1: warp(&g);     break;
    case 2:             break;
    case 3: lrs(&g);      break;
    case 4: phasers(&g);  break;
    case 5: torpedo(&g);  break;
    case 6: galactic(&g); break;
    default:
        for (i = 0; i < 6; i++) say("  %d= %s\n", i+1, subsystem[i]);
        break;
    }

    if (g.total_klingons < 1)        goto win;
    if (g.energy <= 0 || g.stardate > g.stardate_end) goto lose;
    goto game_loop;

lose:
    if (graphics) show(&g);
    say("\nIt is stardate %.0f\n", g.stardate);
    say("Thanks to your bungling, the Federation will be\n");
    say("conquered by the remaining %d Klingon cruisers!\n", g.total_klingons);
    say("You are demoted to cabin boy!\n");
    goto try_again;

win:
    if (graphics) show(&g);
    say("\nIt is stardate %.0f\n", g.stardate);
    say("The Federation has been saved!\n");
    say("You are promoted to Admiral!\n");
    {
        double dt = g.stardate - g.stardate_start;
        if (dt < 1.0) dt = 1.0;
        say("%d Klingons in %d years.  Rating=%d\n",
               g.initial_klingons, (int)dt,
               (int)((double)g.initial_klingons / dt * 1000.0));
    }

try_again:
    if (!ask_line("Try again? ", buf, sizeof(buf), 0)) return;
    if (buf[0] == 'Y' || buf[0] == 'y') goto restart;
}

#if defined(__CPM86__)
static int is_option(char *text, int letter)
{
    return text[0] == '-' && (text[1] & 0x5f) == letter && !text[2];
}
#endif

int main(int argc, char ** argv)
{
#if defined(__CPM86__)
    int reduced = argc == 2 && is_option(argv[1], 'C');
    int terminal = argc == 2 && is_option(argv[1], 'T');

    if (argc > 1 && !reduced && !terminal) {
        puts("Usage: TREK [-c|-t]");
        return 1;
    }
    graphics = !terminal && view_open(reduced);
#endif
    play();
#if defined(__CPM86__)
    if (graphics) view_close();
#endif
    return 0;
}
