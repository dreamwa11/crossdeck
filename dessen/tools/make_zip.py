#!/usr/bin/env python3
"""Packs build/sd/ (what goes on the card) into one zip for the releases page.

    make_zip.py <sd folder> <out.zip> <app>...

Fails if an app is missing a file it needs, or the folder holds anything else.
Same input, same bytes: names sorted, one fixed date.
"""
import json
import pathlib
import sys
import zipfile

DATA = {"oracle": ["oracle.dat"], "tarot": ["tarot.dat"], "mythic": ["mythic.dat", "LICENSE.md"]}

sd, out, apps = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3:]
want = {"INSTALL.txt", "CREDITS.txt", "LICENSE.txt"}
for app in apps:
    want |= {f"plugins/{app}/{name}" for name in ["app.bin", "manifest.json", *DATA.get(app, [])]}
have = {p.relative_to(sd).as_posix() for p in sd.rglob("*") if p.is_file()}
if want != have:
    sys.exit(f"make_zip: missing {sorted(want - have)}, not expected {sorted(have - want)}")
for name in sorted(want):
    if not (sd / name).stat().st_size:
        sys.exit(f"make_zip: {name} is empty")
    if name.endswith("manifest.json"):
        m = json.loads((sd / name).read_text())
        if not (m.get("title") and m.get("id") and m.get("version")):
            sys.exit(f"make_zip: {name} lacks a title, an id or a version")

out.unlink(missing_ok=True)
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for name in sorted(want):
        info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = 0o644 << 16
        data = (sd / name).read_bytes()
        if name.endswith(".txt"):  # Notepad on older Windows
            data = data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
        z.writestr(info, data)
print(f"{out}: {len(apps)} apps, {out.stat().st_size // 1024} KB")
