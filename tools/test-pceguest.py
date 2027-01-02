"""Check that PCE cannot outlive the script that started it, however that ends."""
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

TOOLS = Path(__file__).resolve().parent
# Like PCE, this stand-in ignores a normal request to stop.
STAND_IN = '#!/bin/sh\ntrap "" TERM HUP INT\nwhile :; do sleep 0.1; done\n'
SCRIPT = '''
import sys, time
sys.path.insert(0, %r)
import pceguest, subprocess
from pceguest import start_pce
if sys.argv[1] in ("early", "broken"):
    start = subprocess.Popen
    def stop_before_watcher(command, **options):
        if "watcher" not in command:
            process = start(command, **options)
            print(process.pid, flush=True)
            return process
        if sys.argv[1] == "broken":
            raise OSError("no watcher")
        time.sleep(60)
    pceguest.subprocess.Popen = stop_before_watcher
process = start_pce("test.cfg", "vga")
print(process.pid, flush=True)
if sys.argv[1] == "close":
    process.kill()
    process.wait()
elif sys.argv[1] == "wait":
    time.sleep(60)
''' % str(TOOLS)


def alive(pid):
    try:
        os.kill(pid, 0)
        return True
    except ProcessLookupError:
        return False


def check(name, mode, stop=None):
    with tempfile.TemporaryDirectory() as folder:
        fake = Path(folder, 'pce-ibmpc')
        fake.write_text(STAND_IN)
        fake.chmod(0o755)
        env = dict(os.environ, PATH=folder + os.pathsep + os.environ['PATH'])
        script = subprocess.Popen([sys.executable, '-c', SCRIPT, mode], env=env,
                                  stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, text=True)
        pid = int(script.stdout.readline())
        try:
            if stop:
                assert alive(pid), name
                script.send_signal(stop)
            script.wait(timeout=10)
            deadline = time.monotonic() + 5
            while alive(pid) and time.monotonic() < deadline:
                time.sleep(0.05)
            assert not alive(pid), f'{name}: PCE {pid} still runs'
        finally:
            script.stdout.close()
            if alive(pid):
                os.kill(pid, signal.SIGKILL)
    print('PASS PCE stops when its script', name)


check('closes it', 'close')
check('exits without closing it', 'exit')
check('is interrupted', 'wait', signal.SIGINT)
check('is terminated', 'wait', signal.SIGTERM)
check('runs out of time', 'wait', signal.SIGALRM)
check('is killed', 'wait', signal.SIGKILL)
check('is killed before the watcher runs', 'early', signal.SIGKILL)
check('cannot start the watcher', 'broken')
