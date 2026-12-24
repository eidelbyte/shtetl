# m6-lock: the daemon's lock, its process's own

## What the box showed

The m6-boot-envs build run of 2026-12-24 (build.sh at c36f72a,
tests/box/results/build-20261224T082417Z.log) passed every cell up to
O19. O19 kills the daemon while a restore's stream is under way, then
starts it again with `service shtetl onestart`. rc.subr found no
daemon by the pidfile and said "Starting shtetl.", but the new daemon
told syslog "already running" and exited. Every later cell that needs
the daemon failed with it, until the run's next start. The build run
before m6-boot-envs (build-20261224T044326Z.log) passed O19 with the
same procedure, so this was a race that the old code could lose, not
something m6-boot-envs made.

## The cause

The daemon took its lock with flock(2). An flock belongs to the open
file, and every child that fork(2) makes holds the same open file, so
every child the daemon forks holds the lock too. FD_CLOEXEC lets go
of it only where the child runs another program. The beam's job runs
a stream in a forked child, and that child forks again for the
sending half (zz_stream in src/fbsd/zfs.c). At the daemon's stop,
sh_job_stop kills the job's process group and waits for the job's
child, the receiving half. Nobody waits for the sending half. When
its parent died, it was still in the kernel's send, and it held the
lock for as long as it took to unwind. The next daemon started within
that time and found the lock held.

The same could happen on any host where `service shtetl restart` is
run while a stream or a forked call is under way. Nothing restarts
the daemon (plan 10), so the host would be left with none.

## What was built

1. `sh_daemon_listen` (src/core/daemon.c) takes a record lock over
   the whole file with fcntl(F_SETLK) instead. A record lock belongs
   to the process that took it, and a fork does not hand it on, so
   the lock goes when the daemon's process goes, whatever its
   children still do. EAGAIN, which FreeBSD and the mac both give
   when another process holds the lock, is "already running". The
   comment in daemon.h says so.
2. tests/check_daemon.c's `up` forked the daemon after taking the
   lock in the test's own process, and so relied on the very handing
   on that this removes. The daemon's own process now takes it, as
   main's does, and writes a byte on a pipe once it listens. The test
   sends nothing before that byte. D14 now wants the daemon's pid.
3. D29 is new. A child takes the lock and forks a grandchild, which
   keeps the descriptors and waits on a pipe. The child exits, and the
   test then asks for the lock, which it must get while the grandchild
   still runs.

## Decisions

- A record lock, not O_CLOFORK. FreeBSD 15.1 has O_CLOFORK, but the
  mac, where the suite runs, does not, and the core has no platform
  branches. A record lock is POSIX on both and says what the lock is
  meant to be: the daemon's, for its process's life.
- A record lock is dropped when its process closes any descriptor of
  the file. Only `sh_daemon_listen` opens the pidfile, once, so
  nothing closes another.
- The child that outlives the daemon is not chased. It is a send to a
  pipe whose reader is gone, and it ends of itself with EPIPE. The new
  daemon's start takes away the partial version it was sending into
  (O19).

## Tests

- check_daemon: D29, and D5, D14 and every other cell through the new
  `up`.
- Break tried: daemon.c back to flock, with the new test, failed D29 at
  the next daemon's listen, and the good file passed again.

## Verification

On the mac, make check passed all 22 programs, make gate was clean,
and tools/xcheck-freebsd.sh passed every source.

On shtetl-dev, at c587109, build.sh gave 167 ok, none failed, O19's
restart among them (tests/box/results/build-20261224T085813Z.log),
and run.sh gave 147 ok, none failed (20261224T085632Z.log). The cut
run that showed the fault is build-20261224T082417Z.log.

## Commits

- 749c020 matrix: D29, a forked child that outlives the daemon
- c587109 m6-lock: the daemon's lock a record lock, its process's own
