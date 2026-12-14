# AGENDA for CP/M-86

Run `AGENDA` for a new organizer or `AGENDA DEMO.AGD` to explore a flight
operations schedule. Both files are on `prod-2.img`. Only `AGENDA.CMD` is
needed to create your own agenda.

A new agenda starts on the system date. If the clock is unavailable,
AGENDA displays a warning and starts at January 1, 1984. Opening a populated
file selects its earliest date. Press **Y** to go to today or **/** to
enter another date. Dates use YYYY-MM-DD and times use the 24-hour clock.

## Try it

1. Run `AGENDA`. Press **/**, enter `1984-02-29` and press Enter.
2. Press **A**, enter `09:30`, press Enter, type `Crew briefing` and press
   Enter again. Day view selects the new appointment.
3. Press **R**, enter `1984-03-01` and press Enter twice to keep the time.
4. Press **T**, enter `1`, press Enter, type `Call operations` and press
   Enter. Press Space to complete the task. Use **N** to add a note.
5. Press **S** and enter `PLAN.AGD`. Press **Q**, then run `AGENDA PLAN.AGD`.
   Press **D** to see March 1 and **E** to export it to `DAY.TXT`.

## Keyboard reference

Commands accept either case. In the bottom-line editor use Left, Right,
Home, End, Backspace and Delete. Enter accepts the current field. Esc
cancels the whole edit, including any fields already entered.

| Key | Action |
| --- | --- |
| M, D, V | Month calendar, daily schedule, all tasks |
| Tab | Cycle through the three views |
| /, Y | Go to a date, go to today |
| Left, Right | Previous or next day. From Tasks these open Day |
| Up / K, Down / J | Previous or next week in Month, previous or next entry in lists |
| PgUp, PgDn | Previous or next month, or one page in a list |
| Home, End | First or last day of the month, or first or last list item |
| Enter | Open the highlighted day in Month, edit the selected entry in lists |
| A, N, T | Add an appointment, note or task on the selected date |
| R | Reschedule the selected entry. An appointment also offers its current time for editing |
| Space | Complete or reopen a selected task |
| X | Delete the selected entry after confirmation with Y |
| Z | Undo the last change, including a deletion or reschedule |
| F, G | Search descriptions across all dates, repeat with wraparound |
| O | Open another agenda after saving current changes |
| S, W | Save the agenda, save under a new name |
| E | Export the selected day to a new plain text file |
| ?, Q | Show help, quit with confirmation for unsaved changes |

Month marks occupied days with an asterisk. A trailing `>` in the preview
means the description continues in Day. The title bar shows the total
number of entries and an asterisk for unsaved changes.

Day lists appointments by time, then notes, then tasks by priority.
Equal times and priorities retain insertion order. Tasks are due on their
entry date. **P1** is highest and **P3** lowest. The Tasks view includes
completed items and selects the first task on or after the current date
when possible. Selecting a task also selects its due date for export.
The daily export includes all entries on that date, even on other pages.

## Files and recovery

Use a CP/M 8.3 filename, optionally prefixed by a drive. Native files use
`.AGD` and daily exports use `.TXT`. Save As and Export require unused
names. Save checks the current file's size and CRC before replacing it.
If another program has changed the file, use **W** to save a separate copy.

Leave room for a temporary file on the same drive. If replacement or
cleanup fails, record the recovery filenames shown on screen before
continuing. A failed open leaves the current agenda intact. Opening another
file clears undo. Changes are held in memory until saved.

An agenda holds 200 entries with up to 60 printable ASCII characters each.
The calendar supports Gregorian dates from year 0001 through 9999.
The native format is line-oriented ASCII with CRLF endings.

```text
AGENDA 1
1984-03-01 A 09:30 Crew briefing
1984-03-01 N ----- Meet in room 2
1984-03-01 T 11--- Call operations
END
```

Each entry has a ten-character date, one type letter, a five-character
detail field and a nonempty description, separated by single spaces.
Appointments use HH:MM and notes use five dashes. A task stores priority
1–3, then 0 for open or 1 for complete, then three dashes. The final
`END` line is required. The reader accepts LF, CP/M Ctrl-Z and trailing
zero padding on 128-byte records.

## Build and verification

Run `make` here with Aztec C 4.3 and the ports copy of `util.lib`.
The program uses integer arithmetic and the VT52 console. Calendar
arithmetic and entry ordering are independent of terminal and clock I/O.

- `make test` exercises the compiled command on disposable emu2 drives.
- `make test-pce` checks keyboard navigation, task completion, save and
  reopen on the five reference OS images using private PCE disks.

The console decoder, editor and file replacement routines are local
adaptations of OUTLINE's MIT-licensed code. See [LICENSE.md](LICENSE.md).
