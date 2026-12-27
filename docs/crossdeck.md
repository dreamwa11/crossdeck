# Working on CrossDeck

CrossDeck is Dreamwall's fork of [CrossPlay](https://github.com/ma-r-s/crossplay),
which is itself a fork of [CrossPoint](https://github.com/crosspoint-reader/crosspoint-reader).
Much of `CLAUDE.md`, `LOCAL_SCOPE.md` and `docs/` came over from CrossPlay
unchanged, so they describe how CrossPlay is built and shipped on its
maintainer's machine. **Where they disagree with this page, this page wins.**
Their coding rules (the resource protocol, `makeUniqueNoThrow`, HAL-only
access, new files in `src/apps_local/`, host tests in `host-tests/`, no
hardcoded screen sizes) still apply.

## What does not apply here

| CrossPlay docs say | In CrossDeck |
| --- | --- |
| Integration branch `xteink`, remote `ma-r-s/crossplay` | Default branch `main`, remote `dreamwa11/crossdeck` |
| Work in `wt/<name>/` worktrees, never in `firmware-next/` | One checkout; work on `main` or a short branch |
| `scripts_local/ship.sh` bumps, tags and publishes | Bump `[crossplay] version` in `platformio.ini`; the owner tags and creates the GitHub release by hand |
| Nothing on GitHub builds; everything runs on Mario's Mac | GitHub Actions do the building (below) |
| Upstream syncs with `sync.sh` from `crosspoint/develop` | CrossPlay's changes arrive weekly on `sync/crossplay-*` branches; see [syncing-crossplay.md](syncing-crossplay.md) |
| Device report and the `ma-r-s.com` services are "ours" | They are CrossPlay's. Device reports are off in CrossDeck (`enabled()` in `src/network/DeviceReport.cpp`) |

## Building and seeing screens

There is no device yet, so nothing here is hardware-tested.

- **Host tests**: `./scripts_local/check.sh --tests` runs every suite in
  `host-tests/`. Once per clone, first: `git submodule update --init
  --recursive` (or it refuses to start), `git remote add crosspoint
  https://github.com/crosspoint-reader/crosspoint-reader.git && git fetch
  --depth 1 crosspoint develop` (the suites that compare against upstream),
  `zstd` on PATH (Wikipedia's packs) and clang-format 21 (`pip install
  "clang-format>=21,<22"`). The whole-tree format check can take over half an
  hour on a small machine; `./bin/clang-format-fix -g` checks what you changed.
- **Screens**: push to a `qa/*` branch. `simshots.yml` builds the X4 Pro
  simulator, runs `qa/simshots.sh` and puts the PNGs on the `qa-shots` branch.
  A `qa/**` push also rebuilds the web emulator.
- **Firmware**: `papermono.yml` builds the PaperMono, X4 Pro and Sticky images on
  `main` and on tags, and a tag publishes them.
- **Phone version**: `pages.yml` publishes `web/` (including `web/tabletop/`)
  to https://dreamwa11.github.io/crossdeck/.
- **CI status**: the public GitHub API,
  `curl -s "https://api.github.com/repos/dreamwa11/crossdeck/actions/runs?per_page=5"`.

## Rules for changes

- Ask before every push, to any branch.
- No co-author or generated-by lines in commit messages. Commits are authored
  as Claude, which is accurate: the project is AI-built.
- Format with `./bin/clang-format-fix -g` before committing.
- Mark every edit to a file CrossDeck shares with CrossPlay with a
  `FORK CHANGE (CrossDeck)` comment, so a sync conflict says whose line it is.

## Apps that depend on CrossPlay's servers

Instapaper (`read.ma-r-s.com`) and Wikipedia (`crossplay.ma-r-s.com/wikipedia`)
talk to services CrossPlay runs. They work only while those stay up and keep
accepting CrossDeck devices. CrossDeck runs no servers of its own.
