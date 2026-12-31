# HPGLVIEW for CP/M-86

Preview a single plain HP-GL/2 plot without a plotter. At the CP/M prompt
use a local or drive-qualified 8.3 filename.

```
B:HPGLVIEW B:STUDIO.PLT
B:HPGLVIEW B:METER.PLT
B:HPGLVIEW B:ORRERY.PLT
B:HPGLVIEW B:BRIDGE.PLT
B:HPGLVIEW -C B:BRIDGE.PLT
```

Press any key after drawing finishes. Esc, Q or Ctrl-C also cancel during
loading. Diagnostics appear in text mode on return. An incomplete preview
warning names the first unsupported command.

## Display

The viewer selects VGA (640 x 480), EGA (640 x 350 or 640 x 200),
Hercules (720 x 348), then CGA (640 x 200) in that order. Use `-C` or
`-c` to request CGA directly. CGA is a fallback assumption. Plain MDA
is unsupported. Concurrent CP/M needs an XIOS supporting the selected
graphics mode, including the Hercules extension for monochrome graphics.

The first pass measures visible strokes and shows `Measuring plot...`. A
second pass draws them centered on a 4:3 display, with positive Y
pointing up. A raw screenshot without pixel aspect correction can look
flattened. No plot-sized buffer is needed.

## Command subset

| Commands | Preview behavior |
| --- | --- |
| IN | Reset to absolute coordinates, origin, pen 1 raised. |
| SP | Select a pen. Zero or no parameter suppresses strokes. |
| PU, PD | Raise or lower the pen, optionally followed by coordinate pairs. |
| PA, PR | Select absolute or relative coordinates, optionally moving the pen. |
| PE | Stream encoded polylines, including paths inside polygons. |
| CI | Circle around the current point, restoring position and pen state. |
| AA, AR | Arc about an absolute or relative center, ending at the last point. |
| IP, IR | Set P1 and P2 in plotter units or percentages of the reference frame. |
| SC | Scale each axis independently (0), uniformly (1) or by point factors (2). |
| RO | Rotate axes by 0, 90, 180 or 270 degrees. |
| IW | Clip to a window in current units. Clear it with `IW;`. |
| PC | Assign an RGB color to a pen or restore its default. |
| PW | Set width in millimeters for all pens or a specified pen. |
| LT | Select a fixed or adaptive pattern, dots or a continuous line. |
| UL | Define up to 20 alternating mark and gap lengths for a pattern. |
| EA, ER | Outline an absolute or relative rectangle. |
| RA, RR | Fill an absolute or relative rectangle. |
| EW, WG | Outline or fill a wedge about the current point. |
| BZ, BR | Draw absolute or relative cubic Bézier curves. |
| DT, LB | Choose the label terminator and draw a vector label. |
| SI, SR | Size characters in centimeters or percentages of the P1 to P2 span. |
| DI, DR | Set the baseline direction by run and rise, absolute or relative to the frame. |
| LO | Position the label origin. |
| PM | Start a polygon (0), close a contour (1) or finish recording (2). |
| FP, EP | Fill the recorded polygon or stroke its pen-down edges. |
| FT | Choose solid (1 or 2), parallel (3) or crossed (4) hatching. |

Pen numbers 1 through 8 select white, red, green, yellow, blue, magenta,
cyan and light gray. The colors repeat up to pen 255. CGA and Hercules use
one foreground color. Arcs accept signed sweeps up to one turn. The optional
chord angle is 0.5 to 180 degrees and defaults to 5 degrees.

## Coordinates and styles

The viewer assumes a landscape A4 reference frame of 11880 by 8400 plotter
units (40 units per millimeter). This supplies the defaults for `IP`, `IR`,
rotation and relative pattern lengths. Only an explicit `IW` clips the
plot. A scaled window follows P1 and P2 until the next `SC`, which fixes
its plotter coordinates. The viewer fits the remaining visible ink.

For example, save this as `DIAL.PLT`. It maps a square grid onto the
page, fills a quarter circle and draws a dashed outline around the grid.

```
IN;SP1;SC0,100,0,100,1;
PU50,50;PC2,255,85,85;SP2;WG40,0,90;
SP1;LT2,3,1;PU0,0;EA100,100;PU;SP0;
```

- `PC2,255,85,85;` assigns light red to pen 2. RGB values from 0 to 255
  are matched to the nearest visible display color. Black maps to white.
  `PC2;` restores pen 2 and `PC;` restores all defaults.
- Strokes start one pixel wide. `PW1,2;` gives pen 2 a 1 mm flat-ended
  stroke. `PW0;` restores hairlines and `PW;` selects 0.35 mm.
