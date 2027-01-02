# SETBOOT: active partition selector

SETBOOT lists the primary partitions of a hard disk and makes one active. It
runs on DOS (`setboot.com`), CP/M-86 1.1 and CCP/M-86 3.1 (`setboot.cmd`) on an
IBM PC compatible. Any other CP/M system gets a message and no disk access.

    SETBOOT [disk:] [partition] [/WB | /CB]      DOS
    SETBOOT [disk:] [partition] [WB] or [CB]     CP/M

- `disk:` is the physical disk, 1 to 128; the default is 1.
- `partition` is the primary slot, 1 to 4. Without it SETBOOT only lists.
- `WB` and `CB` restart the PC, warm or cold, after the partition is active.

Only the four boot flags change. SETBOOT checks the whole table before writing
and compares the sector afterwards. Extended partitions are listed but cannot
be activated.

Build with `make`. `make test` checks both files, the argument errors and the
system check under emu2. It does not write a disk.

# MULTIOS: minimal DOS / CP/M-86 launch detector

Build with `make multios`. This uses MASM 1.10 and the existing crossdev
commands. Run `multios.com` on DOS or `multios.cmd` on CP/M-86. The two files
contain identical program bytes; the CMD has an 8080-model header and an
entry point of 0100h.

Output is one line:

    Hello world - DOS

or:

    Hello world - CP/M-86

`detect_os` returns AL=0 for DOS or AL=1 for CP/M-86. An unknown layout
traps through INT 2h. It checks the original DS before changing it. MULTIOS
installs a private 512-byte stack before calling the detector.

The assumptions are a DOS COM load or a CP/M-86 8080-model CMD load, on an
IBM PC compatible. Checks are:

1. Entry DS equals CS.
2. The prefix matches: DOS has CD 20 at offset 0; a CP/M 8080 base page
   has 01 at offset 5 and its code-group segment equals CS at offset 3.
3. On the recognized CP/M side only, the INT E0h vector must be nonnull,
   then BDOS function 12 is called. Every BDOS call preserves ES.

ES is not required to equal CS at entry, and SS may differ from CS. The
BDOS wrapper saves only ES: its callers do not need other registers saved.
The detector promises AL as its result and preservation of ES; main sets
DS back to CS afterwards. DOS calls are inline, without a save-all wrapper.

These are structural checks and a call in the recognized BDOS context.
A nonnull vector alone is not proof that an API exists, and a version call
has no universal success signature. No exact returned version is required.
DOS CALL-5 details are not required to match one implementation.

The result describes the launch interface. It does not identify DOS Plus,
Concurrent DOS, or another host that supplies compatibility interfaces.
There is no probe of INT E0h on the DOS side, and no disk access or reboot.

An unknown layout invokes the NMI handler using the software instruction
INT 2h. If the handler returns, the program traps again. There is no error
message, guessed OS exit, or loader-stack recovery.

MASM 1.10 builds without errors or assembler warnings. The linker warning
about no EXE stack segment is expected: this COM sets its own SS:SP.
Both files have run on emu2's 8086 CPU, including the CMD with memory
initially filled with FFh and compatibility version 2.2. Payload equality
has been checked. Actual OS and hybrid-system testing remains collaborative.
