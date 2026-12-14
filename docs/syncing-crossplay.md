# Taking CrossPlay's changes

CrossDeck began as a copy of [CrossPlay](https://github.com/ma-r-s/crossplay)
(branch `xteink`), not as a GitHub fork, so the two share no git history and
`git merge` cannot bring CrossPlay in. Updates are applied as a diff instead.

`.crossplay-sync` holds the CrossPlay commit CrossDeck last took its changes
from. A sync applies CrossPlay's diff from that commit to its newest one, then
records the newest one there.

## Every week, on its own

`.github/workflows/crossplay-sync.yml` runs on Mondays (and from the Actions
tab on demand). When CrossPlay has moved it:

1. applies the diff on a new branch, `sync/crossplay-<commit>`, never on main;
2. if it applied cleanly, starts the firmware build on that branch;
3. opens an issue saying how many commits came in, what they were, and either
   "applied cleanly" or which files conflict.

A clean branch with a green build is ready: merge it into main.

## Conflicts

A conflict is a file both projects changed. CrossDeck's changes to CrossPlay's
files are few and marked `FORK CHANGE` in the code: the Home screen hook and
shortcut row, Settings' Home Shortcuts row, the game-light setting, the update
file names, the Rubik UI faces, `CrossDeck` as the product name in every
language, device reports switched off (`DeviceReport.cpp`, its settings
row and default), and the build setup (apps left out in `platformio.ini`, the release
workflow). Resolve those keeping both sides' intent, build, check the screens
in the simulator, then merge.

## By hand

```sh
git remote add crossplay https://github.com/ma-r-s/crossplay.git
git fetch crossplay xteink
BASE=$(grep -v '^#' .crossplay-sync | tr -d '[:space:]')
git switch -c sync/crossplay-$(git rev-parse --short crossplay/xteink)
git diff --binary "$BASE" crossplay/xteink > up.patch
python3 tools_local/sync/filter_patch.py up.patch take.patch   # drops workflows and files CrossDeck deleted
git apply --3way take.patch
git submodule update --init   # CrossPlay moves freeink-sdk too
```

Then resolve, record the new commit in `.crossplay-sync`, build and merge.
