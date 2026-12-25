#!/usr/bin/env python3
"""Makes update.txt, the file boards read to find an update (src/net/update.cpp).

Usage: make_update.py firmware.bin update.txt [tag]
The version comes from src/version.h, the list of changes from whats-new.txt.
With a tag, it must be "v" + the version.
"""
import hashlib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MAX_SIZE = 0x640000    # an app slot in default_16MB.csv
MAX_TEXT = 2047        # what a board reads

firmware = pathlib.Path(sys.argv[1]).read_bytes()
found = re.search(r'APP_VERSION\s+"(\d\d\.\d\d\.\d\d)"', (ROOT / "src/version.h").read_text())
if not found:
    sys.exit("No version like 01.27.00 in src/version.h")
version = found.group(1)
if len(sys.argv) > 3 and sys.argv[3] != "v" + version:
    sys.exit(f"The tag is {sys.argv[3]}, but src/version.h says {version}")
if firmware[:1] != b"\xe9" or len(firmware) > MAX_SIZE:
    sys.exit("That is not a firmware file, or it is too big")
if version.encode() not in firmware:
    sys.exit(f"This firmware was not built from version {version}")

notes = [line.strip() for line in (ROOT / "whats-new.txt").read_text("utf-8").splitlines() if line.strip()]
text = "\n".join([version, str(len(firmware)), hashlib.sha256(firmware).hexdigest(), *notes]) + "\n"
if len(text.encode()) > MAX_TEXT:
    sys.exit("whats-new.txt is too long")
pathlib.Path(sys.argv[2]).write_text(text, "utf-8", newline="\n")
print(text)
