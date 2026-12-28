# Future work

Work no sprint's plan holds yet, each with why it is wanted and what
it would touch. An item moves into a sprint's plan when it is ruled.

## Container requirements (asked 2026-11-03)

The author: "containers shouldn't pin foundation names, just
requirements like version and kernel options"; "we'll run a
compatibility check between the container and the picked foundation";
and "a container config file won't define a foundation by name, just
by needed constraint. Any foundation that meets those constraints will
be available for the container" (plan 18). So a container's recipe
states constraints and names no foundation; every foundation that
meets them is available to it, and the person picks one as they make
the container, `shtetl create H --on F`, the check refusing one that
does not meet them. Today a house recipe states only
`ver` constraints (docs/configuration.md 4), held against the picked
foundation's branch (m5-create). Nothing a container states can ask
for a kernel option, a build option or a point on a foundation's
timeline.

To flesh out:

- The list of requirements a container may state: the version (the
  branch, a release, a patch level, or a src commit); kernel options
  (devices and options of the kernel config); build options
  (buildopts lines such as WITHOUT_LIB32); what else a house cannot
  run without.
- Where a requirement is read on a foundation version: from the
  shaken foundation.conf the version carries (plan 5), its facts, not
  its name.
- What the check says when the picked foundation does not meet them:
  the create refused with the requirement it fails, as a ver that
  does not hold is now.
- The foundations available to a container: those its constraints
  allow, for a picker to list (shtetl create H with no --on, or the
  TUI).
- A container rebased onto another foundation during an update, a pick
  again and the check, then the roll's replay onto the new foundation's
  version: "strange, but totally doable" (the author). Plan 17 holds
  moving a house to another foundation recipe out of scope; this
  would bring it in.
- What a house does when its foundation's next version stops meeting
  them: it stays on its version, or stalls, as a ver that no longer
  holds does today.

## Foundations on demand, out of sight (ruled 2026-11-03, Q-F1)

The author: "the user should really only care about containers and
systems and foundations get built behind the scenes to fulfill
requirements", and "just prune unused foundations from everywhere and
just keep required + forward" (plan 18).

- The person asks for containers and systems, picking each one's
  foundation, and states their requirements (above), which are
  checked against the pick. shtetl builds a picked foundation that is
  not built yet, and rolls, keeps and prunes it itself. Foundations
  leave the person's other commands and status: `shtetl roll F` and
  `shtetl pkg F` become shtetl's own acts, or a house's.
- A foundation nothing on zrun relies on goes from both spaces. The
  lake's copies of house versions are clones of the foundation
  versions they were made on; they are promoted first, so that they
  hold those blocks themselves and stay restore points. Whether the
  foundation's obj cache in foundation-builds goes with it, or stays
  to make the next build of it short, is to be asked.
- Required and forward is built already (m4-prune): in both spaces a
  foundation keeps every version from the oldest one something is a
  clone of. Until foundations are made on demand, the lake keeps a
  foundation's newest when nothing requires it, since otherwise every
  foundation would go as soon as it is built.
- Not handled, by ruling: a container whose requirements only a point
  older than a foundation's newest meets. ZFS grows a dataset's
  history forward only (an incremental lands only on a copy's newest
  snapshot, cell Z14), so such a point would be a foundation of its
  own, a branch, should it ever be wanted.
- A foundation is known by what it meets, properties on its dataset,
  not by a recipe's name alone, so that one recipe can have more than
  one foundation.
- The pull (m5-create, m5-restore): a house needing a foundation zrun
  does not hold pulls it from the version it is made on, forward. The
  prune takes a copy nothing on zrun is a clone of, so the pull and
  the house's clone must leave no convergence's end between them, or
  the pull is marked in ZFS as relied on.

## Container dependencies (ruled 2026-11-05)

The author: "We need to create a dependency startup tree however. Put
this in future work with the rest of the containers dependency work"
(plan 18). A container's recipe names the containers it needs with
`requires` (docs/configuration.md 4). Today that is a check of the
language and nothing more: each entry is a container recipe, and not
the container itself. Nothing reads it when a container is made or
started, and the daemon's start starts every container's jail at once
(m5-jail); a container ZFS refuses then is said and left out, the rest
started (ruled 2026-11-05, Q-H1).

