# m7-status: status and syslog

## What was built

`shtetl status` already showed each actor's state, the step under
way, a stall's step and reason, and the beam's failures (cells D1,
A8, F5, F13, F14, H15, O15, B23 and P22). On 2026-12-23 the author
ruled what the rest means (plan 18): the beam's lag is the number of
versions it has left to copy. The cells ST1 to ST13 of
tests/MATRIX.md were written before the code (e0c0fd2).

1. A NAME (daemon.c, act_status). `shtetl status NAME` shows the
   lines of that foundation or house alone, with no spaces and no
   beam (ST1, ST2). A name of neither is refused with "N: no such
   house or foundation", the words `shtetl pkg` already uses (ST3),
   and an invalid name as every other command refuses one (ST4). Two
   words get the usage (ST5), which retires D4.
2. A house's queue (house.c). The walk that the queue makes, the
   foundation versions on the run's copy newer than a base, arrived,
   and allowed by the house's `ver` (plan 7.2), is now one function,
   waiting(). roll_next takes the first one it finds, as before, and
   the new sh_house_queued() takes all of them. Status shows them on
   a line after the house's own, "house H queued V1 V2", oldest first
   (ST6, ST7). The base is the version a roll of the house is on, or
   else its active version's origin, so the version under way is not
   listed (ST8). A house with no version yet, or whose version is a
   clone of none, has no queue line (ST9). A queue that cannot be
   read, such as a recipe that zconfig now refuses, is said as "house
   H: queued: why", the other lines are still shown, and status exits
   1 (ST10).
3. The beam's lag (beam.c). While it converges, its line is "beam
   converging STEP, N versions left". N counts the versions that the
   stream under way and the streams after it bring, where a version is
   a top's snapshot, counted once over all its datasets, and a resume
   or a clone is counted by its top (ST11). After a convergence that
   failed, the failure lines are followed by "beam retrying at HH:MM",
   the local time its timer is set for (ST12).
4. Syslog is unchanged. The issue's description asked for every
   message an actor tells to be logged once, but the author's rulings
   of 2026-10-20 came after it and keep syslog to errors, one line
   each, which was built in m3-logs and m4-beam. The ruling of
   2026-12-23 says so.
5. The box (tests/box/build.sh). The helpers that read a house's
   status line skip its queue line, which a frozen house with newer
   foundation versions now has.
6. The plan, 7.4 and 8.1, describes status as built.

## Decisions

- The queue is a line of its own after the house's line, so the state
  line stays as every test and the box read it. Its word is "queued",
  because "waiting" is already a foundation's state, waiting for its
  turn at the builder.
- Status reads zconfig for the queues, as the queue itself does. If
  houses exist and zconfig is not mounted, status says so once with
  the usual words, shows the rest, and exits 1.
- A house being made shows its queue once its version's root is in
  place. A create on V, with V2 already on the run's copy, shows V2
  queued, which is true, since the queue takes V2 once the create is
  over.
- In the count, each save of a container version is a snapshot of its
  top, so it counts as a version of its own. A container version and
  its saves are rarely in one pass.
- The retry time is the timer's, rounded up to the second and shown
  as local hours and minutes, since the wait is at most an hour. A
  pull or a restore asked while the beam is idle sets the timer to
  fire at once and leaves the shown time as it was, for the instant
  until the timer fires.
- "1 version left" is singular. The plural is the one branch that
  English asks for.

## Findings, not built

1. Each status call resolves each house's recipe from zconfig and
   lists the snapshots of its foundation's copy, as the queue does
   when it runs. On a host with many houses that is many reads per
   call, and the box's helpers call status every few seconds. I have
   not seen it be slow. Keeping the queues in memory instead would be
   state outside ZFS.
2. `shtetl status F`, for a foundation whose first roll failed and
   left no version, shows nothing and exits 0. The daemon still knows
   the foundation, and status shows no line for it without NAME
   either (F6).

## Tests

- check_daemon: ST1 to ST5 in the first session (web, a version made
  by hand, has no queue line); ST1 with a queue and ST10 in the
  attended-roll session, where app is frozen on s1 with s2 waiting.
- check_hroll test_queued: ST6 to ST9. web is frozen with V2 and then
  V3 newer, V3 first given a branch its `ver` refuses, and a snapshot
  that has not arrived is taken; a roll onto V2 leaves V3 alone; and
  app is checked just after its create is asked.
- check_beam: ST11 in B2, where v2 and v3 are sent, "2 versions left"
  at the first stream and "1 version left" at the last, and at B16's
  resume; ST12 through retried(), which every exact check of a failed
  convergence now passes through; ST13 in every "beam converged".
- I broke the code three ways to check that the tests can fail.
  Ignoring the version a roll is on fails ST8, counting streams
  instead of versions fails ST11, and listing the origin itself fails
  the queue's own tests, since the queue and status share the walk.

- The box (tests/box/build.sh): ST6 at Q11, where s2app is frozen
  and box's next version has arrived on the run. `shtetl status
  s2app` shows its state line, then that version queued, and exits 0.
  The streaming cell reads the beam's new line, "beam converging send
  ...", while s2app's restore is beamed.

## Verification

On the mac, make check passed all 21 programs, with doccheck at "40
commands, 17 examples", make gate was clean, and
tools/xcheck-freebsd.sh passed every source.

On shtetl-dev, at 4b69f38, build.sh gave 166 ok and run.sh 146 ok,
none failed. The queue line was not yet checked there, so I added ST6
to build.sh (49260a4). At 49260a4, build.sh gave 167 ok and run.sh
146 ok, none failed (tests/box/results/build-20261224T044326Z.log and
20261224T050330Z.log).

## Commits

- 47e7c9e sprints: no clock actor; the beam's lag in versions left
- e0c0fd2 matrix: families ST and SC, status and the scheduled roll
- 4b69f38 m7-status: status NAME, the houses' queues, the beam's lag
- 49260a4 m7-box: ST6 on the box, a frozen house's queue
- the box's logs, box: 146 ok and build: 167 ok, 0 failed
