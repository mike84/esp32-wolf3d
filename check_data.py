"""Check a local Wolfenstein 3D directory or ZIP without modifying any files."""
# SPDX-License-Identifier: GPL-2.0-only
import argparse
from pathlib import Path
from struct import unpack_from
from zipfile import ZipFile, BadZipFile

BASES = "AUDIOHED AUDIOT GAMEMAPS MAPHEAD VGADICT VGAGRAPH VGAHEAD VSWAP".split()


def read_files(source, edition):
    names = [f"{base}.{edition.upper()}" for base in BASES]
    result = {}

    def add(name, size, read):
        name = name.upper()
        if name not in names:
            return
        if name in result:
            raise ValueError(f"Duplicate {name}. Select a single edition folder.")
        if not 0 < size <= 3*1024*1024:
            raise ValueError(f"Unexpected size for {name}")
        result[name] = read()

    if source.is_dir():
        for item in source.iterdir():
            if item.is_file():
                add(item.name, item.stat().st_size, item.read_bytes)
    else:
        with ZipFile(source) as archive:
            for entry in archive.infolist():
                if not entry.is_dir():
                    add(Path(entry.filename).name, entry.file_size, lambda: archive.read(entry))

    missing = [name for name in names if name not in result]
    if missing:
        raise ValueError("Missing " + ", ".join(missing))
    return [result[name] for name in names]


def check(files):
    index, audio, maps, maphead, dictionary, graphics, vgahead, swap = files
    if len(index) < 289*4:
        raise ValueError("AUDIOHED too short for v1.4")
    offsets = unpack_from("<289I", index)
    if offsets[-1] > len(audio) or any(a > b for a, b in zip(offsets, offsets[1:])):
        raise ValueError("Inconsistent AUDIOHED and AUDIOT")
    if len(maphead) < 42 or unpack_from("<I", maphead, 2)[0] >= len(maps):
        raise ValueError("Check MAPHEAD and GAMEMAPS")
    if len(dictionary) < 1020 or len(vgahead) < 3 or len(vgahead) % 3:
        raise ValueError("Check VGADICT and VGAHEAD")
    if int.from_bytes(vgahead[:3], "little") >= len(graphics):
        raise ValueError("Check VGAHEAD and VGAGRAPH")
    if len(swap) < 6:
        raise ValueError("Truncated VSWAP")
    pages, sprites, sounds = unpack_from("<HHH", swap)
    if not 0 < sprites <= sounds < pages or 6 + pages*6 > len(swap):
        raise ValueError("Invalid VSWAP page directory")
    print(f"8 files, {sum(map(len, files)):,} bytes, {pages} VSWAP pages. Basic checks passed.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="directory with game files, or ZIP for inspection")
    parser.add_argument("--edition", choices=("wl1", "wl6"), default="wl1")
    args = parser.parse_args()
    try:
        check(read_files(args.source, args.edition))
    except (ValueError, OSError, BadZipFile) as error:
        raise SystemExit(str(error))
