#!/usr/bin/env python3
"""Run automated subproject suites without exposing the user's terminal."""
import argparse
from contextlib import contextmanager
import fcntl
import os
from pathlib import Path
import pty
import signal
import subprocess
import termios
import time
import tty

REPO_ROOT = Path(__file__).resolve().parent.parent


@contextmanager
def suite_process(make, project):
    """Keep stdin at EOF but provide a private /dev/tty for emu2 and guest compilers."""
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        attrs = termios.tcgetattr(slave)
        attrs[6][termios.VMIN] = 0
        termios.tcsetattr(slave, termios.TCSANOW, attrs)

        def attach_console():
            os.setsid()
            fcntl.ioctl(slave, termios.TIOCSCTTY, 0)
            os.close(slave)

        with subprocess.Popen(
            [make, '-C', str(REPO_ROOT / project), 'test'],
            stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            pass_fds=(slave,), preexec_fn=attach_console,
            env=dict(os.environ, CPM86_TEST_CONSOLE='1'),
            text=True, errors='replace',
        ) as proc:
            try:
                yield proc
            finally:
                if proc.poll() is None:
                    stop_suite(proc)
    finally:
        os.close(slave)
        os.close(master)


def stop_suite(proc):
    """Stop the whole detached suite, including emulator/compiler children."""
    try:
        os.killpg(proc.pid, signal.SIGTERM)
    except ProcessLookupError:
        pass
    try:
        proc.wait(timeout=2)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        proc.wait()


def interrupted(signum, frame):
    raise KeyboardInterrupt


def main():
    signal.signal(signal.SIGTERM, interrupted)
    signal.signal(signal.SIGHUP, interrupted)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--make', default='make', help='make executable')
    parser.add_argument('projects', nargs='+', help='subprojects with automated tests')
    args = parser.parse_args()
    failed = []
    total = len(args.projects)
    for index, project in enumerate(args.projects, 1):
        print(f"== {project} ({index}/{total}) ==", flush=True)
        started = time.monotonic()
        try:
            with suite_process(args.make, project) as proc:
                for line in proc.stdout:
                    print(line, end='', flush=True)
                status = proc.wait()
        except KeyboardInterrupt:
            return 130
        if status:
            failed.append(project)
        elapsed = time.monotonic() - started
        print(f"{project} {'FAIL' if status else 'PASS'} ({elapsed:.1f}s) | "
              f"{index - len(failed)} passed, {len(failed)} failed, "
              f"{total - index} remaining", flush=True)
    if failed:
        print('Failed test projects: %s' % ' '.join(failed), flush=True)
        return 1
    print('All %d test projects passed' % len(args.projects), flush=True)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
