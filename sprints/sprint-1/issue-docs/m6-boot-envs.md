# m6-boot-envs: systems as houses

## What was built

The author ruled on 2026-12-23 (plan 18, Q-Y1 to Q-Y3) that a system
rolls only when the person asks, that making a system and activating
it are two acts, and that there may be several systems. So a system is
made, rolled and restored as a container is, and what differs is
whether the host runs it. The ruling and the tracker's new
descriptions were recorded first, and the cells SY1 to SY18 of
tests/MATRIX.md were written before the code.

1. The skeleton (spaces.c). The run's systems row is canmount=off, and
   its mountpoint is `/` and its own dataset's name. A NULL value in
   the table stands for that path. So each system version's root
   inherits its own name for a mountpoint, and each child its path
   below it. rc.d/zfsbe mounts a booted version's children at their
   path less the version's name, so the booted system is whole at `/`.
   This differs from probe P3's `mountpoint=/`, and it is a PROPOSAL
   (plan 4, as built). It is what lets zfs_rebase read a system's
   versions at their mountpoint, as it reads a container's.
2. The kind of a house (house.h, `h_kind`). The start learns it from
   where a version lives, run/containers or run/systems. The create
   learns it from which recipe exists, systems/NAME.conf or
   containers/NAME.conf. It asks through `sh_recipe_found`, which is
   cascade.c's former `ck_any`, now exported. A name that both give is
   refused, "NAME: a container and a system", before anything is
   pulled.
3. Paths by kind. The version's name (`version_name`), the recipe's
   target (`resolve`, `waiting`), the commands' SHTETL_KIND and the
   restore's lake path in daemon.c all take the kind's directory.
4. The start, the stop and the swap. `start_steps` adds the trim for
   every house. A container then gets its block and `jail -cm`, and a
   system gets `start_system`, which unmounts its active version.
   `stop_steps` stops a container's jail and does nothing for a
   system. `make_place` and `swap` move only a container's version to
   /containers/<house>, and `activate` and `put_back` unmount a
   system's versions.
5. The booted system. `booted` says whether a version's root is
   mounted at `/`. `sys_unmount` leaves such a version alone, which
   matters because `tree_unmount` releases every devfs and nullfs
   mounted below the root's path, and below `/` that is the whole
   host. `not_booted` refuses a roll and a restore of the system the
   host runs, "S: booted", until m6-outer-space builds them.
6. The roll. `roll_plan` first mounts the active version where its
   mountpoint says, since zfs_rebase reads its saves there and the
   recipe reads its house.conf. A container's version is mounted
   already, and `sh_zfs_mount` does nothing then, so the step needs no
   branch for the kind.
7. The queue. `sh_house_next` passes a system by (Q-Y1). Status still
   shows what waits for it.
8. Two readers of house.conf. `owe_views` and `restore_nested` pass
   systems by. A system requires nothing and has no data, and its
   version is not mounted, so reading its house.conf would fail every
   container's create and restore beside it.
9. A house is starting from the moment it is found (`house_add`). See
   finding 1.
10. The usage names a HOUSE for create, freeze, pkg, restore, roll and
    save.
11. The docs. docs/configuration.md, section 1, says that a container
    and a system cannot share a name. The plan gains "As built" text in
    sections 4, 7.1 and 7.3, and sprints/future-work.md gains "A
    system's own data and packages".

## Decisions

- Whether the host runs a system is read from ZFS at each decision
  point, the start, `put_back`, the roll and the restore. There is no
  guard inside `tree_unmount`, because the rules say nothing tests an
  invariant the pipeline already guarantees, and a container's acts
  never hand it a root at `/`.
- The trim runs for a system too. The create makes the own data's
  placeholder for every house, and the saves and the roll snapshot it
  with the versions, so a restore leaves later snapshots there for the
  start to cut, as it does for a container (SY13).
- `shtetl pkg S` gets no branch. It fails where its step needs a
  mounted version: "house S: packages: <version>: not mounted". A
  system's packages are future work.
- A create of a system leaves bootfs alone (Q-Y2). `shtetl activate S`
  is m6-outer-space's.

## Findings

1. A latent crash, fixed. `SH_H_ACTIVE` is the zero value of the
   house state, so a house read as active, with no version, from
   `house_add` until `house_start` marked it starting. A container's
   start always waits on jail(8), so it never ended inside
   `sh_houses_start`. A system's start runs no program and ends at
   once, and its end asks every house to take its next version. In
   check_daemon, box sorts first, so web and db were asked before
   they had a version, and `sh_zfs_origin` was handed NULL. The fix is
   one line: `house_add` marks the house starting (SY18). This is the
   state being wrong, not a special case, so I fixed it without
   asking.
