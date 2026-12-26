# t-facts-resources: the facts page 3 shows

## What was built

shtetl facts now says what page 3 will show (plan 1 and 3), each fact
from its binary source:

- pools: the pools the spaces are on, each once, in the order of the
  first space on it. Each has its name, health, size, allocated and
  free bytes, the names of the spaces on it, and its top-level vdevs,
  each with its type and its disks' paths. They come from the pool's
  properties and from the vdev tree of its config.
- datasets: every filesystem of every space, the space's root first,
  each before those below it. Each has its name, its space, its used,
  available and referenced bytes, and its owner, the house its
  shtetl:house names, set there or inherited.
- Each entry of a house's sees gains dataset, the full name of what
  the jail sees. Page 3 finds the houses that see a dataset by
  matching that name, so it never has to read a name apart.

In the ZFS layer, sh_zfs_sizes takes the place of sh_zfs_referenced.
Its one user, outer space, reads the referenced bytes from it as
before. sh_zpool_of is new: it reads the pool a filesystem is in and
calls back once per disk with the index and type of its top-level
vdev.

## Decisions on the way

- One sizes call instead of a second call beside the old one: the old
  call had a single user, and the new one reads the same handle.
- The pool is opened again by its name each time, as zpool list does.
  A filesystem's own handle carries a pool handle whose properties and
  config stay as first read (libzfs_pool.c, zpool_get_prop_int), so
  the health and sizes would go stale in a daemon that runs for weeks.
  It is opened with zpool_open_canfail, so that an unavailable pool
  is said with its health rather than refused.
- A disk is a leaf of the vdev tree that has a path. A removed vdev's
  indirect leaf, and a hole, have none and are left out. Spares and
  caches live outside the tree's children and are not shown.
- Disks are given by their path, as the pool's config has it
  (/dev/vtbd0p4). The design page drew each disk beside a GEOM label
  (ada0p3 gpt/zroot0); that pairing comes from GEOM, not from ZFS,
  and nothing here reads it.
- The tracker's text named each dataset's mountpoint. Page 3's design
  shows none and nothing reads it, so it is left out, as the plan says
  nothing is built before a page reads it.
- The design's remarks beside the spaces ("on the boot pool") are not
  facts here; t-resources' text does not ask for them.
- The walk is a recursion through sh_zfs_children with nothing kept
  but the document. Spaces never sit inside one another (the finder
  refuses it, main's ruling Q-Y), so each dataset is listed once.
- A dataset that cannot be read ends its space's walk there. The
  refusal is said once, the other spaces' datasets are written, and
  facts ends 1. A pool that cannot be read is said and left out the
  same way.
- The fake first kept the pools in a table of their own. A break
  showed that a destroyed pool's entry stayed in it unseen by any
  test. A pool in the fake already is its root filesystem, so the
  pool's facts now live on that root's record, and a destroy or a
  reset takes them with it. The stale entry cannot exist any more.
- FA1 compared the whole document. The daemon's own five datasets of
  the lake now make that text long, so FA1 compares the document's
  head whole, through the lake root's used bytes, and reads the rest
  by key.

## Verification

On the mac, at 5b24534:

- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0. make gate: clean. xcheck-freebsd: every source passes. Every
  line within 80 columns, ASCII only.
- The cells are FA35 to FA38, Z28 and the amended FA1, FA25 and Z25
  (tests/MATRIX.md), in tests/check_daemon.c, tests/check_house.c and
  tests/zcells.c.
- 23 breaks, each caught: the walk not going below a root, the house,
  the space, the used and the available bytes each lost or wrong, a
  pool listed twice, its spaces, health or free wrong, a vdev per
  disk, the exit status kept at 0 on a refused pool or dataset, the
  seen entry's name lost or wrong, outer space summing used bytes,
  and eight in the fake (used and available, the disk a created pool
  is made on, free, the disks unread, a new pool's health and size,
  and a health set by a test).

On shtetl-sys, at 5b24534:

- make check-freebsd: 25 programs ok; make freebsd builds with no
  warning.
- Family Z over libzfs, as tests/box/run.sh runs it, on throwaway
  pools on memory disks, destroyed after: 124 ok, none failed, Z25
  and Z28 among them. The box's own script refuses this box, which
  has shtetl spaces, so its pool steps were run by hand with
  probes/lib.sh's pool_make and pools_down.
- Live: the daemon of this build, the service stopped, asked for its
  facts on the box's real zroot. One pool, ONLINE, 158G with 11.9G
  allocated, as zpool list says, its one disk /dev/vtbd0p4, and all
  four spaces on it. 34 datasets, the same names zfs list gives, with
  used, referenced and shtetl:house byte for byte as it gives them;
  available within 68 KiB, the pool's free space moving between the
  two reads. The service was started again. Nothing was written.

## Gotchas

- The TUI asks for the facts every two seconds, and the walk opens
  each dataset twice, for its sizes and its house. shtetl-sys has 34;
  a box with many hundreds may want one call that reads both.
- Sizes are bytes. available is a dataset's own; free is the pool's.
- Dataset names are full. To show "run/data/web/www" as the design
  does, page 3 can cut the length of the space's root, which spaces
  gives it, rather than split the name.
- The houses that see a dataset are those whose sees list its name
  and that are not its owner.

## Commits

- 5b24534: the pools, the datasets, the seen entries' names, the ZFS
  calls, the fake, and the cells.
