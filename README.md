# CP/M-86 Ports

A small collection of classic software tools adapted or ported for CP/M-86 to make this crude CP/M 2.2 usable and keep history tracks of software produced or usable on this old OS. The repository contains language interpreters, compilers, conversion utilities, and other retro-computing experiments assembled for the CP/M environment. All are rebuilt some source, and cleansed, and tested and curated progressively. Here and there the code is corrected/adjusted in a minimal way to keep the original intent. Please do not hesitate to raise issues.

All the tools/programs of this repository have been corrected if necessary to be compatible not only with  C/PM-86 but also CC/PM-86 and Concurrent DOS 4.1. Some programs are accessorily also working on DOS 1.1 but it is a secondary output.

In particular, those tools give a much more friendly user interaction with the old and crude CP/M-86 1.1 that is otherwise reminiscent of CP/M-80 2.2 which is its base.

- file compression
- library management
- disk sweepers
- emulation
- unix like tools
- development tools

Further tools are available from companion projects:
| Category | Tools | Project |
|---|---|---|
| unix like tools | mv, ls, wc, more, touch | [CP/M-86 Hacking Tools](https://github.com/tsupplis/cpm86-hacking) |
| submit tools | pause, cls, wait | [CP/M-86 Hacking Tools](https://github.com/tsupplis/cpm86-hacking) |
| general cli tools | copycon, mem, mode, tod, zpdump, rtc/at time, dump, conio demos | [CP/M-86 Hacking Tools](https://github.com/tsupplis/cpm86-hacking) |
| vi editor | vi | [CP/M-86 VI](https://github.com/tsupplis/cpm86-vi) |
| menus and submit orchestration | menu, msub | [CP/M-86 Menu](https://github.com/tsupplis/cpm86-menu) |
| make build utility | make | [CP/M-86 Make](https://github.com/tsupplis/cpm86-make) |
| ZIP archives | Info-ZIP and MiniZip sources | [CP/M-86 Info-ZIP](https://github.com/ravn/infozip-cpm86) |
| microsoft basic | msbasic | [CP/M-86 MS-BASIC](https://github.com/tsupplis/cpm86-msbasic) |
| vedit editor | vedit | [VEDIT Project](https://github.com/johnsonjh/VEDIT) |
| rpn language and calculator | rpn | [RPN Calculator](https://github.com/tsupplis/rpn) |


Ancillary goals:
- The project also exposes some practices of CP/M-80 to CP/M-86 translation.
- The following development tools are used and demonstrated: xlt-86, aztec acc 4.2/4.3, am86, rasm86, nasm, masm, turbo pascal 3.0 (as a cli) 
- This project is also used as a soak testing and source for [CP/M-86 Cross Developement Environment] (https://github.com/tsupplis/cpm86-crossdev] ...

## Included projects

### Prod

<p align="center">
<img src="images/dbunk-browse.png" alt="DBUNK browsing a collection of vintage computers" width="48%">
<img src="images/dbunk-edit.png" alt="DBUNK editing the IBM PC 5150 record" width="48%">
<br><sub>dbunk (browse) &nbsp;·&nbsp; dbunk (edit)</sub><br>
<img src="images/hpglview.png" align="middle" alt="HPGLVIEW displaying the COLUMBIA.PLT celestial dial" width="48%">
<img src="images/imgview.png" align="middle" alt="IMGVIEW displaying the ALPINE.BMP train on a mountain viaduct" width="48%">
<br><sub>hpglview (columbia) &nbsp;·&nbsp; imgview (alpine)</sub><br>
<img src="images/sheet.png" alt="sheet" width="48%">
<img src="images/edix.png" alt="EDIX source code editor" width="48%">
<br><sub>sheet (spreadsheet) &nbsp;·&nbsp; edix</sub><br>
<img src="images/outline.png" alt="OUTLINE hierarchical notes editor" width="48%">
<img src="images/agenda.png" alt="AGENDA calendar and schedule" width="48%">
<br><sub>outline &nbsp;·&nbsp; agenda</sub>
</p>

| Project | What | From | License |
| --- | --- | --- | --- |
| [agenda](prod/agenda/README.md) | Monthly calendar, daily appointments, notes, tasks and printable schedules | New | MIT |
| [dbunk](prod/dbunk/README.md) | Full-screen dBASE III browser and editor with filtered searches and ordered NDX lookups on character, numeric and date fields | New | MIT |
| [edix](prod/edix/README.md) | VT52 text editor with undo, search, replace, clipboard and kernel-aware file lengths | Salvatore Sanfilippo (antirez) Kilo | BSD 2-Clause |
| [edlin](prod/edlin/README.md) | Edlin line editor port from PC DOS 1.1 | Microsoft sources | MIT |
| [hpglview](prod/hpglview/README.md) | HP-GL/2 vector plot preview for VGA, EGA, Hercules and CGA | New | MIT |
| [imgview](prod/imgview/README.md) | BMP and PCX image viewer for EGA and VGA, supporting 16 and 256 colors | New | MIT |
| [outline](prod/outline/README.md) | Full-screen hierarchical notes with folding, branch editing, undo, search and text export | New | MIT |
| [sheet](prod/sheet/README.md) | Interactive spreadsheet with formulas and SYLK files | New | MIT |

### Devel

<p align="center">
<img src="images/xlisp.png" alt="xlisp" width="48%">
<img src="images/vtl2.png" alt="VTL-2 interpreter" width="48%">
<br><sub>xlisp &nbsp;·&nbsp; vtl2</sub><br>
<img src="images/apple1.png" alt="Apple 1 running a program in Integer BASIC" width="48%">
<br><sub>apple1</sub>
</p>

| Project | What | From | License |
| --- | --- | --- | --- |
| [ansi2kr](devel/ansi2kr/README.md) | ANSI C to K&R C converter for BDS C and MSX-C. Used by [cpm86-crossdev](https://github.com/tsupplis/cpm86-crossdev) | masakioba / upstream ansi2kr sources | BSD 2-Clause |
| [apple1](devel/apple1/README.md) | Apple 1 emulator with the Woz Monitor and Integer BASIC | Arthur Ferreira, Reinette; Steve Wozniak (ROMs) | MIT; ROM terms unspecified |
| [cpu](devel/cpu/README.md) | CPU tools: 80x86 (8080-to-8086 source translator), vcpm (V20 hardware 8080 emulator, CP/M-86 only, not safe with Concurrent OSes), z80 (software 8080/Z80 emulator) and cpuid (processor detection). Preferably use CP/M-86 OS [Kernel replacements](#kernel-replacements-for-vcpm-and-z80) | Harold V. McIntosh; Stephen Hunt; Pat Hester and Bill Earnest; Richard C. Leinecker and Kirk Lawrence | Mixed / Freeware |
| [figforth](devel/figforth/README.md) | Native fig-FORTH 1.0 with file-backed block storage | Thomas Newman / Charlie Krajewski, CP/M-86 adapter | Public domain; retain FIG credit |
| [focal](devel/focal/README.md) | FOCAL-81 interpretive language interpreter | Dave Conroy / Akira KIDA | Public domain |
| [patcher](devel/patcher/README.md) | Build a dedicated binary patch installer with expected-byte verification | PATCHER 1.0 (8-Jan-2001) | Public domain |
| [ratfor](devel/ratfor/README.md) | RATFOR v1.05 preprocessor — translates structured Fortran to standard Fortran 77; use `-u` for DR Fortran-77 compatible upper-case output. Used by [cpm86-crossdev](https://github.com/tsupplis/cpm86-crossdev) | Brian Gaeke / UofA Ratfor C sources | Public domain |
| [res86](devel/res86/README.md) | Interactive 8086 disassembler with symbols, comments and assembly listings. CP/M-86 CMD and COM images; hardened loading and annotation tables | RESOURCE / RES86 2.4, Christensen, Etienne and Earnest | Historical copyright; no explicit license grant found |
| [sprolog](devel/sprolog/README.md) | Small Prolog 2.0 interpreter. [User manual](devel/sprolog/MANUAL.md) | Henri de Feraudy | Public domain |
| [tinasm](devel/tinasm/README.md) | NASM Assembler (reduced) | Oscar Toledo G. | BSD 2-Clause |
| [tinybas](devel/tinybas/README.md) | Tiny BASIC interpreter | Classic Tiny BASIC sources | Public domain / Abandonware |
| [vtl2](devel/vtl2/README.md) | VTL-2 interpreter; regression test for the XLT86 CP/M-80→86 translator | MITS VTL-2 source, adapted for CP/M | Public domain / Abandonware |
| [xlisp](devel/xlisp/) | Lisp interpreter and runtime | David Betz | Public domain / Abandonware |
| [yacc](devel/yacc/) | YACC-compatible parser generator | RetroBSD / original yacc sources | BSD-style |
| [lex](devel/lex/README.md) | Native scanner generator for Aztec C, with a Lex and Yacc calculator example | Eric Schmidt / DiscoBSD | MIT, BSD-style parser skeleton |

### Comms

| Project | What | From | License |
| --- | --- | --- | --- |
| [kermit](comms/kermit/README.md) | Kermit-86 v2.9 file transfer, IBM PC/XT port (COM1/COM2, 8250 UART, interrupt-driven) | Columbia University Kermit-86 v2.9 | Public domain |
| [modem9](comms/modem9/README.md) | MODEM9 terminal and XMODEM-CRC file transfer, IBM PC COM2 | Irvin M. Hoff; Michael Mellinger, Bill Bolton, Dick Hill | Historical copyright notices; terms unspecified |
| [uudecode](comms/uucp/) | Decode a uuencoded file | BSD Unix uudecode | BSD 3-Clause |
| [uuencode](comms/uucp/) | Encode a binary file for mail transfer | BSD Unix uuencode | BSD 3-Clause |

### System

<p align="center">
<img src="images/filer.png" alt="filer" width="48%">
<img src="images/fv.png" alt="fv" width="48%">
<br><sub>filer (VFILER file manager) &nbsp;·&nbsp; fv (FileView hex/ASCII editor)</sub><br>
<img src="images/seemem.png" alt="SEEMEM memory browser" width="48%">
<img src="images/sweep.png" alt="sweep" width="48%">
<br><sub>seemem (memory browser) &nbsp;·&nbsp; sweep (full-screen file manager)</sub>
</p>

| Project | What | From | License |
| --- | --- | --- | --- |
| [arc86](system/arc/README.md) | Create, list and extract ARC archives (`arc86.cmd`, `marc86.cmd`); archives are interchangeable with the CP/M-86 Classic freeware `ARC86.CMD` | Unix ARC 5.21 / Howard Chu, from MSDOS ARC by Thom Henderson, SEA Sources (https://github.com/ani6al/arc) | GPL |
| [confview](system/confview/README.md) | PC configuration report with OS, processor, memory, display, drives and ports | Local CP/M-86 port of CONFVIEW | MIT |
| [disk7](system/disk7/README.md) | DISK7, a full-screen file manager, translated from CP/M-80 with XLT86 | Frank Gaudé | Non-commercial (© 1984) |
| [diskstat](system/diskstat/README.md) | DISKSTAT 1.2, display a disk drive's DPB, DPH and usage statistics (used / free blocks), translated from CP/M-80 with XLT86 | D. Powys-Lybbe, MML Systems (1983); 8086 conversion by John Elliott (2015) | Freeware / Abandonware |
| [du](system/du/README.md) | Raw CP/M disk inspector/editor | Ward Christensen; CP/M-86 adaptations by H. M. Van Tassell and others | Historical attribution; terms unspecified |
| [filer](system/filer/README.md) | VFILER, a full-screen file manager | ZCPR2 VFILER by Rich Conn, CP/M-86 translation by H. M. Van Tassell | Public domain / Abandonware |
| [frag](system/frag/README.md) | Read-only CP/M directory extents and allocation maps; rejects DOS/FAT volumes | FILE-EXT / Kelly Smith; Charlie Godet-Ceraolo | Historical attribution; terms unspecified |
| [fv](system/fv/README.md) | FileView, view and amend a file in hex and ASCII | Stephen Hunt | Public domain |
| [lbr](system/lbr/) | LU library (.LBR) tools: lu86 manages libraries; lbrdir lists members, lbrtype displays them, and delbr extracts them | lu86 / Stephen C. Hemminger, Bill Bolton; lbrdir/lbrtype by Charlie Godet-Ceraolo; delbr by Jeff Martin | Public domain / Abandonware |
| [page](system/page/README.md) | Small forward-only text pager with a plain [more] prompt | Bill Bolton; IBM adaptations by Kirk Lawrence | Copyright; terms unspecified |
| [sd](system/sd/README.md) | Super Directory: sorted sizes, user areas, library members and listing output | SD / D 4.8C2; Van Tassell, Ratoff and Petersen | Historical attribution; terms unspecified |
| [seemem](system/seemem/README.md) | Full-screen memory browser for CP/M-86 on the IBM PC | Frank Kotler and Kirk Lawrence | Freeware / Public domain |
| [setboot](system/setboot/README.md)| Active boot partition setter for CP/M-86, CCP/M-86 and DOS, also showing how to create a unique binary for both DOS and CP/M | Local | MIT |
| [sweep](system/sweep/README.md) | Teletype file browser/manager with tagged and verified copies across drives and user areas | New | MIT |
| [wash15](system/wash15/README.md) | WASH, a directory maintenance utility, translated from CP/M-80 with XLT86 | Michael J. Karas, Simon J. Ewins | Public domain, non-commercial |
| [xsq](system/xsq/README.md) | sq, usq and sqtype: squeeze, unsqueeze and display squeezed (.?Q?) files | Richard Greenlaw, with Dick Greenlaw, Chuck Forsberg and W. Earnest | Public domain / Abandonware |

### Unix

| Project | What | From | License |
| --- | --- | --- | --- |
| [awk](unix/awk/README.md) | Pattern scanning and report language, run from program files | Unix Seventh Edition / DiscoBSD | BSD 3-Clause |
| [banner](unix/banner/) | Print large-text banners | RetroBSD / Vadim Antonov, ported by Serge Vakulenko | Public domain |
| [comm](unix/comm/README.md) | Show the lines two sorted files share or lack, in three columns | BSD Unix / DiscoBSD | BSD 3-Clause |
| [crc](unix/crc/README.md) | Calculate 32-bit CRC checksums | RetroBSD / Gary S. Brown | BSD 3-Clause |
| [dc](unix/dc/README.md) | Arbitrary precision reverse Polish calculator | Plan 9 / Unix Research Edition | MIT |
| [diff](unix/diff/README.md) | Compare two files line by line | RetroBSD / BSD Unix | BSD 3-Clause |
| [grep](unix/grep/README.md) | Search text files for regular-expression matches | RetroBSD / DiscoBSD / Berkeley grep | BSD 3-Clause |
| [join](unix/join/README.md) | Join the lines of two sorted files on a common field | BSD Unix / DiscoBSD | BSD 3-Clause |
| [sed](unix/sed/README.md) | Edit text using scripts | RetroBSD / BSD Unix | BSD 3-Clause |
| [sort](unix/sort/README.md) | Sort lines, merge sorted files, or check order | BSD Unix / DiscoBSD | BSD 3-Clause |
| [tr](unix/tr/README.md) | Translate, delete, or squeeze characters | BSD Unix / DiscoBSD | BSD 3-Clause |
| [uniq](unix/uniq/README.md) | Filter or count adjacent duplicate lines | BSD Unix / DiscoBSD | BSD 3-Clause |

### Games

<p align="center">
<img src="images/foundry.png" alt="Foundry VGA gameplay" width="48%">
<img src="images/sokoban.png" alt="Sokoban VGA gameplay" width="48%">
<br><sub>foundry &nbsp;·&nbsp; sokoban</sub><br>
<img src="images/ladder.png" alt="Ladder gameplay on Easy Street" width="48%">
<img src="images/rogue_death.png" alt="Rogue death screen" width="48%">
<br><sub>ladder (Easy Street) &nbsp;·&nbsp; rogue (death screen)</sub><br>
<img src="images/spacewar.png" alt="Spacewar on VGA: the needle and the wedge among the stars" width="48%">
<img src="images/rubble.png" alt="Rubble on VGA: a ship in a field of rocks" width="48%">
<br><sub>spacewar &nbsp;·&nbsp; rubble</sub><br>
<img src="images/blackjak.png" alt="Blackjack VGA card table" width="48%">
<img src="images/rock.png" alt="Rock on VGA, cave 1" width="48%">
<br><sub>blackjak &nbsp;·&nbsp; rock</sub><br>
<img src="images/rogue.png" alt="Rogue dungeon level" width="48%">
<img src="images/trek.png" alt="Trek VGA screen: the sector, the gauges and the galaxy map" width="48%">
<br><sub>rogue &nbsp;·&nbsp; trek</sub><br>
<img src="images/sluice.png" alt="Sluice on VGA, level 1: the source, the board and the queue of pipes" width="48%">
<br><sub>sluice</sub>
</p>

| Project | What | From | License |
| --- | --- | --- | --- |
| [advent](games/advent/README.md) | Colossal Cave Adventure, the classic text exploration game | RetroBSD / DiscoBSD; C re-write by Jim Gillogly (1977) of the Crowther and Woods original | BSD 3-Clause |
| [blackjak](games/blackjak/README.md) | Blackjack with VGA, EGA, CGA, Hercules and text card tables, split hands, doubling and insurance | C implementation based on the house rules of a historical BASIC game | MIT |
| [foundry](games/foundry/README.md) | Falling-block puzzle with seven shapes, row clears, cursor keys and stamped VGA or CGA tiles | Original C game | MIT |
| [ladder](games/ladder/README.md) | Climb Easy Street and dodge rolling rocks in 640 × 200 EGA/VGA or monochrome CGA | Aztec C rewrite of Yahoo Software's Ladder | MIT |
| [life](games/life/README.md) | Conway's Game of Life for VT52 terminals, 20×60 grid | Kevin Boone, May 2021 | Public domain |
| [rock](games/rock/README.md) | Dig for gems under falling rocks in fifteen caves, in 16-color VGA or EGA, CGA or text, with loadable cave files | Original C game | MIT |
| [rubble](games/rubble/README.md) | Break up drifting rocks with a ship drawn in lines, on VGA, EGA, CGA or Hercules | Original C game | MIT |
| [sluice](games/sluice/README.md) | Lay pipes ahead of running water in twelve levels, in 16-color VGA or EGA, CGA or text, with loadable level files | Original C game | MIT |
| [spacewar](games/spacewar/README.md) | Two ships duel around a star with torpedoes, gravity and hyperspace, drawn in lines on VGA, EGA, CGA or Hercules | Aztec C port of Spacewar! 3.1 for the PDP-1 (1962) | MIT |
| [rogue](games/rogue/README.md) | Rogue 5.4, the classic dungeon exploration adventure | RetroBSD / DiscoBSD / Tim Stoehr | BSD 3-Clause |
| [sokoban](games/sokoban/README.md) | Sokoban with VGA tiles, CGA and VT52 display options | CP/M-80 C sources | Freeware / Copyright |
| [trek](games/trek/README.md) | Star Trek, the classic 1970s strategy game, on a graphics screen (VGA, EGA, CGA, Hercules) or the terminal: hunt down the Klingon fleet before the stardate deadline (C port of the BASIC original) | Classic Star Trek BASIC game | Public domain / Abandonware |

### Libraries

| Project | What | From | License |
| --- | --- | --- | --- |
| [dbf](libraries/dbf/) | Read, create and update dBASE III tables | Shapelib DBF routines, adapted for Aztec C | MIT |
| [expr](libraries/expr/) | Simple Expression Library and CLI | Lewis Van Winkle | zlib |
| [ndbm](libraries/ndbm/) | Hashed key/value database library (ndbm) with `keydb` CLI tool (add, get, del, list) | 2.11BSD ndbm by UC Berkeley | BSD |
| [pdcurses](libraries/curses/) | Text windows, keyboard input and screen updates for CP/M-86 | [pdcurses](https://pdcurses.org) | Public domain |
| [regexp](libraries/regexp/) | 8-bit ed-style regular expressions with captures and backreferences | Berkeley matcher | BSD 3-Clause |
| [uzlib](libraries/uzlib/) | Streaming raw DEFLATE decoder with a caller-sized history window | Joergen Ibsen and Paul Sokolovsky, uzlib | zlib |

## Build notes

The root Makefile builds the libraries first, then the programs that link them:

```sh
make
make libraries   # only the libraries, before building one program that links them
make test        # available automated suites and build checks; no PCE
make test-games-pce  # check game displays in disposable CP/M and Concurrent CP/M guests
make test-unix-pce   # run awk, comm and join in CP/M-86, Concurrent CP/M, Concurrent DOS and DOS Plus guests
make dist        # build the release ZIPs and floppy images in dist/
make cpm86test   # manual PCE session with Prod, System and Games disk 1
make clean
```

Projects live under the seven category directories listed above. Each project has its own Makefile,
which builds only that project; `make test` checks this. Shared headers and the prebuilt utility library live in the top-level `util/` directory.
Sources shared across categories live in `common/`, those shared by the `prod/` programs in
`prod/common/`. Each program links to the files it uses and compiles them with its own Makefile.
`make test` runs the projects listed in `TEST_SUBDIRS`, reports every failed suite,
and returns failure if any fail. Projects without runnable suites are excluded.
Archive round trips, multi-page binary database persistence, and XLISP behavior
are included. Each distribution archive or image replaces its previous version
only after its packaging step succeeds.
Suites run without a controlling terminal so emulators cannot alter the console.
EDLIN and RES86 exercise their shipped CMDs under emu2. Optional PCE tests cover
raw disk access, OS file behavior, and serial transfers.
Reference boot images are in `ref/`. IBM PC firmware is in `rom/`.
The build creates each 320 KiB data disk with `tools/pack_floppy_320.py` and
`mkfs.cpm`. The two boot stages in `ref/bootsect.bin` and `ref/loader.bin`
preserve the original data disk’s reserved track. After installing files in
logical track order, `tools/pack_floppy_order.py` converts the disk to physical order.

## Distribution images

`make dist` writes seven flat category ZIPs to `dist/`. Each contains the commands,
libraries, headers and runtime files shipped by that category. The eighth release archive, `disks.zip`,
contains all eleven 320 KiB floppy images listed below. The raw images are also
available in `dist/` for PCE. All floppy files are in CP/M user area 0.

| Category archive | Floppy images |
| --- | --- |
| `prod.zip` | `prod-1.img`, `prod-2.img` (Agenda and Outline) |
| `devel.zip` | `devel-1.img`, `devel-2.img` |
| `comms.zip` | `comms-1.img` |
| `system.zip` | `system-1.img` |
| `unix.zip` | `unix-1.img` |
| `games.zip` | `games-1.img`, `games-2.img` |
| `libs.zip` | `libs-1.img`, `libs-2.img` |

`make cpm86test` and `make ccpm86test` mount Prod disk 1 on B:, System on C: and Games
disk 1 on D:. The OS boots from A:.

## DOS 1.1 compatibility

| Category | Programs and components with DOS 1.x builds |
| --- | --- |
| Editor | `edix.com` (IBM PC BIOS keyboard and display) |
| Development | `focal.com`, `ratfor.com`, `tinybas.com` and its compiled BASIC examples |
| Communications | `uuencode.com`, `uudecode.com` |
| System | `setboot.com`, `multios.com` (optional OS detection example) |
| Unix tools | `banner.com`, `comm.com`, `crc.com`, `diff.com`, `grep.com`, `join.com`, `sed.com`, `sort.com`, `tr.com`, `uniq.com` |
| Games | `blackjak.com`, `trek.com`, `life.com` (80×24 VT52 terminal) |
| Libraries | `dbf.lib` with `dbfdemo.com`, `ndbm.lib` with `keydb.com`, `regexp.lib` with `redemo.com` |
| Game component | Sokoban’s file-backed resource reader (`resource.c`) is exercised by the DOS test program `tres.com`. |

From the repository root, `make test-edix-pce` runs the production editor on a copy of the PC DOS 1.1 reference disk.

## Cross-development environment

For a CP/M-86 cross-development setup, see:

- https://github.com/tsupplis/cpm86-crossdev
- https://github.com/tsupplis/pce-286


---

## Companion projects

| Project | Description |
|---------|-------------|
| [cpm86-kernel](https://github.com/tsupplis/cpm86-kernel)     | CP/M-86 1.1 distribution rebuilt from patched and reconstituted sources |
| [cpm80-kernel](https://github.com/tsupplis/cpm80-kernel)     | CP/M-80 2.2 distribution for v20 rebuilt from patched and reconstituted sources |
| [ccpm86-kernel](https://github.com/tsupplis/ccpm86-kernel)         | CCP/M-86 3.1 distribution rebuilt from patched and reconstituted sources |
| [cdos41-kernel](https://github.com/tsupplis/cdos41-kernel)         | Concurrent DOS 4.1 distribution rebuilt from patched and reconstituted sources |
| [cpm86-speedstart](https://github.com/tsupplis/cpm86-speedstart)     | CP/M-86 speedstart example and reconstituted sources |
| [cpm86-crossdev](https://github.com/tsupplis/cpm86-crossdev) | Unix CP/M-86 cross development project (compilers, emulation and tools) |
| [cpm86-hacking](https://github.com/tsupplis/cpm86-hacking)   | CP/M-86 miscellaneous tools and PCE emulator helpers |
| [cpm86-cmdtools](https://github.com/tsupplis/cpm86-cmdtools) | CP/M-86 `.cmd` file manipulation tools |
| [cpm86-ports](https://github.com/tsupplis/cpm86-ports)       | CP/M-86 application ports in C and assembler |
| [cpm86-vi](https://github.com/tsupplis/cpm86-vi)             | STevie vi port for CP/M-86 and PC-DOS |
| [cpm86-msbasic](https://github.com/tsupplis/cpm86-msbasic)   | A recreaction of msbasic-86 for CP/M-86 and PC-DOS 1.1 from gwbasic sources |
| [cpm86-menu](https://github.com/tsupplis/cpm86-menu)   | A submit replacement and a menu system for submit orchestration for CP/M-86 1.1 |
| [cpm86-make](https://github.com/tsupplis/cpm86-make)   | A simple submit based make tool for CP/M-86 |
| [pcdos11-hacking](https://github.com/tsupplis/pcdos11-hacking) | PC-DOS 1.1 distribution, tools and notes |
| [msdos40-kernel](https://github.com/tsupplis/msdos40-kernel) | MS-DOS 4.0 distribution, tools and notes |

---

## License

The whole repository is as public domain. [License](LICENSE.md) unless specified otherwise in a subdirectory.

