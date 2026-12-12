"""Decode desktop reference streams with the linked Aztec library under emu2."""
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

PROGRAM = Path(__file__).with_name("testuz.cmd").resolve()


def compressed(plain, strategy=zlib.Z_DEFAULT_STRATEGY):
    encoder = zlib.compressobj(6, zlib.DEFLATED, -15, 8, strategy)
    return encoder.compress(plain) + encoder.flush()


def stored(plain, final=True):
    size = len(plain)
    return struct.pack("<BHH", int(final), size, size ^ 0xffff) + plain


def pack_bits(fields):
    """Pack fields in transmission order, padding only the last byte."""
    bits = "".join(fields)
    bits += "0" * (-len(bits) % 8)
    return bytes(int(bits[i:i + 8][::-1], 2) for i in range(0, len(bits), 8))


def check(folder, name, packed, plain=b"", window=256, status=0, fail_write=False):
    if status == 0:
        assert zlib.decompress(packed, -15) == plain, name
    # Appended bytes belong to the caller, even on record-padded files.
    trailer = b"TAIL" if status == 0 else b""
    (folder / "pack.dat").write_bytes(packed + trailer)
    proc = subprocess.run(
        ["emu2", str(PROGRAM), str(len(packed + trailer)), str(window), str(int(fail_write))],
        cwd=folder, capture_output=True, timeout=15, check=True,
    )
    match = re.search(rb"UZ (-?\d+) (\d+) (\d+)", proc.stdout)
    assert match, (name, proc.stdout, proc.stderr)
    result, count, remaining = map(int, match.groups())
    assert result == status, (name, result, status)
    if status == 0:
        assert count == len(plain) and remaining == len(trailer), (name, count, remaining)
        assert (folder / "out.dat").read_bytes()[:count] == plain, name
    print("PASS", name, flush=True)


def main(folder):
    plain = b"abc" * 25001
    dynamic = compressed(plain)
    assert dynamic[0] & 6 == 4
    check(folder, "dynamic, overlapping matches and output over 64 KiB",
          dynamic, plain, window=5)
    check(folder, "fixed, rolling seven-byte window", compressed(plain[:520], zlib.Z_FIXED),
          plain[:520], window=7)
    check(folder, "one-byte window", compressed(b"X" * 1100), b"X" * 1100, window=1)
    check(folder, "empty stream", compressed(b""))
    block = (bytes(range(256)) * 256)[:-1]
    check(folder, "65535-byte stored block", stored(block), block)

    # A non-final stored block fills the ring. Fixed code 285 then copies
    # 258 bytes at distance 32768 (code 29 with all 13 extra bits set).
    # Give each 256-byte page a distinct prefix so a shorter distance
    # cannot accidentally reproduce the expected output.
    prefix = b"".join(bytes([page]) + bytes(range(1, 256)) for page in range(128))
    match = pack_bits(["110", "11000101", "11101", "1" * 13, "0000000"])
    far = stored(prefix, final=False) + match
    check(folder, "maximum distance across blocks", far, prefix + prefix[:258], 32768)
    check(folder, "insufficient history capacity", far, window=1024, status=-3)
    check(folder, "reference before first output", match, window=32768, status=-2)
    # Dynamic block with one-bit codes for end-of-block and length 3,
    # and no distance codes. The last bit chooses between those symbols.
    order = (16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1)
    header = ["101", "10000", "00000", "0111"]
    header += ["100" if n in (0, 1) else "000" for n in order]
    header += ["0" * 256, "11", "0"]
    check(folder, "empty distance tree with end-of-block", pack_bits(header + ["0"]))
    check(folder, "match with no distance codes", pack_bits(header + ["1"]), status=-2)
    check(folder, "reserved block type", b"\x07", status=-2)
    check(folder, "invalid stored length", b"\x01\x01\x00\x00\x00", status=-2)
    check(folder, "missing final input", dynamic[:-1], status=-1)
    check(folder, "truncated stored payload", stored(b"abc")[:-1], status=-1)
    check(folder, "zero capacity", dynamic, window=0, status=-5)
    check(folder, "writer rejects full window", stored(b"abcdef"), window=3,
          status=-4, fail_write=True)
    check(folder, "writer rejects final chunk", stored(b"x"), status=-4, fail_write=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        main(Path(work))
