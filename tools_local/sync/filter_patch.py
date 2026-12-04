"""Drop the parts of a CrossPlay diff that CrossDeck cannot take.

A patch to a file CrossDeck deleted (or renamed away) would stop `git apply`
outright, so those sections are dropped and named; so is every change to
.github/workflows/, where CrossDeck keeps its own. Usage:

    python3 filter_patch.py in.patch out.patch
"""

import re
import subprocess
import sys

src, dst = sys.argv[1], sys.argv[2]
tracked = set(subprocess.run(["git", "ls-files"], capture_output=True, text=True, check=True).stdout.splitlines())
data = open(src, "rb").read()
sections = re.split(rb"(?m)^(?=diff --git )", data)
kept = []
for section in sections:
    if not section.startswith(b"diff --git "):
        kept.append(section)
        continue
    header = section.split(b"\n", 1)[0].decode("utf-8", "replace")
    m = re.match(r"diff --git a/(.*) b/(.*)$", header)
    old, new = (m.group(1), m.group(2)) if m else ("", "")
    is_new = b"\nnew file mode" in section.split(b"\n@@", 1)[0]
    if old.startswith(".github/workflows/") or new.startswith(".github/workflows/"):
        continue
    if not is_new and old not in tracked:
        print(f"left out (not in CrossDeck): {old}")
        continue
    kept.append(section)
open(dst, "wb").write(b"".join(kept))
