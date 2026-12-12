"""Run EXPR and its evaluator tests with a private emulator keyboard."""

import fcntl
import os
import pty
import subprocess
import termios


def attach_keyboard():
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


def run(*args, capture=False):
    # emu2 periodically polls /dev/tty even during noninteractive calculations.
    master, slave = pty.openpty()
    try:
        return subprocess.run(
            ["emu2", *args], stdin=slave, preexec_fn=attach_keyboard,
            stdout=subprocess.PIPE if capture else None,
            check=True, timeout=30, text=True,
        ).stdout
    finally:
        os.close(slave)
        os.close(master)


if __name__ == "__main__":
    result = run("expr.cmd", "-e", "sqrt(81)+2^3", capture=True)
    assert result.strip() == "17.0000", result
    run("expl.cmd")
    run("expl2.cmd", "45+sqrt(34)")
    run("expl3.cmd")
    run("smoke.cmd")
    run("reg.cmd")
