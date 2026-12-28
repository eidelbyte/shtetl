# restore-save: going back to a save (step 13)

`shtetl restore NAME SAVE` takes a container, or a system, back to a
save of the version it runs. sprints/sprint-3/restore-save.md has the
ruling and the steps.

## What was built

- `sh_house_saves` gives the saves a container can go back to. The
  facts carry them, and the TUI lists them below the versions; r on one
  asks "take NAME back to this save? what came after it is destroyed".
- `sh_house_restore` takes the word the person gave and decides itself
  whether it is a save or a version, for the command and for outer space
  alike.
- The work is done as the restore of a version is, with its nested check
  and its held containers, but with steps of its own: destroy what is
  newer, stop, mark, start. The start does the rolling back.
- The lake's copy follows at the next convergence, by the trim that own
  data already had.

## Decided on the way

- The lake is not waited for. The design had it go first; the reasons
  for the change are in restore-save.md.
- The beam's own restore path is not used. It brings back what the lake
  has and the run lacks, which here is what was just destroyed.
- What is newer is destroyed before the jail is stopped. ZFS refuses to
  destroy a snapshot that is being sent, and the container then keeps
  running, the refusal is in syslog, and the person asks again.
- libzfs_core.h says that lzc_destroy_snaps destroys all of its snapshots
  or none. The source does not (dsl_destroy_snapshots_nvl: one after
  another, stopping at the first refusal). So a save can be left partly
  destroyed. The own data's root goes first, and a save the data's root
  does not hold is no longer offered.
- The update snapshot of a roll is not offered: the own data has none of
  that name. The first save after a roll is the earliest to go back to.

## Gotchas

- Where a rollback itself is refused, the jail stays down with
  `shtetl:back` set. The next start of the daemon, or the same command
  again, finishes it. A save or a roll asked for in between would get in
  its way; no code guards against that, since nothing known makes ZFS
  refuse a rollback to the newest snapshot.
- A stream to the lake that was cut in the middle of a snapshot destroyed
  here leaves a receive the beam cannot resume. That is the stall left
  to a person (Q-B1), as after the restore of a version.

## Verified

On the Mac: make check, the gate and the FreeBSD cross-check. Cells RS1
to RS18 of tests/MATRIX.md. On shtetl-dev, at f4780ae: RS19, on real
ZFS, tests/box/results/build-20261228T205341Z.log, "260 ok, 0 failed".
The run before it, at da9edc9, failed two RS19 checks, which looked for
a var dataset the version does not have. The code is commit 8e0825f.

A system the machine runs going back to a save is tested against the
fakes only; it waits for the next run of tests/vm.