The ruling of 2026-12-22 (plan 18, Q-R4) gives one part of `requires`
a meaning before the tree exists. A container can require another
container's datasets, and m5-nest is to build that (plan 7.5). Its
jail then sees them through views, a revert of the other container
stops it first, and a create nested in the other's data restarts the
jails that see it. A start mounts every dataset its views come from,
so the starts need no order for the views alone. One case does need
the tree: a crash between a revert's update snapshot and its start
leaves the trim to the daemon's next start, and a container that
requires the reverted one may then start first, its views stranded
as probe P7.7 showed. The tree is to start the required container
first.

The tree is to be made of rc scripts (ruled 2026-11-05): "We'll use
those for the future work dependency tree for container startup"
(plan 18). rcorder(8) already orders rc scripts by their PROVIDE and
REQUIRE lines, at boot and, reversed, at shutdown.

To flesh out:

- The startup tree: the containers started in the order `requires`
  gives, a required container's jail started before the jails of the
  containers that require it, and those with nothing between them at
  once. An rc script for each container, its REQUIRE the containers it
  requires, written by shtetl as it writes the jail's block; or one
  script of shtetl's that starts them in rcorder's order. Which, and
  where they live, is to be asked.
- How the scripts and the daemon meet. A container's versions are
  canmount=noauto and the daemon mounts the active one, so at boot
  something must mount it before its jail starts: the daemon first,
  then the scripts, or each script mounting its own container. The
  daemon also stops and starts a jail around a roll's swap (m5-roll).
- jail(8) orders jails itself too, by the depend parameter: a jail's
  dependencies are made before it and removed after it (jail.8). With
  one block in each file, as now, jail -f FILE does not see the
  others; to weigh beside the scripts.
- A cycle, a container that requires another that requires it in
  turn: refused where the recipes are read, as a container requiring
  itself is now.
- A required container whose jail does not start: whether the
  containers that require it are left unstarted, and said, or started
  anyway.
- Stopping in the reverse order, a container before what it requires.
  The daemon's stop stops no jail (ruled 2026-11-05, Q-J1); rc scripts
  with KEYWORD: shutdown are stopped by rc.shutdown in rcorder's
  reverse order, which would stop the containers at the host's
  shutdown, each running its own rc.shutdown.
- A roll of a required container: whether the jails of those that
  require it are stopped and started around its swap, or left
  running.
- A create checking that each of `requires` is a container on zrun
  already, as main's create did (ruled 2026-10-14 on main: that it is
  there, not that it runs).
- One container mounting another's data, left for later on main
  (2026-10-14).

## A derived file remade at each step's gate (ruled 2026-11-29, Q-D1)

