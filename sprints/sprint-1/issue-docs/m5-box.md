# m5-box: M5 on the box

## What was built

tests/box/build.sh goes on after Q19 (m5-queue) with what M5's issues
owed the box, two new parts, revert() and conflicts(), and a few
changes before them:

- s2app's recipe (app_recipe) gains, from its create: www, a dataset
  of its own (O22); a command piece changing operator's line of
  master.passwd (E16, W21); one writing 3 GiB from /dev/random into
  /root/o19 (O19's stream); and the derivations of pwd_mkdb's three
  files, etc/pwd.db, etc/spwd.db and etc/passwd, from etc/master.passwd.
  A container's pieces run once, at its make, so what they wrote is in
  its first save, which every roll's clone form replays: that is what
  puts a conflict at the root's conflicts gate (W21) and what makes the
  first stream of any version of s2app long. W16 writes /www/t beside
  /root/w16.
- revert(): something written in both of s2app's datasets after Q19
  and saved. Then shtetl restore s2app of its second version, W16's,
  which the lake alone holds (the run keeps 1); streaming() watches the
  beam's status for the restore's first stream, the one that makes the
  version's top on the run, and the daemon is sent SIGTERM while it is
  under way: its stop signals the stream's process group, which cuts
  the receive as a crash would (O19, O12's box half). Then the daemon
  started again, which must take the partial version away. Then the
  restore asked again (O30, O16, O22): frozen on the second version,
  the third destroyed on the run and then the lake at the convergence,
  the second's www promoted, the lake's copy given the restore's update
  snapshot, box's versions kept; then shtetl roll s2app, a fresh build
  under the third version's name, from the second's saves.
- conflicts(): two update rolls of box, each changing a line of
  master.passwd by a command piece (a pkg roll runs none). E16: s2app,
  a user added in it, rolled by the queue onto the first, www's line
  changed: master.passwd merged by -m, pwd.db and spwd.db answered keep
  by shtetl and remade by pwd_mkdb. Q11: s2app frozen through the
  second's arrival. W21: s2app rolled from a terminal, a tmux pane of a
  server of its own, operator's line changed on both sides: the picker
  opens at the root's conflicts gate, the clone there with the run's
  record and no shtetl:house; the daemon stopped and started again; the
  queue's roll onto the same version, from no terminal, stalls on the
  same conflict, and the house log shows two aborts, the start's and
  the undo's. E10 and W19: rolled from the pane again, the picker
  answered f on its first row, master.passwd, and w; operator's line
  as from had it in both master.passwd and pwd.db; the pane read for
  zfs_rebase's advice.
- down(): each roll of s2app timed, asked to active, its jail down for
  all of it (plan 16).
- pool_up(): open zfs_rebase runs a cut run left aborted first, and the
  containers destroyed with -R, since a version's www may be a clone of
  another's.

## Decisions

- s2app carries www, the pieces and the derivations from its create
  rather than a third container rolled twice beside it (m5-revert's
  Owed offered both): fewer rolls, and W16, H20 and Q19 read the same.
- The cut is the daemon's stop, SIGTERM, not SIGKILL: the stop kills
  the stream's process group, and the receive is interrupted as a
  crash would leave it, and the stop is what R9 and N15 already use.
  The cut has to fall in the first stream, which makes the top and
  carries -o shtetl:house: hence the 3 GiB at create, not after it.
- W21's "nothing said" at the start cannot be read alone on the box:
  the attended roll lifted s2app's freeze, so the start's convergence
  has the queue roll it at once, from no terminal, into the same
  conflict. The cells read the start through what the queue's roll
  finds and leaves: its name free (it reached the gate), two aborts,
  no record or marker left, one line in syslog, the queue's stall.
- W22 (the daemon stopped between the root's clone form's done and its
  placing) is deferred: nothing outside the daemon can stop it in that
  window. It needs a fault point, a dtrace stop on roll_place's entry
  where the binary keeps the symbol, or a debug hook; check_hroll.c
  holds it over the fake.
- O28 (a roll asked at once after the restore) and O16's "its www a
  clone of the newer one's" before the prune are not read: the prune
  follows at the restore's own convergence, too soon to catch. O22 is
  read after it.
- The attended rolls run in a tmux server of build.sh's own (-L
  shtetl-box), killed with the pool, so a run cut short leaves no pane.

## Findings

- Q-R4 (open-questions.md): a revert's first convergence fails on the
  restored version's own data. The restore makes s2app's restored www
  on the run a local clone of the newer version's www, so its only base
  in common with the lake's copy is its origin, in another filesystem;
  OpenZFS sends that as a clone stream and refuses it into an existing
  filesystem, EINVAL (dmu_send.c, dmu_recv.c:720). The prune promotes
  it at the end of that convergence, and the retry a minute later
  sends it. O30's three cells on that convergence fail until it is
  ruled.
- O19 on real ZFS: the cut top kept shtetl:house, set locally: a clone
  stream cut part way kept its -o property (Z19's note was of a whole
  stream and canmount). The marker made the start take it away either
  way.
- zfs_rebase loses a stop asked before its picker opens (the tool's,
  freebsd-development; not filed there yet). In m5-box's second run
  W21's stop hung for half an hour: service shtetl onestop waited on the
  daemon, the daemon in sh_job_stop's waitpid on zfs_rebase -c -m -i,
  zfs_rebase waiting on its picker, the picker reading the pane. The
  daemon's SIGTERM to the job's group had come while zfs_rebase -c was
  still checking the run, before the picker was forked (the pane then
  showed -c's report, not the picker). During a run zfs_rebase catches
  SIGINT, SIGTERM and SIGHUP as a flag, zr_apply_stop (src/run.c
  on_signal, signals_install), read at the phase boundaries; the
  conflicts gate's launch of the -i child (src/run.c, zr_launch on the
  -c path) does not read it, so the picker opens and the tool waits on
  it, and nothing sends a second signal. A SIGTERM sent to the picker
  by hand ended all three. The fix is the tool's: the gate leaves the
  child unopened, the gate standing, when a stop came in before it.
  On shtetl's side the stop waits on a job without bound, which is
  right while zfs_rebase applies (it stops at its next boundary).
  build.sh's W21 now stops the daemon only once the picker's frame is
  in the pane.
- The person's terminal after an attended roll (E10's pane): no advice,
  as Q-A1 ruled, then the command's exit 0; but zfs_rebase -c's check
  report, fifteen lines ("the manifest, 5 actions", "done 5", "pending
  0", ...), and the -m and result lines reach it before. Not advice, so
  not Q-A1's; a person reading shtetl roll's output gets the tool's
  bookkeeping. Noted, not asked.

## Gotchas

- pw logs every change to /var/log/userlog. A foundation whose command
  pieces run pw adds that file, and so does a container that runs pw:
  an add/add conflict -m cannot merge and no derivation covers. The
  first run met it (E16 stalled "replay: exited 1"); box's pieces now
  remove theirs. A person's recipes will meet it the same way.
- A foundation's update roll runs every command piece again (make
  distribution has put etc back); a container's roll runs only the
  pieces new since its version was made.
