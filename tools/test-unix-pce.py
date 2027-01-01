"""Run AWK, COMM and JOIN in a disposable PCE guest of each bundled system.

Results are read from the disk image and compared with the host's tools.
"""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys
import tempfile

from pceguest import Guest

ROOT = Path(__file__).resolve().parents[1]

PROFILES = {
    "cpm11": ("cpm86.cfg", "cpm86-1.1.img", False),
    "ccpm31": ("ccpm86.cfg", "ccpm86-3.1.img", False),
    "cdos32": ("cdos32.cfg", "cdos-3.2.img", False),
    "cdos41": ("cdos41.cfg", "cdos-4.1.img", False),
    "cdos62": ("cdos62.cfg", "cdos-6.2.img", True),
    "dosplus12": ("cdos62.cfg", "dosplus-1.2.img", True),    # the same 360 KiB drives
}
SALES = b"east apples 12 1.50\nwest pears 7 2.25\neast pears 3 2.00\nnorth apples 20 1.45\nwest apples 1 1.60\neast plums 40 0.30\n"
PROGRAM = b'/s [0-9]/ { n[$1]++; v[$1] += $3 * $4 }\nEND { for (r in n) printf "%-6s %d %8.2f\\n", r, n[r], v[r]; print NR, 1 / 3 }\n'
ONE = b"apple 1\nfig 2\nfig 3\npear 4\n"
TWO = b"fig x\nfig y\nkiwi z\npear w\n"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True, timeout=30, stdout=subprocess.DEVNULL)


def host(args, files):
    with tempfile.TemporaryDirectory() as folder:
        for name, data in files.items():
            (Path(folder) / name).write_bytes(data)
        return subprocess.run(args, cwd=folder, env=dict(os.environ, LC_ALL="C"),
                              capture_output=True, check=True).stdout.replace(b"\n", b"\r\n")


def verify(profile):
    config, boot, fat = PROFILES[profile]
    with tempfile.TemporaryDirectory(prefix="unix-pce-") as directory:
        work = Path(directory)
        shutil.copyfile(ROOT / "ref" / boot, work / "boot.img")
        shutil.copytree(ROOT / "rom", work / "rom")
        cfg = re.sub(r"(?m)^disk\s*\{[^{}]*\}", "", (ROOT / config).read_text())
        cfg = cfg.replace("sdl:lowpass=5000", "null")
        for drive, name in enumerate(("boot", "src")):
            cfg += f'\ndisk {{ drive={drive} type="auto" file="{name}.img" }}\n'
        (work / "test.cfg").write_text(cfg)
        files = {"sales.txt": SALES, "p.awk": PROGRAM, "one.txt": ONE, "two.txt": TWO}
        sources = [ROOT / "unix" / t / (t + ".cmd") for t in ("awk", "comm", "join")]
        for name, data in files.items():
            (work / name).write_bytes(data.replace(b"\n", b"\r\n") + b"\x1a")
            sources.append(work / name)
        image, logical = work / "src.img", work / "logical.img"
        if fat:
            run("mformat", "-C", "-i", image, "-t", "40", "-h", "2", "-n", "9", "-c", "2", "::")
            for file in sources:
                run("mcopy", "-i", image, file, "::")
        else:
            run(sys.executable, "tools/pack_floppy_320.py", logical, "--format", "cpm86-320",
                "--boot", "ref/bootsect.bin", "--loader", "ref/loader.bin")
            run("cpmcp", "-f", "cpm86-320", logical, *sources, "0:")
            run(sys.executable, "tools/pack_floppy_order.py", "twist", logical, image)
        commands = {
            "r1.txt": "awk -o r1.txt p.awk sales.txt",
            "r2.txt": "comm -o r2.txt one.txt two.txt",
            "r3.txt": "join -a1 -o r3.txt one.txt two.txt",
        }
        guest = Guest(work)
        try:
            guest.monitor()
            guest.until(r"^\s*(?:\d+)?A(?::\d*)?>\s*$")
            guest.type("b:\n")
            prompt = r"^\s*(?:\d+)?B(?::\d*)?>\s*$"
            guest.until(prompt)
            for command in commands.values():
                guest.type(command + "\n")
                screen = guest.until(prompt)
            # The console path.
            guest.type("awk p.awk sales.txt\n")
            screen = guest.until(r"^6 0\.333333\n(.*\n)*" + prompt[1:])
            assert len(re.findall(r"(?m)^(east|west|north) +\d +\d+\.\d\d$", screen)) == 3, screen
            guest.eject(1)
        finally:
            guest.close()
        results = {}
        for name in commands:
            if fat:
                run("mcopy", "-i", image, "::" + name, work / name)
            else:
                run(sys.executable, "tools/pack_floppy_order.py", "untwist", image, logical)
                run("cpmcp", "-f", "cpm86-320", logical, "0:" + name, work / name)
            results[name] = (work / name).read_bytes().split(b"\x1a")[0]
        wanted = {
            "r1.txt": host(["awk", "-f", "p.awk", "sales.txt"], files),
            "r2.txt": host(["comm", "one.txt", "two.txt"], files),
            "r3.txt": host(["join", "-a1", "one.txt", "two.txt"], files),
        }
        for name in commands:
            got, want = results[name], wanted[name]
            if name == "r1.txt":    # the order of for (r in n) is the program's own
                got, want = sorted(got.split(b"\r\n")), sorted(want.split(b"\r\n"))
            assert got == want, (profile, name, got, want)
        print(f"PASS {boot} {'FAT' if fat else 'CP/M'} disk: awk, comm and join files and awk console", flush=True)


if __name__ == "__main__":
    for profile in sys.argv[1:] or PROFILES:
        verify(profile)
