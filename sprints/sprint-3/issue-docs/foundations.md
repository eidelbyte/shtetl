# A foundation is a build, and nothing else

The commits are "core: a foundation is a build, and takes nothing else"
(0c1d2a6) and "box: foundations with no packages or scripts" (dfbc0da).

## Why

Each FreeBSD build puts the stock files of /etc back, so what a
foundation's recipe did to them was lost at its first update
(box-runs.md). Two ways of keeping it were looked at: running the
scripts again at every build, and a layer of the foundation's own
carried over by zfs_rebase. The author ruled for neither: a foundation
takes build configuration only, so it has nothing of its own to lose.

## What was built

- `pkg`, `derive` and `quiz`, and `files/`, `setup/`, `setup-host/` and
  `derive/`, are refused in a foundation's recipe, whether its own or
  an import's: "not valid in a foundation's recipe" (CR29).
- A foundation's roll is the fetch, the patches, the build, the install
  and the snapshot. `shtetl pkg` of a foundation is gone.
- A container's packages are what its recipe lists. They are no longer
  compared with its foundation's, and its derive scripts are its own
  recipe's alone.
- The tests of packages and scripts (family X) make containers.

## Decisions on the way

- `datasets` stays in a foundation. It says how the build is laid out,
  such as /usr/local on a dataset of its own, and an install does not
  undo it. The author, 2026-12-28: "Datasets in foundations makes
  sense".
- `ver` and `import` stay, for the build's own settings.
- In the examples, common/base now holds what the foundation had: the
  derive script for master.passwd, and resolv.conf. The foundation
  imports nothing.

## Gotchas

- A foundation made before this with any of these in its recipe is
  refused at its next roll, and is made again. Only the box has any.
- No foundation has a package database now, so a container's own never
  conflicts with it in an update. s2app has a package in the box run to
  show it (W16).
- The box run's quick new versions were package rolls; they are update
  rolls with nothing new to build now.

## How it was verified

On the mac: make check, the gate and the FreeBSD cross-check. On
shtetl-dev: make check-freebsd, and tests/box/build.sh at dfbc0da,
build-20261228T073748Z.log, "244 ok, 0 failed".