- The picker's q asks when answers are unsaved ("s save+quit d
  discard+quit other cancel"); attended_end() answers d.
- A run cut at a picker leaves zfs_rebase's run open and its holds on
  the old version: the next pool_up() aborts it before destroying.

## Verification

sh -n and the 80 columns on the mac; then build.sh in the dev VM,
SEND=no, each run's commit built there with make freebsd, the logs
copied back. Four runs, the first three at commits amended since:

- The first (local 763e38a, its log kept out of the repository): 123
  ok, 19 failed. O19 passed whole, the cut top keeping shtetl:house.
  O30: Q-R4's three cells. E16 stalled on /var/log/userlog (Gotchas),
  and Q11, W21 and E10 failed after it on the version names it left
  behind, though W21's start, abort and stall cells passed. E10's
  picker took f and refused w, userlog unanswered, and the fallback's
  q asked and was not answered, so the picker stood until pool_down.
- The second and third stopped in pool_up: the lake's s2app versions,
  one's www a clone of another's, refused zfs destroy -r (now -R);
  then the first run's E10 left zfs_rebase's run open and its holds on
  s2app's version (now aborted first).
- The fourth attempt, at f31014c: 139 ok, 3 failed, Q-R4's, but W21's
  stop hung on zfs_rebase's lost stop (Findings) until the picker was
  sent SIGTERM by hand; at_picker now waits for the picker's frame.
- The record, at af3cc46 (tests/box/results/build-20261203T192843Z.log):
  139 ok, 3 failed, the three O30 cells of Q-R4, in 18 minutes. syslog
  held R6's patch line, H20's piece line, the beam's EINVAL of Q-R4 and
  W21's queue stall, each expected. s2app was down 25 s for W16's roll,
  50 s for the fresh roll after the revert and 94 s for E10's attended
  roll, the picker's time in it (plan 16): its 3 GiB replayed by the
  real zfs_rebase in each.

## Owed

- W22, as above.
- O30's three cells, on Q-R4's ruling. Q-R4 was ruled on 2026-12-22
  (plan 18). A house's own data now keeps one line of snapshots
  outside its versions, and a revert rolls it back, so the clone that
  the lake refused no longer exists. revert() is to be rewritten for
  that once m5-own-line is built, and a nested pair is to be added
  once m5-nest is built (both are now required by this issue).
- zfs_rebase's lost stop, to the tool's project.
