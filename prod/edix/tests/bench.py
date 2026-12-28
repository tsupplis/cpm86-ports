"""Report emu2 elapsed time including startup and loading the same 1 KiB line."""
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

program = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(dir=program.parent) as tmp:
    folder = Path(tmp).resolve()
    (folder / "line.txt").write_bytes(b"a" * 1024)
    env = dict(os.environ, EMU2_DRIVE_B=str(folder), EMU2_DRIVE_C=str(folder))
    if program.suffix == ".cmd":
        env["EMU2_CPM_VER"] = "3.1"
    else:
        env["EMU2_DOSVER"] = "1.10" if program.suffix == ".com" else "4.00"
    print(f"{program.name} under emu2, median of five runs in ms (including startup)")
    for number, mode in enumerate(("type", "undo", "find"), 1):
        samples = []
        for _ in range(6):
            start = time.perf_counter_ns()
            p = subprocess.run([os.environ.get("EMU2", "emu2"), str(program), str(number)],
                               cwd=folder, env=env, stdin=subprocess.DEVNULL,
                               capture_output=True, timeout=20)
            elapsed = (time.perf_counter_ns() - start) / 1_000_000
            if p.returncode or p.stdout.strip() != b"BENCH PASS":
                raise SystemExit(f"{mode} failed ({p.returncode}): {p.stdout!r} {p.stderr!r}")
            samples.append(elapsed)
        print(f"{mode:4} {statistics.median(samples[1:]):6.1f}", flush=True)
