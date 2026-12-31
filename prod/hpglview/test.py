"""Exercise the Aztec parser and projection through a recording display."""
from pathlib import Path
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent


def main():
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        for cmd in ('hpglview.cmd', 'hptest.cmd'):
            shutil.copyfile(HERE / cmd, work / cmd)

        def run(data, *flags, cmd='hptest.cmd'):
            (work / 'test.plt').write_bytes(data)
            result = subprocess.run(['emu2', cmd, *flags, 'A:TEST.PLT'],
                                    cwd=work, capture_output=True, timeout=15)
            return result.stdout.decode('ascii').strip().splitlines()

        def lines(data, *flags):
            progress, *rows = run(data, *flags)
            assert progress == 'Measuring plot...', progress
            return [tuple(map(int, row.split())) for row in rows]

        horizontal = b'IN;PU-50,0;PD50,0;'
        expected = lines(horizontal)
        assert len(expected) == 1
        pen, x, y, end, bottom = expected[0]
        assert pen == 1 and abs(x - 10) <= 1 and abs(end - 630) <= 1
        assert y == bottom and abs(y - 240) <= 1
        assert lines(horizontal + bytes(128)) == expected
        assert lines(horizontal + b'\x1aPD20,30;') == expected
        assert lines(b'inpu-50,0prpd100,0pu;') == expected
        assert lines(b'SP0;PD800,900;IN;PU-0.5,0;PD+.5,0;') == expected
        assert lines(b'PU0,0;PR;PD' + b'1,1,' * 999 + b'1,1;')[-1][-1] <= 11
        assert lines(b'PU-0000000000050.000,+0;PD50.,-.0;') == expected
        tenths = b'PU.1,0;PD1000000.7,0;'
        assert lines(tenths) == lines(b'PU0.10,0;PD+1000000.70000000000000,0;')
        limit = lines(b'PD1073741824,0;')
        assert len(limit) == 1 and abs(limit[0][3] - limit[0][1] - 620) <= 1
        print('PASS coordinates, long lists, pen selection and record padding')

        probe = (HERE / 'samples/probe.plt').read_bytes()
        for flags, height in [((), 480), (('-C',), 200), (('-c',), 200)]:
            strokes = lines(probe, *flags)
            assert [s[0] for s in strokes] == [1]*4 + [2]*4 + [3]*3
            assert strokes[8][1:3] == strokes[8][3:5] == strokes[9][1:3]
            assert strokes[4][1:3] == strokes[7][3:5]
            assert strokes[0][2] > strokes[1][4]
            assert abs(strokes[0][2] - strokes[1][4] - height * 460 / 480) <= 1
        assert lines(b'PU10,0;PD;AR-10,0,-90,30;') == lines(b'PU10,0;PD;AA0,0,-90,30;')
        assert len(lines(b'PU1,1;CI2,90;PA2,2;')) == 4
        dot = lines(b'PU1,1;PD;PU;')
        assert len(dot) == 1 and dot[0][1:3] == dot[0][3:5]
        dots = lines(b'PU10,0;LT0;PD;AA0,0,90,10;')
        assert len(dots) == 2 and dots[0][1] > dots[1][1] and dots[0][2] > dots[1][2]
        print('PASS Y inversion, CGA aspect, circles and signed arcs')

        # Compare transformed plots with independent physical coordinates.
        def same(first, second):
            a, b = lines(first), lines(second)
            assert len(a) == len(b) and a, (first, len(a), len(b))
            for u, v in zip(a, b):
                assert u[0] == v[0] and all(abs(x-y) <= 1 for x, y in zip(u, v)), (u, v)

        # Known wire values, independent of the decoder. Compare the
        # projected strokes with ordinary HP-GL in both plotting modes.
        same(b'PE7s_;', horizontal)
        same(b'PE\x1a\xd3\x1a\xbf;\x1aPD20,20;', horizontal)
        same(b'PE'.ljust(127) + b'G\xc2\xbf:\xc3\xbf\x1aG\xc27:eHe_;',
             b'PD100,0;SP2;PD100,100;SP3;PD0,100;')
        same(b'PE\xb7\xbc\xbd\xf3\xdf\xf4\xf3;', b'PU10,0;PD0,10;')
        same(b'PU4,4;PR;PE7<=:cs_s_;PD0,10;', b'SP2;PU10,0;PD20,0,20,10;')
        same(b'PE7s_<_s;PA30,30;PD40,40;', b'PD10,0;PU30,30;PD40,40;')
        same(b'PE7s_;PE;PA5,10;', b'PD10,0,5,10;')
        same(b'PE7:__s:es_;PA30,10;', b'PU0,10;SP3;PD10,10,30,10;')
        same(b'PE7>asb;PE\xd3\xbf;', b'PD5,-.5,15,-.5;')
        same(b'PE7>bs_;PA20,10;', b'PD20,0,20,10;')
        same(b'PE>\xf3????\xc7\xbf;PA1,1;', b'PD1,0,1,1;')
        same(b'PE>\xf4\xe0\xbf;', b'PD-1073741824,0;')
        same(b'PE@????\xc1\xbf;', b'PD-1073741824,0;')
        same(b'PE}~~~~\xc0\xbf;', b'PD1073741823,0;')
        same(b'PE\x00\x80\xa0\xff\xbf\xd3;', b'PD0,10;')
        same(b'PM0;PE7:cs__st_;PM2;EP;', b'EA10,10;')
        same(b'IW0,0,5,5;PE7ss;', b'PD5,5;')
        same(b'PE7' + b'a_' * 1000 + b';', b'PR;PD' + b'1,0,' * 999 + b'1,0;')
        print('PASS PE byte modes, flags, precision, record boundaries and polygons')

        same(b'IP0,0,400,200;SC0,10,0,10;PU0,0;EA10,10;',
             b'PU0,0;PD400,0,400,200,0,200,0,0;')
        same(b'IR0,0,100,100;SC0,1,0,1,1;PU0,0;ER1,1;', b'EA10,10;')
        same(b'SC0,40,0,20,2;PU0,0;ER1,1;', b'EA40,20;')
        same(b'IW0,0,20,20;RO90;PU0,10;PD100,10;', b'PD0,20;')
        same(b'RO270;PU0,0;PD1,0;', b'PD0,-1;')
        same(b'RO180;PU0,0;PD1,0;', b'PD-1,0;')
        same(b'IW20,20,0,0;PU-10,10;PD30,10;IW;PR;PD0,10;',
             b'PU0,10;PD20,10;PU30,10;PD30,20;')
        same(b'IP0,0,100,100;SC0,10,0,10;IW2,2,8,8;IP100,100;PU0,4;PD10,4;',
             horizontal)
        same(b'IP0,0,100,100;SC0,10,0,10;IW2,2,8,8;SC;IP100,100;PU0,40;PD100,40;',
             horizontal)
        print('PASS scaling, rotation, clipping and pen continuity')

        box = lines(b'PU10,10;IW0,0,5,5;RA-10,-10;')
        assert len(box) in (460, 461, 462)
        assert all(y == bottom and abs(x-90) <= 1 and abs(end-550) <= 1
                   for _, x, y, end, bottom in box)
        same(b'PU0,0;RR5,5;', b'PU0,0;RA5,5;')
        same(b'EW100,0,90,90;PD1,0;', b'PD100,0,0,100,0,0,1,0;')
        wedge = lines(b'WG100,0,90,90;')
        assert wedge[0][3] - wedge[0][1] <= 1
        assert wedge[-1][3] - wedge[-1][1] >= 458
        assert all(row[2] == row[4] for row in wedge)
        print('PASS rectangle and wedge edges, clipping and solid spans')

        assert len(lines(b'LT2,1,1;PD40,0,80,0;')) == 2
        assert len(lines(b'UL3,1,1,1,1;LT3,1,1;PD80,0;')) == 4
        same(b'LT2,1,1;PD40,0;LT;LT99;PD80,0;', b'LT2,1,1;PD80,0;')
        assert len(lines(b'LT2,1,1;PD40,0;LT;PD60,0;LT99;PD200,0;')) == 3
        assert len(lines(b'LT-2,1,1;PD90,0;')) == 2
        assert len(lines(b'PW1,2;SP1;PD400,0;')) == 1
        thick = lines(b'PW1,2;SP2;PD400,0;')
        assert 60 <= len(thick) <= 65 and all(r[0] == 2 for r in thick)
        same(b'LT0;PD10,0,20,0;', b'PU10,0;PD10,0;PU20,0;PD20,0;')
        print('PASS fixed and adaptive patterns, custom gaps and pen widths')

        same(b'PU10,0;PD;BR0,10,10,10,10,0,0,-10,10,-10,10,0;',
             b'PU10,0;PD;BZ10,10,20,10,20,0,20,-10,30,-10,30,0;')
        same(b'PU;BZ10,10,20,10,20,0;PD30,0;', horizontal)
        curve = lines(b'PD;BZ0,1,1,1,1,0;')
        assert len(curve) == 33 and abs(curve[16][3]-320) <= 1
        assert curve[16][4] <= 11 and curve[-1][4] == curve[0][2]
        print('PASS chained relative cubics, midpoint, pen up and endpoint')

        same(b'DT@;LBhi;PD9,5;@', b'LBhi;PD9,5;\x03')
        same(b'DT@,0;LBH@', b'LBH@\x03')
        same(b'IP0,0,4000,4000;SR2,3;DR1,1;LBHi\x03', b'SI.2,.3;DI1,1;LBHi\x03')
        same(b'EA400,400;PU200,200;LO5;SI.2,.3;LBH\x03',
             b'EA400,400;PU160,140;SI.2,.3;LBH\x03')
        assert len(lines(b'LB' + bytes(range(32, 127)) + b'\x03')) > 200
        print('PASS label delimiters, sizes, direction, alignment and ASCII')

        outer = b'PM0;PD100,0,100,100,0,100;'
        same(outer + b'PM2;EP;', b'EA100,100;')
        same(b'PM0;CI20,90;PM2;EP;', b'CI20,90;')
        assert len(lines(b'PM0;CI20,.5;PM2;EP;')) == 720
        assert len(lines(b'PM0;PD;BZ0,1,1,1,1,0;PM2;EP;')) == 33
        corner = b'PM0;PD100,0,100,30,30,30,30,100,0,100;PM2;'
        # Clipping inside the L must leave a full rectangle on every row.
        assert lines(corner + b'IW5,5,20,20;FP;') == lines(b'PU5,5;RA20,20;')
        outline = lines(corner + b'FP;EP;')
        assert outline[-1][3:] == outline[-6][1:3]
        assert all(r[3] < 240 for r in outline[:-6] if r[2] == 150)
        hole = outer + b'PM1;PU25,25;PD75,25,75,75,25,75;PM2;'
        reverse = outer + b'PM1;PU25,25;PD25,75,75,75,75,25;PM2;'

        def middle(data):
            return [(a, b) for _, a, y, b, _ in lines(data) if y == 240]

        spans = middle(hole + b'FP;')
        assert len(spans) == 2 and spans[0][1] < 320 < spans[1][0]
        assert middle(reverse + b'FP1;') == spans
        assert any(a < 320 < b for a, b in middle(hole + b'FP1;'))
        assert all(b-a <= 2 for a, b in middle(b'PM0;PD100,100,0,100,100,0;PM2;FP;'))
        single = lines(b'FT3,20,0;RA100,100;')
        cross = lines(b'FT4,20,0;RA100,100;')
        assert len(single) == 5 and all(y == z for _, x, y, e, z in single)
        assert len(cross) > len(single) and any(x == e for _, x, y, e, z in cross)
        print('PASS polygon closure, circles, holes, crossings and hatch directions')

        for data, error in [(b'PE7s_;PE7s_', 'Unterminated PE'),
                            (b'PE7s;', 'Incomplete PE'), (b'PE7<;', 'Missing PE'),
                            (b'PE7:;', 'Incomplete PE'), (b'PE7:b;', 'Invalid PE pen'),
                            (b'PE>\xf5;', 'Invalid PE precision'),
                            (b'PE?????\xc3\xbf;', 'PE number out of range'),
                            (b'PE>\xf4\xdf\xbf;', 'PE position out of range'),
                            (b'PU0,-1073741824;PE7_b;', 'PE position out of range'),
                            (b'PE7???????_;', 'PE number out of range'),
                            (b'BZ1,2;', 'Incomplete Bezier'), (b'PM0;', 'Unclosed'),
                            (b'PM0;PD' + b'1,2,' * 768 + b'3,4;PM2;', 'buffer full'),
                            (b'LBabc\x1a', 'Unterminated'), (b'LB' + b'A'*512, 'too long'),
                            (b'FT3,-1;', 'Invalid hatch'), (b'LO10;', 'Invalid LO'),
                            (b'SC1,1,0,1;', 'Degenerate'), (b'RO45;', 'Invalid RO'),
                            (b'IW0,1;', 'Invalid IW'), (b'PC1,256,1,2;', 'Invalid RGB'),
                            (b'PW-1;', 'Invalid PW'), (b'UL2,0,0;', 'Empty UL'),
                            (b'UL1,' + b'1,' * 20 + b'1;', 'Too many'),
                            (b'LT2,0;', 'Invalid LT'), (b'WG1,0;', 'Invalid wedge'),
                            (b'RA10;', 'Invalid rectangle'), (b'PA1;', 'Missing Y'), (b'SP256;', 'Invalid pen'),
                            (b'CI5,0;', 'Invalid chord'), (b'AA0,1;', 'Incomplete'),
                            (b'PU0,0;', 'No visible'),
                            (b'PD1073741825,0;', 'Plot number out of range'),
                            (b'PD-1073741830,0;', 'Plot number out of range'),
                            (b'PD4294967297,0;', 'Plot number out of range'),
                            (b'PD99999999999999999999,0;', 'Plot number out of range'), (b'PA1,,2;', 'Expected plot')]:
            assert error in run(data, cmd='hpglview.cmd')[-1]
        result = run(b'XX3,4;' + horizontal)
        assert len(result) == 3 and 'Incomplete preview' in result[-1]
        print('PASS malformed commands, empty plots, labels and unsupported commands')


if __name__ == '__main__':
    main()
