# CONFVIEW for CP/M-86

Run `CONFVIEW` or `B:CONFVIEW` for a two-column PC configuration report.
The command writes plain text and returns to the prompt without waiting
for a key. Only `CONFVIEW.CMD` is needed on the target disk.

## Reading the report

- **Operating System** gives the product release. **BDOS Version** gives
  the interface version, for example 2.2 under CP/M-86 1.1.
- **Command Processor** identifies the actual TMP or PCTMP ancestor and
  console number. **Personality** shows Native or PC-MODE. These fields
  use the process descriptor layout of Concurrent CP/M 3.1 and Concurrent
  DOS 3.2 and 4.1. They are omitted on DOS XM 6.2.
- **816** means a NEC V20/V30 with an enabled resident 8080 bridge.
  The expanded single-user PC kernel has no public bridge query. CONFVIEW
  checks the known INIT816 signature and its live enable byte. The
  Concurrent 3.1 and 4.1 kernels expose the flag at SYSDAT offset 009Ah.
  Unrecognized kernels retain their ordinary product name.
- **Base Memory** is conventional RAM reported by the BIOS data area.
- **Free Memory** estimates the total conventional memory free after
  CONFVIEW exits, including its private allocation. **Usable** is the
  largest contiguous run available to a new command, capped by the
  Concurrent **Process Limit**. All figures round down to whole KiB.
  For example, CDOS 4.1 can have 437K free with a 256K process limit.
  Code, data and stack all count against that limit.
- CONFVIEW reads the PC CP/M-86 1.1 region table or the Concurrent 3.1,
  3.2, 4.1 and XM 6.2 memory descriptors without reserving memory.
  Other tasks can change the snapshot. On single-user systems without
  a recognized table, **Largest Now** shows the largest block while
  CONFVIEW is running. Unsupported Concurrent layouts omit the estimate.
- **Logged Drives** lists the current BDOS login vector. It does not
  select drives or test removable media. Physical drive numbers are
  BIOS ordinals and can differ from CP/M drive letters.
- **ROM BIOS**, **BIOS Date**, processor, equipment and port addresses
  come from the PC ROM, CPU instructions and BIOS data area. The vendor
  is a signature match. A game port alone does not establish that a
  controller is attached.

## Platform limits

Single-user CP/M-86 1.1 can query the BIOS for the display, disk geometry,
CMOS clock and extended RAM. VGA memory requires a successful VBE query.
EGA compatibility data on VGA cannot establish the installed RAM.

Concurrent commands never issue these BIOS interrupts. On Concurrent
CP/M 3.1 and Concurrent DOS 4.1 the viewer asks XIOS for color graphics
capabilities through util.lib. An unconfirmed display is omitted.
No DOS memory manager, mouse driver or direct joystick probe is used.
The viewer omits unavailable fields.

## Build and verification

Run `make` here with Aztec C 4.3. The build uses the ports copy of
`util.lib`. The System distribution includes the resulting command.

- `make test` checks the report under three emu2 BDOS versions.
- `make test-pce` boots private disks for the five reference OS images.
  It also checks CGA and EGA on both CP/M-86 and Concurrent CP/M-86.
  A second run on CDOS 4.1 reduces the private CMD copy's data allocation
  to verify that the reported memory budget remains unchanged.
  At 4.77 MHz, the report for an unknown BIOS must take less than 10 seconds.
- `python3 -B testpce.py --nec` adds six VGA boots on PCE with V20/V30
  support. Each guest must announce 8080 emulation before the test checks
  the processor, system name and return to the shell.
