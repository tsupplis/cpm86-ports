#!/usr/bin/env python3
"""Check that a component Makefile never builds another component."""
from pathlib import Path
import re

REPO_ROOT = Path(__file__).resolve().parent.parent
RECURSIVE_MAKE = re.compile(r'(\$[({]MAKE[)}]|\bmake\b).*\s(-\w*C|--directory)\b')


def violations(makefile):
    return [f'{makefile.relative_to(REPO_ROOT)}:{number}: {line.strip()}'
            for number, line in enumerate(makefile.read_text(errors='replace').splitlines(), 1)
            if RECURSIVE_MAKE.search(line.partition('#')[0])]


def main():
    makefiles = sorted(REPO_ROOT.glob('*/*/Makefile'))
    assert makefiles, 'no component Makefiles found'
    found = [entry for makefile in makefiles for entry in violations(makefile)]
    for entry in found:
        print(f'{entry}\n  builds another component; order it in the root Makefile')
    if not found:
        print(f'{len(makefiles)} component Makefiles build only themselves')
    return 1 if found else 0


if __name__ == '__main__':
    raise SystemExit(main())
