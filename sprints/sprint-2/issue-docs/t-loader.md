# t-loader: a system's boot loader, tried once

## What was built and why

Nothing put a system's new loader where the firmware starts it.
FreeBSD's own installkernel and installworld write /boot/loader.efi and
leave the EFI partition alone, and shtetl set bootfs only. The author
asked for it on 2026-12-26 before KIDON's first system (plan 9, 10).

- src/core/loader.c decides, portable and tested on the mac:
  sh_loader_stage puts a loader in the slot the machine was not
  started from and names its entry in BootNext; sh_loader_up, at the
  daemon's start on a system, makes the slot started from the default
  and says whether the loader is the system's.
- src/core/host.h has the calls it needs of the machine: the partition,
  a variable read and written, a file's device path. src/fbsd/host.c
  is the real one, tests/hostfake.c the fake, a directory.
- sh_house_boot (src/core/house.c) is the one place a system is made
  what the machine boots, bootfs and then the loader. Outer space's end
  and `shtetl activate` of the booted system both call it.
- tests/box/devvm.sh gives each VM a firmware variables file, vars.fd in
  its directory, copied from the package's the first time. Without it
  bhyve forgets BootNext and BootOrder at each reboot.

## Decisions made on the way

- No state is kept. Which slot is in use is LoaderPath, and which is
  the default is BootOrder, both the firmware's.
- The slot's entry is found by its bytes, and written in the first free
  number. It goes last in BootOrder at once: a firmware may drop an
  entry that no order names, and last, it is reached only when every
  loader before it failed.
- The variables go through efi(4)'s ioctls, not libefivar's calls.
  libefivar keeps /dev/efi open without close-on-exec, and the daemon
  forks builds and containers' commands. libefivar is used for device
  paths, which do not open it.
- The partition is mounted at /boot/efi, hier(7)'s place, only where it
  is mounted nowhere, and unmounted after.
- Only a root that is a house's version is looked at on the daemon's
  start. A machine that boots nothing of shtetl's is left alone.
- A trial that failed is staged again by the next roll or activate.
  Remembering the failure would be a record beside the data, and the
  slot's bytes do not tell a failed trial from an older default.
- tools/xcheck-freebsd.sh gave the OpenZFS headers to all of src/fbsd,
  where the Makefile gives them to zfs.c alone. libspl's sys/uuid.h
  then hid FreeBSD's. It now does as the Makefile does.

## Against the plan, or beyond it

- OS5's refusal, "S: booted", is gone: that request is LD9 now. The
  TUI asks another question for it, TA23.

## Verified, and deferred

make check, make gate, and the cross-check against main, releng/15.1
and releng/15.2; then on shtetl-sys, by hand, with a throwaway system
s2ld, every box cell (tests/vm/results/loader-20261227T040328Z.log):
a loader staged by activate and through outer space, both slots, the
default taken after a boot, and a loader made to hang. Commit 3ae192a,
and the commit after it for what the box found.

Not shown: a roll's or a restore's end with a new loader, which calls
what the activation's does. No real machine's firmware yet: KIDON's is
the first.

## Found on the box

- The link needs -lgeom: libefivar.so names no libgeom of its own.
- LoaderDev's text is the short one, "HD(2,GPT,<guid>)", without the
  partition's start and size, and libefivar matches the whole node
  against GEOM's efimedia. So src/fbsd/host.c finds the partition in
  GEOM by the text up to its guid, and gives libefivar GEOM's own. The
  first activation met this: refused, said, and the machine up on the
  new system by its old loader, as LD8 and LD10 have it.
- A hung loader came back with nobody there. The firmware sets a
  watchdog of five minutes before it starts a loader, and bhyve's
  resets the machine: 338 seconds from shutdown to up. The loader was
  made to hang at its first instruction. FreeBSD's loader turns the
  watchdog off once it runs (stand/efi/loader/main.c), so a hang after
  that is a person's to reset.

## Gotchas

- A mirror has an EFI partition on each disk. Only the one the machine
  was started from is written (LD13). Another disk's keeps the loader
  it had, so a machine that lost its first disk boots by an older one.
- A loader that starts and then hangs, or finds no kernel and stops at
  its prompt, needs a reset: the watchdog is off by then.
- A restore stages the older version's older loader. The pool's
  features are then that version's kernel's affair as well.
- FreeBSD's loader is not signed: with Secure Boot on, the trial is
  refused by the firmware, which goes on down the order.
