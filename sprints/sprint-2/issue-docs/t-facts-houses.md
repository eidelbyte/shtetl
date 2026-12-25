# t-facts-houses: the facts page 1 shows

## What was built

`shtetl facts` now says what page 1 and its details pane show (plan
3), beside what status says. Each fact is read where it lives, at the
request, and nothing is kept for it.

- `outer`: true when the daemon runs in outer space.
- A foundation's `made`: its newest version's creation, in seconds
  since the epoch. Its `schedule`: its lines in /etc/crontab, each as
  written, the five fields or an @ word (Q-T4).
- A house's:
  - `frozen`: true when its stall is a freeze.
  - `foundation` and `on`: the foundation version its active version
    is a clone of, read from the version's origin.
  - `booted`, of a system: the version of it that the host runs.
  - `jail`, of a container: true when the kernel says its jail runs.
  - `made`: its active version's.
  - `versions`: each complete version in the run and the lake, oldest
    made first, with `made`, `snapshots`, `run` and `lake`.
  - `left`: the snapshots of it that the lake lacks, the beam bar's
    count (Q-T6).
  - `sees`: what its jail sees, by path, with `house`, `data`, `at`,
    `in` and `ro`.
  - `layers`: its recipe's layers, nearest last, as show names them.

A fact that cannot be read is said as "house H: why", and the rest is
written, with exit 1. A failed house, left out at the start, gets only
what status says of it. An empty list is left out, as an empty queue
already was.

1. src/core/crontab.c, new, reads /etc/crontab as cron does
   (usr.sbin/cron/lib/entry.c's load_entry, lib/env.c's load_env):
   - A setting, NAME = VALUE, is read before an entry, so a line whose
     first word ends at an `=` is none, however its words look.
   - A comment, a blank line and every other command are none too.
   - A schedule is an @ word or five fields, then the user, then any
     of cron's -n and -q, then exactly four words: `shtetl` or a path
     ending in `/shtetl`, `roll`, the foundation and `--scheduled`.
   - Its fields are drawn together by single blanks, in place.
   - A line of thirteen words or more is none, since the longest entry
     that rolls has twelve.
   CLAUDE.md names this line as the third text contract, and
   docs/configuration.md tells the person which form shtetl reads.
2. src/core/host.h gains sh_host_jail, jail_getid(3) on FreeBSD
   (libjail, linked with the ZFS libraries), and in the fake the file
   tests/bin/jail keeps for a running jail, as tests/bin/jls reads it.
3. src/core/house.c gains the readers:
   - sh_house_frozen, with the word frozen now one constant, used
     where a freeze and a revert write it.
   - sh_house_booted, which SY16's other_booted now uses too.
   - sh_house_on, from the active version's origin.
   - sh_house_sees, the jail's views as its block would mount them,
     with nothing mounted. The selection and its check for a path
     seen twice moved out of house_views into sees(), which both
     use.
   - sh_house_kept, the versions and what the lake lacks.
4. The daemon passes its crontab, SH_CRONTAB, to sh_daemon_run, so
   the tests give a scratch file.

## Decisions

- Whether a jail runs comes from the kernel. The plan said the daemon
  knows it since it started the jail, but the daemon keeps no record
  of that, and a record would be state beside the data.
- `made` is the creation of the version's newest create or update
  snapshot, the one that makes it complete. A received snapshot keeps
  its creation, so the lake's copy says the same time.
- A version's snapshots are counted on the run where the run holds
  it, else on the lake. They are counted whole, not sorted by kind:
  the bar counts every snapshot (Q-T6).
- What the lake lacks is counted from ZFS, as the plan's table says,
  and not from the beam's plan, which forgets what a failed top
  lacked. It counts the snapshots of the run's version tops and of
  data/H's root whose guid the lake's copy of the same name does not
  hold. Snapshots of one createtxg are counted once, so a save of the
  version and the own data together is one unit, and so is a house's
  create snapshot. A top's children are not read: every snapshot of a
  version is taken -r, so the top's stands for its tree.
- The fake gave each snapshot of one sh_zfs_snapshot call a createtxg
  of its own, against its contract and against ZFS, where every
  snapshot of one lzc_snapshot call is made in one sync task
  (dsl_dataset_snapshot_sync_impl sets ds_creation_txg = tx_txg). It
  now gives them one. A new Z5 cell holds the box's libzfs to the
  same, and no other reader of createtxg compares snapshots of one
  call, so nothing else moved (make check passes whole). This is a
  fix to a sprint-1 fake that is pushed, so it lands here, where the
  first reader of it was written.
- What a jail sees is read for containers only, from the active
  version's house.conf, which is read from its snapshot. One change
  in house_views: a path seen from two datasets is now refused before
  any view is mounted, where before the views sorted ahead of it were
  mounted first.
- The layers are resolved with a quiet sink. A recipe that is refused
  leaves the layers out, since the house's queue says the refusal
  already, once, as status says it. A recipe that is not there gives
  no layers and nothing said, as its queue says nothing.
- The crontab is read only when there is a foundation, since nothing
  else uses it. A crontab that is not there is said as "FILE: why".
- In check_house, web's house.conf is taken from its snapshot to make
  its block fail (N13, N9). Its facts then truly cannot say what its
  jail sees, so facts says so at each status read. The tests' facts
  reader now keeps what it is told (facts_said) instead of writing it
  to standard error, and that test checks the line (FA27).

