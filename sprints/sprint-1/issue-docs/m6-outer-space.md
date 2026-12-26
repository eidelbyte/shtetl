# m6-outer-space: the system the host runs, through outer space

## What was built

The author ruled on 2026-12-24 (plan 18, Q-O1 to Q-O5) how outer space
behaves: the wait after a failed start, a person's commands there,
activation's save, a live save, and the snapshot the copy is made of.
The cells of family OS, and Z25 to Z27, were written before the code.

1. The ZFS layer (zfs.h, fbsd/zfs.c, zfake). It has four new calls.
   `sh_zfs_referenced` reads a filesystem's referenced bytes.
   `sh_zpool_create` makes a pool on one disk with no cache file and
   the given properties on its top. `sh_zpool_destroy` destroys a pool,
   and `sh_zpool_bootfs` sets the pool's bootfs. Family Z runs them over
   the fake in make check, and over a memory disk of their own on the
   box (tests/box/run.sh, the pool s2zc).
2. The host (host.h, fbsd/host.c, tests/hostfake.c). This is new. It
   gives the dataset at `/` by statfs(2), attaches and detaches a
   swap-backed md(4) disk, reroots by setting vfs.root.mountfrom with
   kenv(2) and sending init SIGEMT, and reboots by sending init SIGINT.
   A refused reroot puts the old vfs.root.mountfrom back. The fake
   reads the root from FAKE_ROOT and logs each act to FAKE_LOG.
3. The entry (outer.h, outer.c). `sh_outer_enter` does the entry as
   one call, which a job forks. It takes the tree of the dataset at `/`
   and snapshots all of it at once as `<date>-outerspace`, of kind
   outerspace. It makes a disk of twice the tree's referenced bytes,
   rounded up to a GiB, and the pool shtetl-outer on it with its top
   canmount=off. It sends each filesystem whole below
   shtetl-outer/root, and sets canmount=off on a copy whose source is
   off, since the receive gives every copy noauto. The root's copy gets
   the record. Then it reroots onto shtetl-outer/root. A failure
   destroys the pool and detaches the disk that the entry made. On a
   root no house owns, the snapshot is destroyed once the copy is made,
   and also on a failure. `sh_outer_find` reads the record back from
   the dataset at `/`.
4. The houses (house.c, house.h). A roll of the system the host runs
   is now outer space's entry instead of "S: booted". Its job is one
   forked step, "house S rolling outer space". A failure goes through
   the roll's own failure path, so S is stalled, said once and the
   notifier told. Success leaves S as it was and tells an attended
   person 0. A restore of the booted system checks the version as any
   restore does, then enters outer space, "house S restoring outer
   space". `sh_house_activate` refuses a container, a busy house and
   the system the host runs, and otherwise enters, "house S starting
   outer space". With he_outer set, no container's jail starts. The
   replay leaves out every snapshot of kind outerspace before
   roll.depth counts.
5. The prune (prune.c, prune.h). At a convergence's end, before the
   keeps, each run version's outerspace snapshot is destroyed once the
   snapshot after it has arrived in the version's copy on the lake. The
   lake's copy goes first, and a refusal there keeps the run's.
6. The setting (site.c, site.h). shtetl.conf gains `outer { wait = N;
   }`, an integer of -1 or more, 3600 built in, read by
   `sh_site_wait`.
7. The daemon (daemon.c, daemon.h). `shtetl activate SYSTEM` is a new
   verb. At its start, the daemon reads the record before it finds the
   spaces. In outer space it sets he_outer, and its idle points ask no
   house the next version but call `outer_next` instead. That asks the
   record's act once no house is busy, and when no house is busy
   again, sets bootfs to S's active version and asks init to reboot. A
   start refused in outer space waits outer.wait, with SIGTERM and
   SIGINT back to their defaults, and then asks init to reboot.
8. The docs. docs/configuration.md gains the `outer.wait` row, the
   form "a wait", which says what outer space is and how to answer a
   booted roll's conflict (OS15), and `outer` in the settings example.
   The plan gains "As built (m6-outer-space)" in 7.3.

## Decisions

- In outer space no house takes the next version waiting. A
  container's roll begun at the start would hold the foundation's copy
  that the system's roll needs, and the system's roll would be refused
  "S: web is rolling on F". The daemon asks only the record's act, and
  a person may still ask anything by hand (Q-O2). PROPOSAL.
- The end waits until no house is busy, so that the reboot cuts no act
  a person asked by hand in outer space.
- A refused act ends outer space at once: the reason is said, bootfs
  is set to S's active version, which is the one it was, and the
  machine reboots. PROPOSAL.
- A refused bootfs is said, and the reboot is asked all the same. The
  machine then comes up on the version it booted. After a roll, S's
  active version is then not the booted one, and `shtetl activate S`
  puts that right. PROPOSAL.
- The reboot does not wait for the beam. A roll's new version and an
  activation's save reach the lake at the next start's convergence.
  The run is authoritative, so nothing is lost meanwhile.
- `shtetl activate` has no name check of its own. A name that is no
  house's is "no such house", whatever it is, as for save and freeze.
  OS5's cell says so now.
- The memory disk is asked with MD_AUTOUNIT alone. md.c drops
  MD_COMPRESS for a swap-backed disk, whose pages are taken only as
  they are written anyway. Twice referenced is enough because the
  sends keep blocks compressed (LZC_SEND_FLAG_COMPRESS).

## Findings, not built

1. Where sh_daemon_listen or sh_zfs_open fails in outer space, main
   returns before sh_daemon_run, so the daemon does not wait and does
   not reboot. The machine stays in outer space, and syslog says why.
   Moving the wait into main would cover it, at the cost of main
   reading shtetl.conf. I left it, since both failures are rare and a
   person is needed then anyway. The author agreed to the fix on
   2026-12-25, and m6-outer-wait built it (9c3020f): main opens ZFS
   first, and a refusal that leaves the lock the daemon's own waits
   outer.wait.
