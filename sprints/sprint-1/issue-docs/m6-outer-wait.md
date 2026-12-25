# m6-outer-wait: outer.wait for a daemon refused before its start

## What was built

As ruled on 2026-12-25 (plan 18), for m6-outer-space's finding 1. A
daemon whose lock or socket could not be had in outer space returned
from main before sh_daemon_run, so it never waited outer.wait, and the
machine stayed in outer space until a person rebooted it.

1. main opens ZFS first, since outer space's record is read there,
   and then takes the lock and the socket.
2. sh_daemon_listen returns 1 for "already running", where the lock
   is another daemon's, and -1 for what the system says of a path.
3. On -1, main asks sh_daemon_refused, which finds the record at `/`
   and, where there is one, waits outer.wait and asks init to reboot.
   The wait is outer_sleep, which sh_daemon_run's end now shares.

## Decisions

- "already running" waits for nothing. The lock is another daemon's,
  which runs outer space's act itself; a second daemon started by hand
  there would otherwise reboot the machine under it once its wait ran
  out. This keeps the wait with whoever holds the lock.
- Where ZFS cannot be opened, nothing can say this is outer space, and
  nothing waits. The author allowed that case, and the one where the
  daemon never runs.

## Tests

- check_daemon: OS21. With the record at `/` and outer.wait 0,
  sh_daemon_refused asks the reboot, bootfs as it was. Without the
  record, it asks nothing.
- check_daemon: D5, the second daemon's listen, now 1.
- Breaks tried, each failing its cell: sh_daemon_refused never waiting
  (the first cell); waiting without the record (the second).

## Verification

On the mac: make check passes all 23 programs, the gate is clean, and
tools/xcheck-freebsd.sh passes every source. The wait and the reboot
themselves are sh_daemon_run's, which m6-vm ran on shtetl-sys.

## Commits

- baddf82 plan, open questions: the rulings of 2026-12-25
- 9c3020f m6-outer-wait: outer.wait for a daemon refused before its
  start