## A finding: a run with no lake (Q-T8, ruled)

The spaces allow a run with no lake, and the daemon then starts the
run's houses with no lake in their environment, rightly, since the run
is authoritative; the acts that need the lake refuse with "no lake
space". As first written, sh_house_kept built the lake's names from
that environment, so `shtetl facts` would have crashed the daemon in
that state. Every way out added a test of the lake, which the rules
say to ask about first, so it was asked (Q-T8), and ruled the same
day: "ok Q-T8 is fine", taken as the recommendation. With no lake, a
house's versions are the run's alone, their snapshots counted there,
and left is left out, as the beam is. sh_house_kept tests the lake in
three places: the lake's tops are read only where there is a lake,
and a run's top and the own data are compared with the lake only
there. FA29 holds it, and each of the three tests, taken away, crashes
check_house there.

## Tests

- tests/check_crontab.c, new (FA10 to FA14): five fields and an @
  word, the command bare and by its path, two lines of one
  foundation; cron's options; every line that is none, a setting
  whose words would read as an entry and a line of fourteen words
  among them; a crontab that is not there.
- tests/check_daemon.c: FA15 and FA16, the schedules from the daemon's
  crontab and the crontab missing, with and without a foundation;
  FA17, a foundation's made; FA18 and FA19 in family OS, booted where
  the host's root is box's version, and in outer space outer and no
  booted; FA20 to FA23 and FA26 on the full daemon; FA21, FA22 and
  FA26 on the frozen clone app, and its refused recipe; FA27, web's
  house.conf moved aside for one read.
- tests/check_house.c: FA25 on nginx and apache (family NS); FA28 on
  the failed house of H18; FA27 in N13; and test_facts, new, for
  FA20, FA22, FA23 and FA24: web made on g, copied to the lake by hand
  as the beam copies, then a save and a snapshot, an older version the
  lake alone keeps, another house's version and an incomplete one;
  then FA29, the same read with no lake.
- tests/zcells.c: Z5's three snapshots at once share one createtxg.
- Breaks tried, each failing its cell and nothing else: the crontab's
  word limit dropped (FA13); the createtxg dedupe dropped (FA24); the
  jail always true (FA20); the spaces' order swapped, so the lake
  counts first (FA23); `in` written where it is empty (FA25); outer
  never written (FA18); booted inverted (FA19).

## Verification

On the mac: make check passes all 25 programs and doccheck (40
commands, 17 examples); the gate is clean; tools/xcheck-freebsd.sh
passes every source, now with libjail's jail.h standing in for
/usr/include's, ahead of the kernel's sys/jail.h.

One run of check_house during the breaks failed H6 (check_house.c,
"install -y -- nginx (resolv.conf)" with no tmux), a cell the break
could not reach. Eleven runs since, three of them right after a full
rebuild, passed, so it is recorded here and not explained.

On shtetl-sys at e291b2a, on 2026-12-25, the code before Q-T8's
three tests of the lake (the same code but for them): make
check-freebsd passes
all 25 programs, check_crontab and Z5's new cell against libzfs among
them (doccheck skipped, no python3 there). Then the new build's daemon,
run in place of the installed one, answered `shtetl facts` with exit
0, and each new fact was held to what ZFS says:
- box's schedule, "0 0 31 2 *", from a line added to the real
  /etc/crontab for the read, its fields separated by tabs; a date that
  never comes, so cron would never run it. The file was put back after,
  byte for byte.
- box's made, its newest version's creation, which the lake's copy
  shares: a received snapshot keeps its creation, as dmu_recv.c passes
  the stream's drr_creation_time to the snapshot it makes.
- s2sys on box at 06_20_36Z-pkg, its active version's origin; its two
  versions oldest first, each made at its newest create or update
  snapshot, with 2 and 3 snapshots, on the run and the lake; no left,
  since every guid of the run's is on the lake; its layers; no booted,
  the host running zroot/ROOT/default; no jail key, being a system.
- The box's own ZFS gives the snapshots of one call one createtxg: a
  version's and data/s2sys's create share 7238, and each save shares
  its txg too, as the fake now does.
The installed daemon was started again afterwards.

On shtetl-sys at 6078b49, the commit, with Q-T8's tests: make
check-freebsd passes all 25 programs again.

Deferred to t-box, or to a box that has them: a container's jail read
by jail_getid, and booted for a system the host runs. shtetl-sys has
no container, and its root is no version. The mac covers both through
the fakes (FA19, FA20).

## Gotchas

- A status read in the tests now reads ZFS through facts_of. A
  failure armed with zfake_fail for a call facts makes (children,
  snapshots, user, snapinfo, created, origin) is taken by that read
  if a status read comes between the arming and the act. No test
  does that today.
- The lake's copy of a version carries shtetl:house only because the
  beam gives it in the send, and its snapshot's kind only because the
  beam sets it after; a send carries no properties. A test that copies
  by hand must do both, as test_facts does.
- The TUI reads none of the new facts yet. FROZEN, BOOTED, MADE,
  SCHEDULE and the beam bar come with t-houses.

## Commits

- a9268d0 questions: Q-T7's rewrite restated, Q-T8 ruled
- 6078b49 t-facts-houses: the facts page 1 shows, read where they
  live