2. An attended roll's reply is sent when the entry's step ends. init's
   reroot revokes the terminals before rc.shutdown stops the daemon, so
   the person's terminal may be gone before the reply is read. m6-vm
   will show it.
3. A wait above 2^32 - 1 seconds is cut short by sleep(3)'s unsigned
   argument. That is more than 136 years, so I left it.
4. The fake's file keeping copied a booted dataset's files, the host's
   own. The entry's first test run snapshotted a root the fake had
   booted at `/` and walked the Mac's root filesystem. It wrote
   nothing there, since `/` is read-only to the test, and I stopped the
   processes. On a FreeBSD box run as root, an unmount could have
   renamed `/usr/local`. zfake now keeps no files of a dataset that
   zfake_boot booted, as its header already said.

## Tests

- check_zfs: Z25 (referenced), Z26 (create and destroy), Z27 (bootfs).
- check_outer: OS1, OS3, OS4 (the entry, its copy and its record), OS6
  (each step refused, and what it made taken away), OS20 (a root no
  house owns).
- check_hroll: OS1 and OS2 (the booted roll's entry, and busy
  meanwhile), OS3 (the restore's entry, the version refused first),
  OS6 (a roll stalled and the notifier told, a restore said only),
  OS18 (the replay with roll.depth 3), and OS4 and OS5 (activate's
  entry, busy, failure and "booted").
- check_house: OS17 (a live save of the booted system).
- check_prune: OS19 (kept while newest or not arrived, a refusal on
  the lake, then destroyed lake first).
- check_site: OS16.
- check_daemon: OS4, OS5 (activate's refusals and entry), OS7, OS8,
  OS10 (the start in outer space, an activation's save, bootfs, the
  reboot, a command answered), OS8 (a refused roll), and OS9 (wait 0,
  -1, 1, and a stop while waiting).

## Verification

On the mac, make check passed all 23 programs and doccheck, make gate
was clean, and tools/xcheck-freebsd.sh passed every source.

On shtetl-dev, at 3a2e39e, run.sh gave 156 ok and none failed
(tests/box/results/20261224T212617Z.log). Its make check passed
check_outer, check_hroll and check_daemon on FreeBSD, and Z25 to Z27
passed over libzfs on a memory disk of their own. m6-vm's cells
(OS1, OS4, OS8, OS11 to OS14) were owed.

m6-vm passed on shtetl-sys at 70737c7, 50 ok and none failed
(tests/vm/results/20261225T052154Z.log). An activation, a roll and a
roll that fails each went through outer space and came up on the
version they should, OS1, OS4, OS8, OS11, OS12 and OS14 among the
cells run. OS13 was read in the code (issue-docs/m6-vm.md). The issue
is tested.

## Found by m6-vm

m6-vm's second attempt on shtetl-sys (issue-docs/m6-vm.md) stopped at
the activation's entry, before any reroot. libzfs's zpool_create
enables no feature, unlike zpool(8)'s create, so the pool on the
memory disk refused the root's stream with ENOTSUP. The Z26 cells had
made a pool and destroyed it, and none had sent a stream into one.
sh_zpool_create now enables each feature the kernel supports, from
libzfs's spa_feature_table, as zpool(8) does (576d24c). Z26 gains a
row, a whole stream from the box's pool landing in the new pool. On
shtetl-dev over libzfs, family Z gave 118 ok and that row failed on the
old code, and 119 ok on the fix. make check, make gate and xcheck pass
on the mac.

The failure was said as the sender's "Interrupted system call", which
hid the receiver's reason. That is m6-vm's finding 4. The author
agreed to the fix on 2026-12-25: zz_stream now takes a sender's EINTR
as its EPIPE, a receiver that stopped, since dmu_send.c gives a write
that failed inside its loop as EINTR, and names the receiver's errno
(182c5ee). Z14 gains a row, a whole stream onto no parent, refused
with the receiver's "No such file or directory". On shtetl-dev over
libzfs, family Z gave 119 ok with that row failing on the old code,
and 120 ok on the fix. make check, make gate and xcheck pass on the
mac.

## Found by t-sys

Sprint 2's t-sys (sprints/sprint-2/issue-docs/t-sys.md) asked a
system's restore from the TUI on shtetl-sys, and it was refused inside
outer space, "outer space: no lake space", the machine back on the
version it ran. Every house's start in outer space forks nothing, so
it ends inside the daemon's start, and the idle hook asked the act
there, before the beam was started; the restore asks the beam. m6-vm
never asked a restore through outer space, and family OS's daemon
test asked only an activate and a refused roll. The act is now asked
once the start is over: outer space found is OUT_FOUND until then,
and the start makes it ready after the beam's start (6c1b9db). The
daemon test asks a restore there, refused by the house as its version
is not the lake's; it fails on the old code. The restore from the TUI
passed on shtetl-sys with the fix. make check, make gate and xcheck
pass on the mac.

## Commits

- f56a5f4 sprints: outer space as ruled, Q-O1 to Q-O4
- 2103774 matrix: family OS, outer space
- 46d685b sprints, matrix: outer space's snapshot (Q-O5), and its pool
  cells
- 3a2e39e m6-outer-space: the system the host runs, through outer space
- 576d24c m6-outer-space: outer space's pool made with every feature
- 182c5ee m6-outer-space: a receiver's refusal named, not the sender's
  EINTR
- 6c1b9db m6-outer-space: outer space's act asked once the daemon is
  up
