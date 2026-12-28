# pkg-save: the snapshot before a container's packages are updated

## What was built

`shtetl pkg H` for a container takes its one snapshot, kind pkg,
before pkg runs and not after (the author, 2026-12-27: "we should just
take the snapshot before pkg update happens"). The beam is told at the
snapshot, as a save tells it, so act_end no longer has a case for an
upgrade.

- A snapshot ZFS refuses stops the act before pkg runs.
- pkg failing leaves the snapshot, which is what one goes back to.
- A container with no package of its own runs no pkg, and now takes no
  snapshot either, since nothing is about to change.

A foundation's `shtetl pkg F` is unchanged: its snapshot is the new
version itself, and the version before it is still there.

## How it was verified

tests/check_house.c, cells V4, V5, V6 and V11 (new) of tests/MATRIX.md
family V; make check, the gate and the FreeBSD cross-check pass on the
mac. The box's run at 3e837ca, build-20261228T030549Z.log, ended
"247 ok, 0 failed", every V10 check among them.

## For the next issues

No command goes back to this snapshot. `shtetl restore` takes a
version and refuses the active one. It is a question in
sprints/sprint-3/recipe-format/open-questions.md.
