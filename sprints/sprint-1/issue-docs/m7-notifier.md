# m7-notifier: the notifier

## What was built

The author ruled on 2026-12-23 (plan 18) that a notifier's plug-in is
a program that shtetl.conf names, which may live in zconfig itself,
and that shtetl runs it at each stall with one line on its standard
input. The cells NO1 to NO10 of tests/MATRIX.md were written before
the code.

1. The setting (site.c, site.h). shtetl.conf gains a section,
   `notify { program = "..."; }`. The value is an absolute path, or a
   path in zconfig that passes the import rule (`sh_syn_relpath`).
   `sh_site_notify` returns it, or NULL where none is given.
2. The notifier (notify.c, notify.h). `sh_notify` reads shtetl.conf
   from zconfig as it is at that moment. Where notify.program names a
   program, it opens notify.log in the log directory and runs one job
   on the daemon's kqueue. The job's one step is a forked call. That
   call runs the program as its own child with no arguments, writes
   the line to its standard input, and waits for it. The line is the
   stalled object's status line, "house H stalled WHY" or "foundation F
   stalled WHY". A program that cannot be run exits 127, as sh(1)'s
   does, and its reason is in the log. A failure is said to the error
   sink, syslog in the daemon, as "notify: exited N".
3. The three stall sites call it: a house's failed roll
   (`roll_stall`), the queue's refused ask of a house (the "next:"
   stall in `sh_house_next`), and a foundation's failed roll
   (`roll_back`, after its first-roll return).
4. The Makefile builds notify.o and runs check_notify.
5. The docs. docs/configuration.md, section 3, gains the row, the form
   "a program", and the setting in its example, which doccheck runs.
   The plan gains "As built (m7-notifier)" in 7.4.

## Decisions

- The setting is a section, `notify.program`, not a top-level string.
  Every key at shtetl.conf's top other than the sections belongs to the
  default recipe (docs/configuration.md 3 and 6), so a top-level
  `notify` would have read as a recipe key. This is a PROPOSAL.
- No new field in the house or roll environments. Each stall site
  already holds the kqueue, the log directory, the error sink and the
  config root it read its recipe from.
- The program runs as a grandchild, not by exec from the forked call.
  The forked call's failure is told by the last line it wrote, so a
  program that exited 1 having written nothing would have been said as
  "notify: " and nothing more. Waiting for the program in the call
  gives "notify: exited N" every time. It also lets the call write the
  line after the program has started, so no line is too long for the
  pipe. SIGPIPE is ignored in the call, so a program that reads none
  of its input is no failure.
- Only stalls that a failure makes are told. A freeze, and the freeze
  a restore leaves, are the person's own acts. A foundation's first
  roll that fails stalls nothing, since nothing is left of it.
- Absolute paths are not checked beyond the leading `/`, since execve
  refuses what it cannot run.

## Findings, not built

1. Two stalls at once run two programs, and both append to the one
   notify.log, so their lines can interleave. Each run starts with its
   own "# notify" line. Stalls are rare, so I left it as it is.
2. The program inherits the daemon's environment and runs as root,
   from the daemon's working directory. The docs say it is run with no
   arguments, and say nothing more of its environment.

## Tests

- check_site: NO1.
- check_notify: NO2, NO3 (the run, notify.log, a foundation's line),
  NO7, NO8 and NO9. The program is a script that writes its argument
  count and what it read to a file the test reads.
- check_hroll: NO3's line at each of the four failed-roll cases of W8,
  NO4 at Q8 (told once, though the queue asks again), and NO6 for a
  freeze and a restore.
- check_roll: NO5 at F5's stall, and NO6 at F6's failed first roll.
- Breaks tried, each failing its cell: no call in `roll_stall`, none in
  the queue's stall, none in `roll_back`, and a call before the
  first-roll return.

## Verification

On the mac, make check passed all 22 programs, make gate was clean,
and tools/xcheck-freebsd.sh passed every source.

On shtetl-dev, at c587109, run.sh gave 147 ok, its make check passing
check_notify on FreeBSD, and build.sh 167 ok, none failed
(tests/box/results/20261224T085632Z.log and
build-20261224T085813Z.log). The box's shtetl.conf names no program,
so no stall there ran one, and none was meant to.

## Commits

- ce60837 sprints: systems as houses, and the notifier's plug-in
- ed4a33e matrix: family NO, the notifier
- e11c2a3 m7-notifier: a stall's line to the program shtetl.conf names
