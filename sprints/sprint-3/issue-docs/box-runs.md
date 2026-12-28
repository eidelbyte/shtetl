# The box runs in the new recipe format

The commit is "box: the runs written in the new recipe format"
(47e6a2b): tests/box/build.sh and tui.sh.

## What changed in the runs

The old runs changed a recipe between two rolls to make something
happen. A roll reads the stored recipe now, so that no longer does
anything, and the same things are brought about in other ways:

- What changes from one build of the foundation to the next comes from
  a patch repository its recipe names, a git repository the run makes
  in zconfig. Two patches of one line make the conflict (R6, R7), and
  a patch of etc/master.passwd the conflicts a container meets (E16,
  W21, E10, TA15, HO4).
- A roll that fails is made by the container's derive script, which
  fails, or writes where it may not, when it finds a file the run put
  in the container (H20, Y10).
- The stop in a script (R9) is of the foundation's first roll, as only
  a first roll runs scripts. A create that fails at a script is new.

## Gotchas

- The daemon is restarted once the stand-in houses are destroyed: the
  start's convergence prunes the foundation's copy, which H17 expects.
- A helper whose output is compared must not print its commands there.
- tests/vm/run.sh still writes the old format. It is changed with step
  11, which needs its machine; until then it does not run.

## Found on the way

`make distribution` puts the stock files of /etc back at every build
of a foundation, so what the recipe's files/ and setup/ did to such a
file is lost at the first update. The question for the author is in
recipe-format/open-questions.md.

## How it was verified

On shtetl-dev, FreeBSD 15.1: make check-freebsd, 24 programs;
tests/box/run.sh, 163 ok, 0 failed; tests/box/build.sh at 47e6a2b,
249 ok, 0 failed (tests/box/results/build-20261228T043743Z.log). The
run before it, at 863eb61, had 246 ok and 3 failed, all three the
script's own: the two gotchas above.
