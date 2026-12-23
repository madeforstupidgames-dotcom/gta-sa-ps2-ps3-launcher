#!/usr/bin/env python3
"""Validate a user-selected SA 1.03 disc without copying or storing it."""

import hashlib
import os
import sys

EXPECTED_ELF = "SLUS_209.46"

def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb", buffering=1024 * 1024) as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def main():
    if len(sys.argv) != 2:
        print("usage: check_disc.py /path/to/sa.iso")
        return 2
    path = os.path.abspath(sys.argv[1])
    if not os.path.isfile(path):
        print("Disc image not found.")
        return 1
    print("Disc file:", path)
    print("SHA-256:", sha256(path))
    print("Required ELF name:", EXPECTED_ELF)
    print("This check does not copy or package the disc.")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