- `LT2,3,1;` selects pattern 2 with a 3 mm repeat. Mode 0 instead uses a
  percentage of the P1 to P2 diagonal. The initial repeat is 4 percent.
  Types 1 to 8 are fixed. Negative types fit whole repeats to each vector.
  `LT0;` plots endpoints. `LT;` selects solid strokes and `LT99;` resumes
  the suspended pattern at the same position. Vectors with more than
  1024 repeats are previewed as solid.
- `UL2,3,1;` makes pattern 2 three parts ink to one part space. `UL2;`
  resets that pattern. `UL;` restores all eight.
- Rectangles use the current point and the opposite corner. Wedges take
  radius, start angle, signed sweep and an optional chord angle. Both
  preserve the original pen position and state.

## Encoded polylines

The following two plots draw the same square. The first uses printable
7-bit data, so it can be entered in a text editor.

```
IN;PE7s__st__t;
IN;PD10,0,10,10,0,10,0,0;
```

`PE` starts in 8-bit mode (base 64). The `7` flag switches to 7-bit mode
(base 32) for the rest of the command. Each point normally draws a relative
line. Use `<` to move with the pen raised or `=` for absolute coordinates
on the next pair. The `:` flag selects a pen (0–255) outside polygon mode.
The `>` flag sets the binary fractional precision (−26 to 26). Both flags
take an encoded value. The final pen state persists. The previous `PA`
or `PR` mode resumes after the required semicolon.

Transfer 8-bit plots as binary files. Inside `PE`, control characters
including Ctrl-Z are ignored. Outside it, Ctrl-Z ends the plot. A truncated
pair, missing terminator or position outside −2³⁰ through 2³⁰−1 stops
the preview with a diagnostic.

## Lettering, curves and polygons

`DT@;PU100,200;LBPlot 1; detail@` draws the whole label, including the
semicolon. The default terminator is ETX (byte 3). `DT@,0;` also draws the
terminator. Each label holds up to 511 bytes. The built-in stroke alphabet
covers printable ASCII. Other glyphs use a question mark. The viewer
approximates plotter font metrics and origins. Use `LO5;` to center a
single line or `LO1;` to align its lower left corner.

Each cubic takes two control points and an endpoint. All three pairs in
a `BR` group are relative to the same starting point. Each curve uses 32
straight segments. The endpoint becomes the next group's starting point.

For a hatched frame with a hole, try the following plot.

```
IN;PU0,0;PM0;PD400,0,400,300,0,300;PM1;
PU100,100;PD300,100,300,200,100,200;PM2;
SP7;FT3,12,45;FP;SP1;EP;
```

The polygon buffer retains up to 768 vertices including closures and
curve subdivisions. Recording accepts pen motion, arcs, circles and
cubics. Finish recording before changing pens or drawing labels.
`FP;` uses the even-odd rule. `FP1;` uses nonzero winding. Reuse the
buffer until the next `PM0;` or `IN;`. The hatch parameters are spacing
and angle in degrees. Hatching applies to polygons, rectangles and wedges.
Very dense hatches fall back to solid shading per convex piece when a
vertex exceeds 512 spacings from its first vertex in Manhattan distance.

Use semicolon-terminated commands. The reader skips unsupported instructions
through the next semicolon. Skipped instructions can affect subsequent
geometry. Downloaded fonts and PCL containers are outside this subset.

See HP's [PCL 5 technical reference, HP-GL/2 chapters](https://www.hp.com/ctg/Manual/bpl13211.pdf#page=101)
for the full language.

## Build and tests

Run `make` with Aztec C 4.3. The build uses the local util.lib and
`-mfloat=auto -lm`. Only HPGLVIEW.CMD and the plot are needed at runtime.

- `make test` checks parsing, projected geometry and diagnostics using emu2.
- `make test-pce` runs the production binary on disposable disks with
  CP/M-86 1.1 and Concurrent CP/M-86 3.1. It checks landmarks and the
  return to text mode on Hercules, CGA, EGA and VGA.

The original plots in [samples](samples/) include a celestial dial,
a suspension bridge, a meter and the STUDIO sailboat. All four ship on the
productivity disk. PROBE is a separate pen and geometry test.

### Columbia sample

Run `B:HPGLVIEW B:COLUMBIA.PLT` after copying the file to drive B.
[Columbia](samples/columbia.plt) comes from
[spustlik/plotr, space-COLUMBIA.hpgl](https://github.com/spustlik/plotr/blob/master/Plotr/Samples/space-COLUMBIA.hpgl).
The CP/M copy omits the serial setup prefix and the VS25 plotter speed
setting. It adds `RO90;` to display the lettering upright and preserves
all drawing commands. The upstream sample has no
confirmed redistribution terms and is omitted from the release archives.
