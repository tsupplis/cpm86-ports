"""Run EXPR and its evaluator tests with a private emulator keyboard."""

import fcntl
import os
import pty
import subprocess
import termios


def attach_keyboard():
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


def check(wanted, *args):
    """Run a program, whose output must contain wanted."""
    # emu2 periodically polls /dev/tty even during noninteractive calculations.
    master, slave = pty.openpty()
    try:
        text = subprocess.run(
            ["emu2", *args], stdin=slave, preexec_fn=attach_keyboard,
            stdout=subprocess.PIPE, check=True, timeout=30, text=True,
        ).stdout
    finally:
        os.close(slave)
        os.close(master)
    assert wanted in text, (args, text[-2000:])
    print("PASS", *args)


if __name__ == "__main__":
    check("17.0000", "expr.cmd", "-e", "sqrt(81)+2^3")
    check("15.198684", "expl.cmd")
    check("50.830952", "expl2.cmd", "45+sqrt(34)")
    check("11.000000", "expl3.cmd")
    check("ALL TESTS PASSED", "smoke.cmd")
    check("MATH EDGE PASS", "reg.cmd")
