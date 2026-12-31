/* HPGLVIEW [-C] [drive:]drawing.plt
 * First measure ink, then replay into the fitted viewport. Keeping just
 * the extrema makes memory usage independent of the number of strokes. */
#include <stdio.h>
#include "raster.h"
#include "screen.h"

static double xmin, xmax, ymin, ymax;
static double sx, sy, left, bottom;
static int ink, changed;
static plot_t plot;

static void include_point(double x, double y)
{
    if (!ink || x < xmin) xmin = x;
    if (!ink || x > xmax) xmax = x;
    if (!ink || y < ymin) ymin = y;
    if (!ink || y > ymax) ymax = y;
    ink = 1;
}

static void measure(const point_t *v, int n, const ink_t *pen)
{
    int i;

    (void)pen;  /* The geometry already includes the pen width. */
    for (i = 0; i < n; ++i) include_point(v[i].x, v[i].y);
}

/* Use a 640 by 480 reference grid for all 4:3 screens. Map both axes to
 * the actual raster after fitting, including the wider Hercules grid. */
static void fit(int width, int height)
{
    double dx = xmax - xmin, dy = ymax - ymin;

    if (dx == 0.0 && dy == 0.0) sx = 1.0;
    else if (dx * 460.0 > dy * 620.0) sx = 620.0 / dx;
    else sx = 460.0 / dy;
    sy = sx * height / 480.0;
    sx = sx * width / 640.0;
    left = (width - 1 - dx * sx) / 2.0;
    bottom = (height - 1 + dy * sy) / 2.0;
}

static void draw(const point_t *v, int n, const ink_t *pen)
{
    int i, x[8], y[8];

    for (i = 0; i < n; ++i) {
        /* A shared file may have changed since measurement. Check before
         * narrowing to 16 bits or using the projected row as an index. */
        if (v[i].x < xmin || v[i].x > xmax || v[i].y < ymin || v[i].y > ymax) {
            changed = 1;
            return;
        }
        x[i] = (int)(left + (v[i].x - xmin) * sx + 0.5);
        y[i] = (int)(bottom - (v[i].y - ymin) * sy + 0.5);
    }
    raster_draw(x, y, n, pen);
}

static const char *preview(FILE *file, int cga)
{
    const char *error;
    int width, height;

    plot.cancel = screen_cancel;
    plot.emit = measure;
    puts("Measuring plot...");
    error = plot_read(file, &plot);
    if (error) return error;
    if (!ink) return "No visible strokes";
    if (fseek(file, 0L, 0)) return "Cannot rewind plot";
    if (!screen_open(cga, &width, &height)) return "Graphics unavailable";

    fit(width, height);
    plot.emit = draw;
    error = plot_read(file, &plot);
    if (changed) error = "Plot changed during preview";
    if (!error) screen_wait();
    screen_close();
    return error;
}

int main(int argc, char **argv)
{
    FILE *file;
    const char *error;
    int cga = argc > 1 && argv[1][0] == '-' &&
              (argv[1][1] == 'C' || argv[1][1] == 'c') && !argv[1][2];

    if (argc != 2 + cga || argv[1 + cga][0] == '-') {
        puts("Usage: HPGLVIEW [-C] [drive:]drawing.plt");
        return 1;
    }
    file = fopen(argv[1 + cga], "r");
    if (!file) {
        printf("Cannot open %s\n", argv[1 + cga]);
        return 1;
    }
    error = preview(file, cga);
    fclose(file);
    if (plot.skipped[0])
        printf("Incomplete preview: unsupported command %s\n", plot.skipped);
    if (error) puts(error);
    return error ? 1 : 0;
}
