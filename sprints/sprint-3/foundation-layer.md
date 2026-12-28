# A foundation's own changes, kept apart from the FreeBSD build

## The rulings

Each FreeBSD build puts the stock files of /etc back, so what a
foundation's recipe did to them was lost at its first update
(issue-docs/box-runs.md). The author:

- "But they are retained by the zfs rebase layer, right? Scripts belong
  in the first rebaseable diff"
- Of a rebase layer for foundations: "I feel like 2 is actually the
  right answer. It treats all entities as the same object and pipeline,
  and I think it smooths out more corners"
- Of building it before the start order and the quiz: "Yep"

## The design (its shape waits for the author)

A foundation has a stock build beside it, on the lake alone:

    <lake>/foundation-stock/box     FreeBSD as built, nothing else
    <lake>/foundations/box          the foundation, as today

Made the first time:

1. FreeBSD is built and installed into the stock dataset, which is
   snapshotted.
2. The foundation is a clone of that. Its recipe is stored in it, and
   setup-host, packages, files and setup run in it, once.
3. The foundation is snapshotted: its first version.

Each update after:

1. The new build is installed into the stock dataset, over the last
   one, and that is snapshotted.
2. zfs_rebase merges what changed between the two stock snapshots into
   the foundation. The derive scripts its conflicts owe are run.
3. The packages are brought up to date, and the foundation is
   snapshotted: its next version.

This is a container's update with the merge done in place. A container
gets a new dataset for each version; a foundation stays one dataset
whose snapshots are its versions. The tree that comes out is the same:
probed on shtetl-dev 2026-12-28 with zfs_rebase, both ways of one
update compared file by file, with a line merged in one file, a file
removed, and a package's file kept.

Why in place: containers find their next version as the next snapshot
of the foundation they are on, and the beam, the prune, the facts and
the TUI read foundations as one line. None of that changes.

## What follows

- A conflict stalls the foundation, at the version it had, until
  `shtetl roll box` from a terminal opens the picker. In the picker
  "from" is FreeBSD's side and "onto" is the foundation's own; for a
  container "from" is the container's.
- The merge, its conflicts, the derive scripts and the picker are taken
  out of house.c into a module that both use.
- A failure rolls both datasets back to their newest version. The
  foundation's version names the stock snapshot it was merged from, by
  guid; a newer one, left by a crash, is destroyed at the start.
- Only the stock snapshot the newest version was merged from is kept,
  and the first, which the foundation is a clone of. The first holds
  its old blocks for as long as the foundation lives.
- A foundation's datasets are made in the stock too, so that each is
  merged with its own.
- A package update touches no stock and merges nothing.
- A `nostore` answer may be used in a foundation: its scripts run once.

## Cells to plan before the code

Making or updating; each step failing, or stopped, and started again;
the merge clean, merged by lines, a derived conflict, one for a person,
attended or not; a dataset of its own; a file the recipe changed that
FreeBSD did, did not, or removed; a user a package added; a stock
snapshot newer than the version's; a package update between two builds.

On the box: R5's motd.template kept through an update, and a user that
a package adds.
