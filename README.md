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
| microsoft basic | msbasic | [CP/M-86 MS-BASIC](https://github.com/tsupplis/cpm86-msbasic) |
| vedit editor | vedit | [VEDIT Project](https://github.com/johnsonjh/VEDIT) |

Ancillary goals:
- They also expose some practices of CP/M-80 to CP/M-86 translation.
- The following development tools are used and demonstrated: xlt-86, aztec acc 4.2/4.3, am86, rasm86, nasm, masm, turbo pascal 3.0 (as a cli) 
- This project is also used as a soak testing and source for [CP/M-86 Cross Developement Environment] (https://github.com/tsupplis/cpm86-crossdev] ...

<p align="center">
<img src="images/filer.png" alt="filer" width="48%">
<img src="images/fv.png" alt="fv" width="48%">
<br><sub>filer (VFILER file manager) &nbsp;·&nbsp; fv (FileView hex/ASCII editor)</sub><br>
<img src="images/seemem.png" alt="seemem" width="48%">
<img src="images/sokoban.png" alt="sokoban" width="48%">
<br><sub>seemem (memory browser) &nbsp;·&nbsp; sokoban</sub><br>
<img src="images/xlisp.png" alt="xlisp" width="48%">
<img src="images/disk7.png" alt="disk7" width="48%">
<br><sub>xlisp &nbsp;·&nbsp; disk7 (DISK7 full-screen file manager)</sub>
</p>

## Included projects

### Unix-like tools

| Project | What | From | License |
| --- | --- | --- | --- |
| [banner](banner/) | Print large-text banners | RetroBSD / Vadim Antonov, ported by Serge Vakulenko | Public domain |
| [crc](crc/README.md) | Calculate 32-bit CRC checksums | RetroBSD / Gary S. Brown | BSD 3-Clause |
| [dc](dc/README.md) | Arbitrary precision reverse Polish calculator | Plan 9 / Unix Research Edition | MIT |
| [diff](diff/README.md) | Compare two files line by line | RetroBSD / BSD Unix | BSD 3-Clause |
| [grep](grep/README.md) | Search text files for regular-expression matches | RetroBSD / DiscoBSD / Berkeley grep | BSD 3-Clause |
| [edix](edix/README.md) | VT52 text editor with undo, search, replace, clipboard and kernel-aware file lengths | Salvatore Sanfilippo (antirez) Kilo | BSD 2-Clause |
| [sed](sed/README.md) | Edit text using scripts | RetroBSD / BSD Unix | BSD 3-Clause |
| [sort](sort/README.md) | Sort lines, merge sorted files, or check order | BSD Unix / DiscoBSD | BSD 3-Clause |
| [tr](tr/README.md) | Translate, delete, or squeeze characters | BSD Unix / DiscoBSD | BSD 3-Clause |
| [uniq](uniq/README.md) | Filter or count adjacent duplicate lines | BSD Unix / DiscoBSD | BSD 3-Clause |
| [uudecode](uucp/) | Decode a uuencoded file | BSD Unix uudecode | BSD 3-Clause |
| [uuencode](uucp/) | Encode a binary file for mail transfer | BSD Unix uuencode | BSD 3-Clause |


### CP/M-80 culture

| Project | What | From | License |
| --- | --- | --- | --- |
| [arc86](arc/README.md) | Create, list and extract ARC archives (`arc86.cmd`, `marc86.cmd`); archives are interchangeable with the CP/M-86 Classic freeware `ARC86.CMD` | Unix ARC 5.21 / Howard Chu, from MSDOS ARC by Thom Henderson, SEA Sources (https://github.com/ani6al/arc) | GPL |
| [disk7](disk7/README.md) | DISK7, a full-screen file manager, translated from CP/M-80 with XLT86 | Frank Gaudé | Non-commercial (© 1984) |
| [Sweep](sweep/README.md) | Teletype file browser with tagged and verified copies across drives and user areas | - | MIT |
| [diskstat](diskstat/README.md) | DISKSTAT 1.2, display a disk drive's DPB, DPH and usage statistics (used / free blocks), translated from CP/M-80 with XLT86 | D. Powys-Lybbe, MML Systems (1983); 8086 conversion by John Elliott (2015) | Freeware / Abandonware |
| [du](du/README.md) | Raw CP/M disk inspector/editor | Ward Christensen; CP/M-86 adaptations by H. M. Van Tassell and others | Historical attribution; terms unspecified |
| [filer](filer/README.md) | VFILER, a full-screen file manager | ZCPR2 VFILER by Rich Conn, CP/M-86 translation by H. M. Van Tassell | Public domain / Abandonware |
| [frag](frag/README.md) | Read-only CP/M directory extents and allocation maps; rejects DOS/FAT volumes | FILE-EXT / Kelly Smith; Charlie Godet-Ceraolo | Historical attribution; terms unspecified |
| [fv](fv/README.md) | FileView, view and amend a file in hex and ASCII | Stephen Hunt | Public domain |
| [lbr](lbr/) | LU library (.LBR) tools: lu86 manages libraries; lbrdir lists members, lbrtype displays them, and delbr extracts them | lu86 / Stephen C. Hemminger, Bill Bolton; lbrdir/lbrtype by Charlie Godet-Ceraolo; delbr by Jeff Martin | Public domain / Abandonware |
| [modem9](modem9/README.md) | MODEM9 terminal and XMODEM-CRC file transfer, IBM PC COM2 | Irvin M. Hoff; Michael Mellinger, Bill Bolton, Dick Hill | Historical copyright notices; terms unspecified |
| [page](page/README.md) | Small forward-only text pager with a plain [more] prompt | Bill Bolton; IBM adaptations by Kirk Lawrence | Copyright; terms unspecified |
| [sd](sd/README.md) | Super Directory: sorted sizes, user areas, library members and listing output | SD / D 4.8C2; Van Tassell, Ratoff and Petersen | Historical attribution; terms unspecified |
| [seemem](seemem/README.md) | Full-screen memory browser for CP/M-86 on the IBM PC | Frank Kotler and Kirk Lawrence | Freeware / Public domain |
| [wash15](wash15/README.md) | WASH, a directory maintenance utility, translated from CP/M-80 with XLT86 | Michael J. Karas, Simon J. Ewins | Public domain, non-commercial |
| [xsq](xsq/README.md) | sq, usq and sqtype: squeeze, unsqueeze and display squeezed (.?Q?) files | Richard Greenlaw, with Dick Greenlaw, Chuck Forsberg and W. Earnest | Public domain / Abandonware |
| [kermit](kermit/README.md) | Kermit-86 v2.9 file transfer, IBM PC/XT port (COM1/COM2, 8250 UART, interrupt-driven) | Columbia University Kermit-86 v2.9 | Public domain |
| [setboot](setboot/README.md)| Active boot partition setter for CP/M-86, CCP/M-86 and DOS, also showing how to create a unique binary for both DOS and CP/M | Local | MIT |


### Productivity

| Project | What | From | License |
| --- | --- | --- |
| [Sheet](sheet/README.md) | Interactive spreadsheet with formulas and SYLK files | Aztec C for CP/M-86 | - | MIT |

### Games

| Project | What | From | License |
| --- | --- | --- | --- |
| [advent](advent/README.md) | Colossal Cave Adventure, the classic text exploration game | RetroBSD / DiscoBSD; C re-write by Jim Gillogly (1977) of the Crowther and Woods original | BSD 3-Clause |
| [blackjak](blackjak/README.md) | Blackjack with CP437 cards, suit colors on CP/M-86, and split, double and insurance bets | C implementation based on the house rules of a historical BASIC game | MIT |
| [foundry](foundry/README.md) | Falling-block puzzle with seven shapes, row clears, cursor keys and CP437 color tiles | Original C game | MIT |
| [ladder](ladder/README.md) | ASCII platform game: climb ladders, dodge falling rocks and collect treasure | Turbo Pascal rewrite of Yahoo Software's Ladder | GPL-2.0-or-later |
| [life](life/README.md) | Conway's Game of Life for VT52 terminals, 20×60 grid | Kevin Boone, May 2021 | Public domain |
| [rogue](rogue/README.md) | Rogue 5.4, the classic dungeon exploration adventure | RetroBSD / DiscoBSD / Tim Stoehr | BSD 3-Clause |
| [sokoban](sokoban/README.md) | Sokoban puzzle game for VT52 terminals | CP/M-80 C sources | Freeware / Copyright |
| [trek](trek/README.md) | Star Trek, the classic 1970s text-mode strategy game: hunt down the Klingon fleet before the stardate deadline (C port of the BASIC original) | Classic Star Trek BASIC game | Public domain / Abandonware |


### Development tools and interpreters

| Project | What | From | License | Notes |
| --- | --- | --- | --- | --- |
| [tinasm](tinasm/README.md) | NASM Assembler (reduced) | Oscar Toledo G. | BSD 2-Clause | |
| [ansi2kr](ansi2kr/README.md) | ANSI C to K&R C converter for BDS C and MSX-C | masakioba / upstream ansi2kr sources | BSD 2-Clause | Used by [cpm86-crossdev](https://github.com/tsupplis/cpm86-crossdev) |
| [cpu](cpu/README.md) | CPU tools: 80x86 (8080-to-8086 source translator), vcpm (V20 hardware 8080 emulator, CP/M-86 only, not safe with Concurrent OSes), z80 (software 8080/Z80 emulator) and cpuid (processor detection) | Harold V. McIntosh; Stephen Hunt; Pat Hester and Bill Earnest; Richard C. Leinecker and Kirk Lawrence | Mixed / Freeware | Preferably use CP/M-86 OS [Kernel replacements](#kernel-replacements-for-vcpm-and-z80) |
| [figforth](figforth/README.md) | Native fig-FORTH 1.0 with file-backed block storage | Thomas Newman / Charlie Krajewski, CP/M-86 adapter | Public domain; retain FIG credit | |
| [focal](focal/README.md) | FOCAL-81 interpretive language interpreter | Dave Conroy / Akira KIDA | Public domain | |
| [patcher](patcher/README.md) | Build a dedicated binary patch installer with expected-byte verification | PATCHER 1.0 (8-Jan-2001) | Public domain | |
| [ratfor](ratfor/README.md) | RATFOR v1.05 preprocessor — translates structured Fortran to standard Fortran 77; use `-u` for DR Fortran-77 compatible upper-case output | Brian Gaeke / UofA Ratfor C sources | Public domain | Used by [cpm86-crossdev](https://github.com/tsupplis/cpm86-crossdev) |
| [res86](res86/README.md) | Interactive 8086 disassembler with symbols, comments and assembly listings | RESOURCE / RES86 2.4, Christensen, Etienne and Earnest | Historical copyright; no explicit license grant found | CP/M-86 CMD and COM images; hardened loading and annotation tables |
| [tinybas](tinybas/README.md) | Tiny BASIC interpreter | Classic Tiny BASIC sources | Public domain / Abandonware | |
| [xlisp](xlisp/) | Lisp interpreter and runtime | David Betz | Public domain / Abandonware | |
| [yacc](yacc/) | YACC-compatible parser generator | RetroBSD / original yacc sources | BSD-style | |

#### Kernel replacements for VCPM and Z80

All three distributions ship `RUNZ80 NAME.COM` as a replacement for `Z80.CMD`. It runs CP/M 2.2 programs with 8080 or Z80 instructions in software, including on an Intel 8086 or 8088. The performances of RUNZ80 are equivalent to Z80.CMD with a 62K TPA instead of 48K and pass full documented and undocumented Z80 regression testing.

For 8080 programs on a NEC V20/V30, the replacement for `VCPM.CMD` uses the CPU's 8080 mode. It is to be noted that VCPM.CMD is not safe on concurrent OSes as V20 switch to 8080 mode is not reetrant.

| Distribution | How to launch |
| --- | --- |
| [CP/M-86](https://github.com/tsupplis/cpm86-kernel) | Boot the experimental PC kernel (`cpmexp.sys`) and type `NAME` at the CCP prompt to run `NAME.COM`. |
| [Concurrent CP/M-86](https://github.com/tsupplis/ccpm86-kernel) | Type `NAME.COM` in native TMP, or use `RUN80 NAME.COM` in either native TMP or PC-MODE. |
| [Concurrent DOS 4.1](https://github.com/tsupplis/cdos41-kernel) | Use `RUN80 NAME.COM`. A bare `.COM` name launches a DOS program. |

### Libraries

| Project | What | From | License |
| --- | --- | --- | --- |
| [ndbm](ndbm/) | Hashed key/value database library (ndbm) with `keydb` CLI tool (add, get, del, list) | 2.11BSD ndbm by UC Berkeley | BSD |
| [expr](expr/) | Simple Expression Library and CLI | Lewis Van Winkle | zlib |

### Archeology

| Project | What | From | License |
| --- | --- | --- | --- |
| [edlin](edlin/README.md) | Edlin line editor port from PC DOS 1.1 | Microsoft sources | MIT |
| [vtl2](vtl2/README.md) | VTL-2 interpreter; regression test for the XLT86 CP/M-80→86 translator | MITS VTL-2 source, adapted for CP/M | Public domain / Abandonware |

## Build notes

The root Makefile builds the subprojects in order:

```sh
make
make test        # available automated suites and build checks; no PCE
make dist        # build ports.zip and disks.zip
make cpm86test   # manual PCE session with the first three images
make clean
```

Each subdirectory typically contains its own Makefile and CP/M or DOS build artifacts.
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

`make dist` produces `ports.zip` with the CP/M programs and companion files, and
`disks.zip` with the same files on five 320 KiB CP/M-86 floppy images. The
build also leaves each image in the repository as `cpmtest1.img` through
`cpmtest5.img`. All files are in CP/M user area 0.

| Image in disks.zip | Projects | Companion files |
| --- | --- | --- |
| `ports1.img` | filer, lbr, fv, seemem, disk7, wash15, xsq, uucp, grep, sed, diff, ndbm, life, kermit, crc, banner, tr, uniq, sort, dc | NDBM header and library |
| `ports2.img` | tinybas, xlisp, vtl2, ratfor, diskstat, sokoban, edlin, advent | BASIC, Lisp, VTL and RATFOR examples, plus `ADVENT.DAT` |
| `ports3.img` | trek, expr, edix, arc, rogue, cpu, ladder, patcher, page, frag | TinyExpr header and library, Rogue overlays, `LADDER.DAT` and the CPU emulator sample `VER.COM` |
| `ports4.img` | focal, setboot, yacc, ansi2kr, res86, sd, du | FOCAL examples `QUEENS.FOC` and `SIEVE.FOC` |
| `ports5.img` | tinasm, figforth, modem9, blackjak, foundry, sheet, sweep | fig-FORTH screens in `DEMO.BLK`, Sheet examples in `BUDGET.SLK` and `WEEKLY.SLK` |

## Cross-development environment

For a CP/M-86 cross-development setup, see:

https://github.com/tsupplis/cpm86-crossdev

## Notes

This repository is mainly a collection of historical software ports and adaptations, not a single monolithic application. Licensing remains mixed because each project keeps its own original upstream terms where applicable.

## Summary

The goal of this collection is to keep small classic programming tools usable in a CP/M-86 environment, while preserving the original source material and the spirit of the original software.

--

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

--

## License

The whole repository is as public domain. [License](LICENSE.md) unless specified otherwise in a subdirectory.

