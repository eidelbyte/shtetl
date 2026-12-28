# A system in the new format (step 11)

The system test, tests/vm/run.sh, makes a system from a recipe of the
new format on shtetl-sys, boots it, and has it update itself twice, the
second time with a failure.

## What changed

- The test's foundation is a build alone. The packages, the settings and
  shtetl itself come from the system's own recipe: `pkg`, `files/`, a
  quiz with one question, `setup-host/` and `setup/`.
- The system needs git, which fetches FreeBSD's source when it builds a
  foundation. Its first run stopped at "src: init: exited 127"; `git` is
  in its `pkg`, in common/host of the examples, and in golem's.
- The first stage removes what an earlier run left on the lake and in
  the container data too.

## Found

- An update whose packages cannot be reached fails only when pkg has a
  repository it cannot reach (it exits 3). With no repository at all,
  `pkg install` finds what is installed up to date and exits 0, and the
  update went through. That was the test's mistake: it now gives pkg a
  repository at a path that is not there.

## Verified

On shtetl-sys: tests/vm/results/20261228T085932Z.log, at 656a3b9, "52
ok, 0 failed". The five stages, in order: the system created and booted;
its quiz's answer in it, its own files and its packages carried through
an update that it made of itself; the failing update left it on the
version it had, stalled, "pkg: exited 3"; back to the image's root.

The rc scripts, hosts, ssh keys and boot loader of the new system are
the recipe's; nothing is copied from the image but shtetl, zfs_rebase
and its picker.
