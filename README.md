# shtetl

A system automation tool for FreeBSD. It builds FreeBSD from source
into foundations, runs containers (jails) and systems (bootable roots)
as ZFS clones of them, saves each one as a delta, and carries each one
onto a newer foundation with
[zfs_rebase](https://github.com/eidelbyte/zfs_rebase_tool). It follows
mishkan and parasa, without their git layer: ZFS snapshots are the
record, and git is used only to share recipes.

Built so far (M1 to M5, planning.md 12; `shtetl -h` lists every
command):

- `shtetl bootstrap --lake ds --run ds --config ds --build ds`:
  datasets you have made the roots of the four spaces and laid out,
  after a table of every property it sets and your confirmation;
- `shtetl spaces`: the roots found, by the property `shtetl:space`;
- `shtetl config show [recipe]`: a recipe with its layers merged, or
  the site's settings, each value naming the file it came from (`-C
  dir` reads a configuration that is not the config root);
- `shtetl build F`: a foundation built from its recipe into zlake, or
  its next version; a patch that does not apply pauses the build
  (`--continue`, `--skip`, `--abort`); `shtetl pkg-upgrade F`;
- `shtetl beam F`: a foundation's version sent to zrun;
- `shtetl create X --on F`: a container cloned from a version, its
  jail started; `shtetl save X`: a snapshot with a message, mirrored
  into zlake;
- `shtetl update X`: X replayed onto its foundation's newer version
  with zfs_rebase, into a staging tree; a conflict pauses it
  (`--continue`, `--abort`); `shtetl cutover X` and `shtetl abandon X`
  finish it or give it up.

Systems (M6), restore and prune (M7) and the TUI (M8) are still
design. The documents:

- `docs/planning.md`: the plan, the rulings so far, and the probes
  that come before any code.
- `docs/story.html`: one cycle (build a foundation, create a
  container on it, update the container onto the next version) frame
  by frame. Generated: `python3 tools/story.py > docs/story.html`.
- `docs/slides.html`: the same story as slides beside one diagram
  that changes in place: datasets arrive and leave, snapshots land on
  their rows, each step's arrows draw themselves, and the view moves to
  where the step happens. Generated from the same story:
  `python3 tools/slides.py > docs/slides.html`. Plain SVG, no
  libraries.
- `docs/architecture.html`: the four spaces and the lifecycle on one
  page.
- `docs/ucl-primer.md`: the configuration format, and the rules
  shtetl adds to it.
- `docs/configuration.md`: every setting and recipe key, how a file
  is read and how a recipe's files stack, with examples that `make
  check` runs against the built shtetl (`tools/doccheck.py`).
- `probes/`: the M0 probes as scripts for the box: `sudo sh
  probes/run.sh`. See `probes/README.md`.

## Building

    make            the portable build
    make check      its unit tests and the command line end to end
    make gate       ASCII and cstyle, before a commit
    make freebsd    the FreeBSD build, linking the textproc/libucl port
    make xcheck     the FreeBSD sources compiled for FreeBSD, on the mac

The portable build compiles libucl from a FreeBSD source tree's
`contrib/libucl`. On FreeBSD that is `/usr/src`; elsewhere, name a
checkout once with `export FREEBSD_SRC=/path/to/freebsd-src`. The
tests are planned in `tests/MATRIX.md` before they are written; what
only real pools can show runs on the box (`tests/box/README.md`).

BSD 3-Clause; see `LICENSE`.
