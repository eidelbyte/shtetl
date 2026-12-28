# changeover: foundations, containers and systems from the new recipes

Steps 4, 5 and 6 of the plan, but for shtetl.conf and `shtetl show`,
which still read the old syntax and are the next commit.

## What was built

- A foundation's first roll reads its recipe from the repository and
  stores it, flattened, in the foundation as soon as that exists. Every
  roll after reads the stored one, and does not clone or read a recipe
  repository.
- A container or a system is made from its recipe the same way: the
  recipe is stored in the version, read back, and that copy is what
  every later step, start, roll and upgrade reads.
- Making runs in this order: setup-host, packages, files, setup. The
  imports' part comes first. An update installs the packages and runs
  no script.
- `derive`: when a roll's merge conflicts on a generated file, the
  script of its source is run once, after the merge and before the
  packages. The container's own script is taken before the
  foundation's.
- Datasets are given with where they are mounted. A container borrows
  another's at a path of its own choosing.

## Decisions on the way

- The three steps are one commit. A container reads its foundation's
  stored recipe, so neither could change alone, and a half-changed
  dataset code would have been written twice.
- Where a dataset is placed is two properties on it: shtetl:in, the
  dataset its mount point is inside of, HOUSE:NAME, or none, and
  shtetl:at, the path there. A dataset inside a borrowed one is so
  found by every container that borrows that one, at whatever path it
  does. The nearest dataset around the mount point is the one taken.
- A dataset made by hand below another, with no properties of its own,
  inherits both; it is then taken to be in that one, at its own name.
- The version's root holds shtetl:ver, the recipe's ver. The queue is
  read from it, with nothing mounted and no repository read. Before,
  a container whose recipe in the repository was broken had no queue;
  now it has.
- A mount point that is a dataset of the version's own, /var where the
  foundation has var, is refused when the container is made, before
  any dataset of its own is.
- A first roll or a create whose script fails leaves nothing, as any
  failed making does.

## How it was verified

make check on the mac, 28 programs; the gate; the FreeBSD cross-check.
The cells changed are in tests/MATRIX.md, families G, F, K, X, H, N,
W, E, Y, NS, ST and FA, and CR28. leaks(1) on the foundation, container
and daemon tests finds 96 bytes, libucl's own, from the reader of
shtetl.conf that the next commit takes away.

On FreeBSD: owed. The box scripts, tests/box/build.sh, tui.sh and
tests/vm/run.sh, still write the old format, and are changed with the
next commit.

## For the next issues

- cascade.c, show.c, parse.c, schema.c's keys and sh_shaken_read are
  read by shtetl.conf's reader, `shtetl show` and their own tests
  alone.
- An answer to the quiz that is `nostore` must not reach a script by
  env(1), whose arguments ps shows. setup-host gets SHTETL_ROOT, NAME
  and KIND that way now.