A roll remakes a derived file (etc/pwd.db from etc/master.passwd)
once, after the replay, in a chroot of the new version (7.2 step 3,
m5-derivations), so the replay's snapshots between saves hold the old
file beside its merged source. Remaking it at each step instead waits
on zfs_rebase (plan 18, Q-D1), and the issue is filed there
(freebsd-development, sprints/future-features.md, "--recursive and
--continue --partial"): one run over a dataset and its children,
foreign mounts included ("z_two/bob being mounted into the location
of z_one/parent/[bob-here]"), under one conflicts gate; and
--continue --partial ("yeah we probably want like --continue
--partial"), which carries out what is answered and stops while a
"-" is left, a plain --continue going on from there.

To flesh out, once zfs_rebase has both:

- The replay save by save, each step one recursive run over the
  version's datasets from the foundation, in place of one run a
  dataset a save; the clone form's first step and its placing (7.2
  step 3) done for the tree.
- A step's gate with a derived file's conflict: the file left "-",
  --continue --partial to carry out its source's answer, the command
  in a chroot of the run's private mount, the file answered keep,
  and --continue to done. In an attended roll the picker shows the
  derived lines; whether the person may answer them, and the order
  beside -i.
- The pass after the replay goes, with what it notes; the recipe's
  commands stay where they are (step 4).
- A derivation's `source`, which nothing reads now: whether a file
  whose source conflicted when the file itself did not is remade too.
- Matrix family E rewritten, and the box's derived conflict through
  the real zfs_rebase.

## A keep for a house's own data (2026-12-22, Q-R4)

Since the ruling of 2026-12-22 (plan 18, Q-R4), a house's own
datasets live outside its versions, and each keeps one line of
snapshots for the life of the house (plan 7.1). The prune takes
nothing from that line, so it grows with every save, on the run and
on the lake. To flesh out:

- A keep for it, a count or an age, in each space. The lake's copy is
  to keep deeper than the run, as it does for versions.
- What a revert may go back to once part of the line is gone. A
  version's last state is the newest snapshot that carries its
  foundation version in `shtetl:on`, so a keep must not take that
  snapshot while the version is kept.

## A recipe shown on a foundation (2026-12-23, Q-S1)

The recipe syntax proposal (plan 18, Q-S1) had `shtetl show
containers/apache --on generic` show a container's recipe stacked on
a foundation's newest version, the foundation named first among the
layers, so that a person sees what a container inherits before the
house is made. It is left for later: the foundation's shaken recipe
is read from its version, and neither the run's copy nor the lake
keeps the version mounted where the daemon could read it. To flesh
out:

- Where show reads foundation.conf from, without a mount made for it
  and left behind.
- Whether a house that exists is shown the same way, from its own
  house.conf.

## A schedule kept with shtetl (2026-12-23)

shtetl has no clock (plan 18, 2026-12-23): a foundation's schedule is
a line the person writes in the host's crontab, `shtetl roll F
--scheduled`. The author: "it's a little sad that we will then have a
file OUTSIDE shtetl that we need to maintain, but we'll come back to
this later." So the schedule is not in the recipe, travels with no
recipe repository, and `shtetl show` does not show it. To flesh out:

- Where a schedule kept with shtetl would live: a foundation recipe's
  key, or shtetl.conf.
- Who reads it: a clock in the daemon, which needs a cron parser
  FreeBSD does not install, or cron itself through a file shtetl
  writes and keeps in step with zconfig.

## A system's own data and packages (2026-12-23, m6-boot-envs)

A system is made, rolled and restored as a container is (plan 7.3, as
built in m6-boot-envs), but two things a container has wait for it.
Its own data: the schema gives `data` and `requires` to containers
alone, so a system's own data line holds only its placeholder. A
system has no jail, so its own data would be mounted at its paths in
the booted version itself, and the outer space stop would have to
carry it. Its packages: `shtetl pkg S` is refused at its packages
step, because a system the host does not run is not mounted, and an
upgrade of the system the host runs is the host's own `pkg upgrade`.
To flesh out:

- Where a system's own data is mounted, and whether rc.d/zfsbe or
  shtetl mounts it at the boot.
- Whether `shtetl pkg S` mounts a system the host does not run for
  its upgrade, and what it does for the one the host runs: refuse, or
  upgrade the host in place and take the snapshot.

## Systems as the bases of VMs and jails (2026-12-24, ruled Q-Y4)

The author: "Systems can also be used as bases to vms within shtetl
(eg they can be treated like containers and stood up as jails)". A
system's version boots a machine (M6), and the same version could
also be stood up as a container's jail, or as the disk of a VM that
shtetl runs. This is why a system is its recipe's alone and holds
nothing of the machine that made it (plan 18, 2026-12-24). To flesh
out: what such a jail's or VM's own identity is (its hostname, its
network, its users), where it comes from if not from the recipe, and
how a system that stands up as a jail and one that the machine boots
share a line of versions.

## Shared layers between containers (asked 2026-12-27)

The author: "the eventual endgame is to actually build a dependency
shaking tree where we have foundations as described above and then the
common dependencies like if two containers include pkg git on top of a
common foundation, but then diverge later, then there could be an
intermediate dataset between foundation->git->container A + container B
datasets." And of what is built: "For now we just have a dependency
tree of configs, and these are flattened per leaf container, which is
probably 99-101% of what that idea above describes".

- What it would save: the disk space and the install time of a package
  that several containers have, and answering one conflict once.
- What it would cost: a rebase for each layer in an update, a container
  waiting for every layer below it, and more versions for the beam to
  copy and the prune to keep.
- Nobody would write a layer in a recipe: shtetl would find what
  containers share from the flattened recipes they hold, which list
  every package already. The recipe format need not change.
- To settle: which shared parts are worth a layer; what is safe to
  share, a package being so and a setup script perhaps not; and what
  happens to a layer when one of its containers stops sharing it.
