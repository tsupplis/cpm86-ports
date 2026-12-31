"""Replay the CP/M-86 VT52 output of a program and return what the user sees."""

import re

ROWS, COLUMNS = 24, 80
BLANK = (" ", "@")
TOKEN = re.compile(rb"\x1bY(.)(.)|\x1b[bc](.)|\x1b([^Ybc])|(.)", re.S)


class Screen:
    """One stable screen. text holds 24 rows without trailing blanks. colors
    holds the 80 background colour letters of each row."""

    def __init__(self, cells):
        self.text = ["".join(cell[0] for cell in row).rstrip() for row in cells]
        self.colors = ["".join(cell[1] for cell in row) for row in cells]

    def __eq__(self, other):
        return (self.text, self.colors) == (other.text, other.colors)


def screens(output):
    """Return a Screen for each point where the program shows the cursor to
    wait for a key. Reject unknown controls and writes off the screen."""
    cells = [[BLANK] * COLUMNS for _ in range(ROWS)]
    row = column = 0
    color, result = "@", []
    for match in TOKEN.finditer(output):
        y, x, attribute, control, char = match.groups()
        if y:
            row, column = y[0] - 32, x[0] - 32
            assert 0 <= row < ROWS and 0 <= column < COLUMNS, (row, column)
        elif attribute:
            if match[0][1:2] == b"c":
                color = attribute.decode("ascii")
        elif control in (b"e", b"m"):
            result.append(Screen(cells))
        elif control == b"E":
            cells = [[BLANK] * COLUMNS for _ in range(ROWS)]
            row = column = 0
        elif control == b"K":
            cells[row][column:] = [(" ", color)] * (COLUMNS - column)
        elif control == b"L":
            cells.insert(row, [BLANK] * COLUMNS)
            cells.pop()
        elif control == b"M":
            cells.pop(row)
            cells.append([BLANK] * COLUMNS)
        elif char == b"\r":
            column = 0
        elif char == b"\n":
            if row == ROWS - 1:
                cells.pop(0)
                cells.append([BLANK] * COLUMNS)
            else:
                row += 1
        elif char == b"\b":
            column = max(0, column - 1)
        elif char and char >= b" ":
            assert column < COLUMNS, ("write past column 80", row, char)
            cells[row][column] = (char.decode("latin1"), color)
            column += 1
        else:
            assert match[0] in (b"\a", b"\x1bf", b"\x1bn", b"\x1bv", b"\x1bw"), match[0]
    return result
