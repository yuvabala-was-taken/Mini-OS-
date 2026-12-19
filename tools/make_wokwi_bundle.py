#!/usr/bin/env python3
"""Flatten the Mini-OS sketch into a single folder for the Wokwi web editor.

The Wokwi web editor (wokwi.com) holds a project as a flat list of files, but
Mini-OS keeps its code in sketch/src/<module>/ folders. This script copies
every source file into one folder and rewrites the quoted #include paths to
bare file names, e.g.

    #include "../../kernel/kernel.h"   ->   #include "kernel.h"
    #include "src/kernel/kernel.h"     ->   #include "kernel.h"

It also writes libraries.txt (the libraries Wokwi must install) and copies
diagram.json. Upload or paste every file of the output folder into a new
Wokwi Arduino Uno project.

Usage:  python tools/make_wokwi_bundle.py [output_dir]   (default: build/wokwi)

Only the standard library is used. File names must be unique across
sketch/src; the script stops with an error if two files share a name.
"""

import pathlib
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SKETCH = ROOT / "sketch"
SOURCE_SUFFIXES = {".h", ".cpp", ".c", ".ino"}
INCLUDE = re.compile(r'^(\s*#\s*include\s+)"([^"]+)"', re.MULTILINE)

# Libraries the firmware needs (EEPROM and Wire are part of the Arduino core).
LIBRARIES = ["U8g2"]


def main() -> int:
    out = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "wokwi"
    out = out.resolve()

    sources = [p for p in sorted(SKETCH.rglob("*")) if p.suffix in SOURCE_SUFFIXES]
    seen = {}
    for path in sources:
        if path.name in seen:
            print(f"error: {path} and {seen[path.name]} have the same file name;"
                  " the flat Wokwi layout needs unique names", file=sys.stderr)
            return 1
        seen[path.name] = path

    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)

    for path in sources:
        text = path.read_text(encoding="utf-8")

        def flatten(match: re.Match) -> str:
            target = pathlib.PurePosixPath(match.group(2)).name
            if target not in seen:  # not one of ours: leave untouched
                return match.group(0)
            return f'{match.group(1)}"{target}"'

        (out / path.name).write_text(INCLUDE.sub(flatten, text), encoding="utf-8", newline="\n")

    shutil.copy(ROOT / "diagram.json", out / "diagram.json")
    (out / "libraries.txt").write_text("\n".join(LIBRARIES) + "\n", encoding="utf-8", newline="\n")

    print(f"Wrote {len(sources) + 2} files to {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