2. An older version booted by hand (SY16). The loader's menu lists the
   boot environments under the parent of bootfs. Once bootfs names a
   version under run/systems, the person can boot an older version
   from the menu. Then the start finds the active version, the newest
   complete one, not mounted at `/`, and treats S as a system the host
   does not run: a roll would make a new version from the active one
   while the host runs an older one. I left this as it is, and
   m6-outer-space should decide what `shtetl activate` and a roll mean
   there. The author ruled on 2026-12-25 that S's roll and restore are
   refused then, and m6-booted-older built it (2bd27b5).
3. Until `shtetl activate S` sets bootfs to a version under
   run/systems, the loader's menu does not show shtetl's systems at
   all. It lists the children of zfs_be_root, which
   stand/libsa/zfs/zfs.c sets to the boot dataset less its last
   element, zroot/ROOT on shtetl-dev.
4. A run made before this change keeps its run/systems row as it was,
   since the skeleton only makes rows that are missing. Its mountpoint
   is then whatever it inherits, which is the same path wherever no
   ancestor sets a mountpoint other than its own name. Nothing but the
   box runs a run yet, and the box makes its runs afresh.
5. A system's own data and packages wait (sprints/future-work.md).

## Tests

- check_spaces: SY1.
- check_house: SY2, SY3, SY5, SY6, SY7, SY8, SY14 (a container's
  create beside a system) and SY15. The fixture gains the run's
  systems below the scratch directory and systems/box.conf, whose
  external piece shows SHTETL_KIND system. `zfake_boot` mounts a
  version as the loader and rc.d/zfsbe would.
- check_hroll: SY9 to SY14, SY14 being a container's restore beside a
  system, and SY13's trim of the own data.
- check_daemon: SY13's lake path, SY17's usage and SY18, with a system
  among the daemon's houses.
- Breaks tried, each failing its cell: no unmount at a system's start
  (SY2); an unmount of a booted version (SY6); no mount in `roll_plan`
  (SY9); the queue taking a system (SY12); no "booted" refusal (SY11);
  `owe_views` reading a system (SY14 in check_house); `restore_nested`
  reading one (SY14 in check_hroll); no trim for a system (SY13).

## Verification

On the mac, make check passed all 21 programs, make gate was clean,
and tools/xcheck-freebsd.sh passed every source.

On shtetl-dev, at c36f72a, run.sh gave 146 ok and none failed
(tests/box/results/20261224T082247Z.log). build.sh passed every cell
up to O19 and failed from there on
(tests/box/results/build-20261224T082417Z.log, which I stopped after
W21). At O19's restart the next daemon said "already running": the
last daemon's lock was still held by a send it had forked. That is
not this issue's, and m6-lock fixed it. At c587109, run.sh gave 147 ok,
the new one check_notify, and build.sh 167 ok, none failed
(20261224T085632Z.log and build-20261224T085813Z.log).

The box makes no system, so the cells of family SY are the mac's. A
version that boots on its own mountpoint layout, the PROPOSAL of
section 4, is m6-vm's to show. The issue stays in testing until then.

## Found by m6-vm

The docs did not say what a system's recipe must give the machine,
which Q-Y4 left to the recipe. m6-vm's third attempt showed the cost:
s2sys's versions had no pkg, so pkg(7) bootstrapped pkg onto the
running root at box's pkg roll, and the next roll's replay met that as
a conflict in pkg's database (issue-docs/m6-vm.md, finding 6). The
author asked for the section under whichever issue fits. It is in
docs/configuration.md section 1: the machine's settings, to boot as
itself, and shtetl, pkg, libucl and zfs_rebase with its picker, to
run shtetl, with an example recipe that docshow reads as given
(afeae55). doccheck passes.

m6-vm's third attempt booted s2sys's first version at 03:56Z on
2026-12-25, its usr/local mounted by rc.d/zfsbe (SY1), which is the
PROPOSAL of section 4 on a real machine.

m6-vm passed on shtetl-sys at 70737c7, 50 ok and none failed
(tests/vm/results/20261225T052154Z.log). s2sys was made on box and
beamed (SY2), each version booted on its own mountpoint layout (SY1),
box's next version was queued and not taken (SY12), and the versions
were left unmounted once the host ran none (SY5). The issue is tested.

## Commits

- ce60837 sprints: systems as houses, and the notifier's plug-in
- 50ca6b6 matrix: family SY, systems as houses
- c36f72a m6-boot-envs: systems as houses, made and rolled with no jail
- 05c4ed7 make: house.o and daemon.o depend on schema.h
- afeae55 m6-boot-envs: what a system's recipe gives the machine, in
  the docs
- the box's logs, run: 146 ok at c36f72a, and 147 ok and build: 167
  ok at c587109, 0 failed
