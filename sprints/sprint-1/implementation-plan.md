# Sprint 1: houses that roll

Status: plan of record, 2026-10-20. Opened by the author's message of
2026-10-18, ruled by their answers to fourteen questions the same day,
to four more the next, and to the two the issues raised; all are
quoted in section 18. The M0 probes' box runs are in section 14.1:
P1, P2, P5 and P6 hold on the box; P3 and P4 wait on a VM and hold up
only M6. M1 and the configuration language are built (the tracker and
its worklogs say how far each is verified). What waits on the author
is in open-questions.md beside this file. A point marked
PROPOSAL is a decision made where the rulings are silent and is not
yet confirmed.

The tracker is shtetl-sprint-1.json beside this file:

    tools/tracker.py list

It holds the issues of M0 (section 14), the probes and the ruling that
folded their results in, and the issues of M1 to M7 written with it.


## 1. What shtetl is

shtetl builds FreeBSD from source into foundations and runs houses on
them. A house is a container (a jail) or a system (a bootable root).
The two are handled alike and differ only in how one is stopped,
swapped and started.

Everything is ZFS. A foundation is one dataset in zlake; each build is
a snapshot of it, and beaming carries it to zrun. A house is a version
dataset on zrun, cloned from a foundation version; its saves and
package upgrades are snapshots of that version. When a new version of
its foundation reaches zrun, the house rolls onto it: it is stopped,
saved, its saves replayed with zfs_rebase into a new version named for
the new foundation version, the new version swapped in, and started.

It is a cascade, foundation to house, with automatic rolls. Each
foundation and each house is an actor that advances on its own, stops
on its own when something fails, says so, and holds nobody up.


## 2. Ground rules

CLAUDE.md has the working rules. The design rules every section below
follows:

1. State lives in ZFS. An actor starting reads where it stands from
   ZFS: datasets, snapshots, properties, origins, zfs_rebase's own
   durable record. No state files and no records beside the data, so
   a crash and a restart are the same as a first start.
2. Write new, swap once. A roll writes into something new; what runs
   is touched only by the swap, done last. A failure before it drops
   the new thing, and nothing is put back.
3. One owner per dataset. A foundation is written in zlake and a
   house on zrun (ruled); each dataset's other copy converges to its
   owner's.
4. Two triggers and no more. A foundation rolls by its schedule or by
   hand; a house rolls when a new version of its foundation reaches
   zrun, or by hand (ruled). The foundation's schedule is the only
   schedule (ruled), a timer sending the message a person could send.
   The timer is the host's cron, a line the person writes,
   `shtetl roll F --scheduled`; shtetl keeps no clock (ruled
   2026-12-23, 18).
5. Nothing blocks on the network. Beaming is convergence that resumes
   where it stopped.
6. Facts come from their binary source; names are for people.
7. C, in one daemon (ruled). FreeBSD 15.1 is the floor. zfs_rebase is
   run, not linked.
8. Nothing is copied from main by default. What carries over is
   listed by name in section 12.


## 3. Words

| word | meaning |
|------|---------|
| foundation | FreeBSD built from source by a recipe: one dataset in zlake, its versions its snapshots |
| house | a container or a system |
| version | one dataset of a house, cloned from one foundation version; a house has one for each foundation version it has rolled onto |
| active | the version a house runs from: its newest complete version, the only one mounted |
| roll | for a foundation, its next build; for a house, its move onto the next version of its foundation |
| swap | the one act that makes a house's new version active |
| stall | a roll that failed; the object rolls no more until a person restarts it |
| shake | merge a recipe's layers into one whole recipe |
| shaken recipe | the result, injected read-only into what it built |
| remote | a named place shtetl reaches: a git repository, or the lake |
| beam | a dataset's copy converging to its owner's |
| owner | the space where a dataset is written |


## 4. The spaces

Four spaces, as on main: each one dataset the user already has, found
by its `shtetl:space` property, set there by the person with zfs set;
two roots of a space, or one inside another's, are refused. There is
no bootstrap: the daemon makes the skeleton below each root (the
datasets below, shtetl's own) each time it starts, what is missing of
it (built, m1-spaces).

- zconfig: the recipes and the remotes, nothing else (ruled). It is a
  ZFS dataset; the person may snapshot it, shtetl never does (ruled).
  The remotes (ruled): the FreeBSD src remote, the patch repositories,
  the recipe repositories, and the lake remote, which is ZFS, not git:
  where zlake is when it is on another host, out of scope for now
  (ruled, 8.1). Each recipe repository is cloned into a directory of
  zconfig of its own, named for its remote; a recipe is found by its
  name across them, and one name in two repositories is refused, as a
  redefinition is in the language (ruled). shtetl clones a recipe
  repository that is missing and never updates one: a recipe changes
  when the person changes it (ruled). shtetl.conf, the remotes in it,
  stays the site's own at zconfig's top.
- zbuild: src, the FreeBSD src checkout, and patches/N, the N'th patch
  source from a remote as the roll under way fetched it (m3-src): a
  patch repository is the roll's, fetched again at its ref each time,
  and kept out of the checkout. Each is made by git init when missing.
  And foundation-builds/F, F's obj cache (ruled 2027-01-01; the
  lake's before).
- zlake: where foundations are installed and owned, and the copy of every house version beamed from zrun, kept deeper than
  zrun keeps it.
- zrun: where houses run and are owned, and the copies of the
  foundation versions their houses are on.

Everything is unmounted by default (ruled 2026-11-03). Every
filesystem shtetl makes or receives is canmount=noauto, a placeholder
canmount=off, so an import or a boot mounts none of them; shtetl
mounts what a step needs. A foundation is mounted by its roll, and its
copy on zrun, a clone source, by nothing but what zfs_rebase needs
(M5). One system is mounted at a time, the boot environment it runs
as, and every running container's active version and own data.

    <lake root>/
        foundations/
            generic/                    built here; @15.1-releng-<date>-create,
                                        @15.1-releng-<date>-update, ...
        containers/<version>/           as many as lake.keep
        systems/<version>/
        data/<house>/                   the copies of each house's own
                                        data; never mounted

    <build root>/
        foundation-builds/
            generic/                    obj cache

    <run root>/
        foundations/
            generic/                    beamed from the lake; readonly
        containers/                     mountpoint=/containers
            15.1-releng-2026-10-11T08_02_40Z-nginx/
            15.1-releng-2026-10-18T09_30_12Z-nginx/
                usr/                    canmount=off placeholder
                    local/
                var/
        systems/                        the boot environment root
            15.1-releng-2026-10-18T09_30_12Z-box/
        data/                           mountpoint=/data, canmount=off
            nginx/                      canmount=off placeholder
                www/                    nginx's own, at /data/nginx/www
            apache/                     canmount=off placeholder
                www/                    canmount=off placeholder
                    apache/             apache's own; nested in
                                        nginx's www in the jails (7.5)

As built (m6-boot-envs, PROPOSAL; ruled 2026-12-23, 18): run/systems
is canmount=off, and its mountpoint is `/` and its own dataset's name,
`/<run root>/systems`, so each system version's root inherits its own
name for a mountpoint, `/<run root>/systems/<version>`, and each child
the path below it. rc.d/zfsbe mounts a booted version's children at
their path less the version's own name, so the booted system is whole
at `/`, and any other version mounts at its own path while an act
makes or reads it. A run made before this keeps run/systems as it
was, and its skeleton is made again (nothing but the box runs one).

A house version is named for the foundation snapshot it was cloned
from, its kind left off, and then the house (ruled):
`15.1-releng-2026-10-18T09_30_12Z-nginx`. The name is new for every
foundation version, so it is never taken: there is no staging tree,
no archive tree and no rename. Old versions stay where they are until
pruned by count. The name is for people; shtetl knows a version's
house by `shtetl:house` and its foundation version by `origin`.

A house's own data lives below data, not in its versions (ruled
2026-12-22, 18, Q-R4; PROPOSAL, the names and the mountpoint). Own
data means the datasets that a house's recipe gives in `data`, such
as nginx's www; a path the version has as a dataset is refused there,
since the version's own datasets are `root`'s (ruled 2026-12-23, 18,
Q-S1). Each house has one place there, data/<house>, which is a
placeholder. Below it there is one dataset for each of the house's
own datasets, at the key its recipe gives, with placeholders for the
directories between.
They are made in path order, a parent before its children, as a
foundation's are (ruled 2026-12-23, 18).
These datasets belong to no version. A roll never copies them, the
prune never destroys them, and each one keeps a single line of
snapshots for the life of the house (7.1). On the run they are
canmount=noauto, and shtetl mounts them on the host at
/data/<house>/<path>, outside every container's root, before it
starts a jail that sees them. A container sees them through nullfs
mounts that its jail's block names (7.3). On the lake their copies
are never mounted, just as the versions' copies are not.


## 5. The configuration

The language stays as built on main and as its docs/configuration.md
describes it: UCL, everything stacks, a redefinition is refused,
messages are short. So does the layering, in the author's words "the
two layer defaults & imports over object configs and imports":

1. the default: shtetl.conf, after its imports and its block for the
   recipe's kind;
2. the object: the recipe, after its imports.

A house's recipe stacks on the shaken recipe its foundation version
carries (ruled): their ver constraints both hold, pkg lists join, and
a command piece the foundation ran is not run again. A change to a
foundation's recipe takes effect with that foundation's next build,
which the person guides.

Shaking makes the shaken recipe: one UCL document, every value
merged. It is injected into what it built, read-only and schg:

- a foundation version: /var/db/shtetl/foundation.conf, with the src
  commit and the patches applied;
- a house version: /var/db/shtetl/house.conf.

The two names differ so that a house's file and its foundation's
never meet in a rebase: the foundation's changes are only on onto's
side, the house's only on from's. Since every snapshot carries the
recipe it was made from, nothing else has to: no config snapshots, no
`shtetl:config`, `shtetl:patches` or `shtetl:revision`.

A jail's tree is not trusted. A jailed root cannot change an schg
file, but it can rename the directory holding it, so nothing the host
does reads a file a jail could have written. What the host needs from
a house's shaken recipe it reads from the version's create or update
snapshot, found by `shtetl:kind`, which shtetl took before the version
ever ran (7.2 step 7).


## 6. Foundations

One dataset per foundation recipe, in zlake; one snapshot per build.
Linear.

The roll, in order:

1. src: zbuild's checkout reset to the head of the recipe's
   src_branch at its remote.
2. patches, in order from their remotes; a clean three-way merge goes
   on.
3. build: buildworld and buildkernel over the foundation's obj cache.
4. install into the foundation's head, mounted for the build:
   delete-old, installworld, the kernel through a scratch directory and
   install -C, distribution, installworld's backups removed.
5. pkg, commands-external, commands.
6. foundation.conf injected.
7. snapshot `F@<ver>-<branch>-<date>-<create|update>`, with
   `shtetl:kind` and `shtetl:commit`.

As built (m3-roll): the head is made and mounted before step 1, after
the recipe is read, so a roll that fails or stops anywhere finds it
to put back; a first roll makes the foundation's dataset with the
site's lake properties and the recipe's root datasets, a parent the recipe
does not give a placeholder, canmount off. The version's name comes
from src_branch, and for main from REVISION; ver is held to the
branch before the checkout and to REVISION after it.

The beam then carries the version to zrun (8.1), and its arrival there
is what the foundation's houses roll on (7.2).

A failure at any step rolls the dataset back to its newest snapshot,
the latest working version, resets zbuild with git, and stalls the
foundation until the person steps in and restarts it (ruled; 7.4).
There is nothing to resume: `shtetl roll F` starts again at step 1
with zconfig as it is then, and the obj cache makes that a rebuild of
what changed. main's pause, with --continue, --skip and --abort, is
gone.

A crash part way is not a failure. Starting, the actor puts the
foundation where an idle one is, without a stall: every dataset of
its tree, children first, unmounted and rolled back to its newest
snapshot, which changes nothing where nothing was written, so no
written@ is asked; a dataset with no snapshot holds no version and is
destroyed, which is what a first build that never finished leaves.
The next roll comes from the person's crontab or the person (built,
m1-foundation-start; ruled 2026-12-23, 18).

A pkg upgrade is a roll of steps 5 to 7 with only pkg in step 5, kind
pkg: the packages its version's foundation.conf lists upgraded, the
file itself left as the version wrote it (ruled 2026-10-20).

Builds share zbuild and the CPU, so foundation actors ask one builder
for a turn (section 9). Two builds never run at once, and nothing
polls.


## 7. Houses

### 7.1 Versions and the active one

A house is the set of its versions, each carrying `shtetl:house`, each
cloned from one foundation version on zrun. Only one is mounted at any
time, the active one (ruled); the others are kept, unmounted, until
pruned. While an update builds a new version, that one is mounted
beside it at its own path, since zfs_rebase reads every side at its
mountpoint (section 12); the swap ends it.

PROPOSAL (m5-owned, the issue's): a version the house is making is
its house's in ZFS from before it exists. A roll's is made by
zfs_rebase's clone form and gets its `shtetl:house` only when it is
placed, after that run's done (7.2 step 3); a restore's gets it from
the receive, which a stream cut on the box may not keep (8.1). So
before it asks zfs_rebase or the beam to make one, the house names it
on its active version's root, `shtetl:making`, the new version's
root's dataset name, and lets the name go when it is done with it: at
the swap (7.3), or at the undoing once the version is destroyed. As
built, the name is read as the root itself holds it, as zfs_rebase
reads its record: the root's children inherit it, and an inherited
value names nothing. Starting, a version a house's version names so
is that house's, whatever its own properties say (7.2, the crash).
The beam makes a copy's `shtetl:*` its owner's (8.1), so the lake's
copy of the active version carries the name while it stands, and lets
it go at the convergence after; nothing reads it there.

The active version is the house's newest complete version (PROPOSAL,
probe P2). Complete means it holds its create or update snapshot,
which an update takes last (7.2 step 7), and an update that fails
destroys what it made. So the newest complete version is always the
one to run, no property marks it, and nothing can disagree with ZFS:
starting, shtetl mounts each container's active version, and a
system's is the one bootfs names. Every version's datasets are
canmount=noauto, so nothing but shtetl, or a system's boot, mounts
one. As built (m6-boot-envs; ruled 2026-12-23, Q-Y2 and Q-Y3): a
system's active version is its newest complete one as well, and there
may be several systems. bootfs is not read: the system the host runs
is the one whose active version is mounted at `/`. A create does not
set bootfs, since making a system and activating it are two acts;
`shtetl activate S` (m6-outer-space) makes S the one the host boots.

A house's versions are a line (ruled 2026-11-29, 18, Q-R1; as built,
m5-revert): each is on a later foundation version than the one before
it, and the active version is the line's end. A restore makes an
older version the newest (8.1), and what lies past it, every version
of the house on a later foundation version, is the broken one the
person went back from: the house's line takes it from both spaces
(8.2), and the house's own data goes back with it (below).

A container's active version is mounted at /containers/<house>: its
root's mountpoint is set there, and its children follow by
inheritance. Any other version of it keeps the mountpoint its name
gives it, /containers/<version>, mounted only while an update builds
it. A system's versions are boot environments (7.3).

Each version's snapshots are linear: the saves its roll replayed but
the last, its create or update snapshot, which holds the last
replayed save, and then, while it is active, its saves and pkg
upgrades.

The datasets a house's recipe gives in `data` (a recipe's `www`) are
the house's own data. A container's `root` gives only properties, to
datasets of the version: each version the house makes is given them
on its clones, at the create and at each roll, before the roll's
derivations (ruled 2026-12-23, 18, Q-S1), since a clone takes none of
its origin's own properties. Since the ruling of 2026-12-22 (18, Q-R4),
they live below data/<house>, outside every version (section 4), and
each of them keeps a single line of snapshots for the life of the
house. Every snapshot that shtetl takes of the active version also
takes the house's own datasets, in the same lzc_snapshot: a save, a
roll's final save, and a pkg upgrade's snapshot. A create makes them
before anything is installed, and its commands see them read-write at
their paths, through the same views that its jail will have, mounted
into the new version's tree for the time the commands run (PROPOSAL).
A create's snapshot takes them too, since the create made them and its
commands wrote into them. A roll's update snapshot does not, because
the new version is not active yet and the own data is still the old
version's. Each of these snapshots carries `shtetl:on`, the guid of
the foundation snapshot that the active version is a clone of
(PROPOSAL, the name). It records which foundation version the house
was running on when the snapshot was taken. In this way each version
of the house owns one stretch of the line, the snapshots taken while
it was active, and the newest of them is that version's last state.

A house's start trims its own data before its jail starts (PROPOSAL,
the implementer's). Every snapshot of its own datasets whose
`shtetl:on` names a foundation version later than the active version's
origin is destroyed, newest first, and each dataset is then rolled
back to its newest remaining snapshot. Before it destroys anything of
a dataset, the trim names on that dataset, `shtetl:trim`, the guid of
the snapshot it will roll back to, and it lets the name go after the
rollback. A crash between the destroys and the rollback therefore
leaves the next start what it needs to finish, and a start that finds
nothing past the line rolls nothing back, so that a jail which ran on
through a restart of the daemon keeps what it wrote. A foundation
version is later when the run's copy of the foundation holds its guid
at a greater createtxg, which is how the house's line judges versions
(8.2). A guid that the run's copy does not hold names an older
version, because the copy keeps every version from the active
version's origin forward (8.2). Only a revert leaves anything to trim
(8.1); on every other start the trim finds nothing to do. A refusal,
for example because the beam is sending one of the snapshots that the
trim must destroy, fails the start as any refusal does (ruled
2026-11-05, Q-H1), and the next start trims again. As built
(m5-own-line), the trim is src/core/trim.c, which the lake's side of
the house's line shares with its own mark (8.2).

Probe P7 tested this layout (14.1). The clone and promote that probe
P5 tested are no longer used. A house made before this change keeps
its own data inside its versions. It is not carried over, and such a
house is made again (PROPOSAL; nothing but the box runs one yet).

A system's own data waits for M6 (m6-boot-envs). A system's versions
are boot environments with no jail, so its own data will be mounted
directly at its paths in each of them. As built (m6-boot-envs): it
still waits (sprints/future-work.md). The schema gives `data` and
`requires` to containers alone, and a system's own data is only its
placeholder, snapshotted with its versions and trimmed at its start
as a container's is.

### 7.2 The roll

A house rolls when a new version of its foundation reaches zrun, or
when the person says so with `shtetl roll H` (ruled). Arrivals queue:
the house takes the next only when it is idle and not stalled, so it
rolls through every foundation version that reaches zrun, in order
(ruled). What waits is read from ZFS, the foundation versions on zrun
newer than the active version's origin that the house's ver allows,
so the queue survives any restart. It reads the run alone (ruled
2026-11-29, 18, Q-R1; as built, m5-revert, as before m5-restore): a
restore destroys every newer version of the house in both spaces and
freezes the house, so a later roll onto those foundation versions is
a fresh build from the restored version's saves, whose name is free.
The rule m5-restore built in its place, a foundation version newer
than every one a version of the house in either space was a clone of,
which read the lake, is gone.

`shtetl freeze H` pins a house to the version it is on: it takes no
foundation versions until the person rolls it (ruled). PROPOSAL: a
freeze is a stall the person sets, `shtetl:stall` with the reason
"frozen", so it needs nothing of its own: it survives a restart, shows
in `shtetl status`, and `shtetl roll H` lifts it as it lifts any stall
(7.4). A restore freezes the house the same way (ruled 2026-11-29,
Q-R1; 8.1).

One sequence for both kinds of house:

1. stop the house (7.3);
2. the final save, on the active version, which also takes the
   house's own data (7.1);
3. replay onto the next foundation version, into the new version, the
   active version's saves, as many as roll.depth allows; the new
   version named first on the active version's root, `shtetl:making`
   (7.1, PROPOSAL), before zfs_rebase is asked to make it. For each
   dataset that came from the foundation, parent first, one zfs_rebase
   a save: main's history replay, ruled 2026-10-09 -- the first step a
   clone form rebase onto the foundation version, each later step a
   dataset form rebase with --allow-unrelated, --base the previous
   original save, and its pre-apply snapshot named for that save; -m
   always, so a conflict that merges three ways clean goes on; -qq
   always, so that zfs_rebase leaves out its advice on what to run
   next, which shtetl runs itself (18, Q-A1). The
   first step leaves its result read-only, unmounted, its mountpoint
   none; it is placed before the second, readonly off and mounted at
   its own path. A canmount=off placeholder is cloned, not replayed.
   Derivations (18, Q-D1, for now; m5-derivations): at a
   step's conflicts gate a derived file's conflict is answered keep in
   the resolution and its derivation noted, and the run is taken on
   where nothing else is left; once every dataset is replayed, each
   distinct command noted runs
   once, in a chroot of the new version's tree, as the recipe's
   commands do, before step 4. So a derived file in a dataset of its
   own, a source in another dataset and a source answered from need
   nothing of their own, and a crash, which starts the roll again,
   loses nothing. The roll's recipe is resolved before the replay, for
   its derivations;
4. what the house's recipe gained since the active version was made:
   packages installed, command pieces that never ran run once. A
   changed recipe is picked up by the next roll, automatic or by hand
   (ruled). These commands, like the derivations of step 3, see the
   house's own data read-only, through views mounted into the new
   version's tree for the time they run (PROPOSAL). A roll thus writes
   only into the new version, and a command that tries to write into
   the own data fails and stalls the roll instead of writing into a
   directory that the views would later hide. A command meant to write
   there belongs in the create, which made the data. A roll makes no
   own dataset that the recipe gained since the create, as before;
5. house.conf injected, shaken on the new foundation version's
   foundation.conf;
6. removed by the ruling of 2026-12-22 (18, Q-R4). The house's own
   datasets belong to no version, so nothing of them is copied;
7. the update snapshot, `<version>@<fver>-<fbranch>-<date>-update`,
   taken -r over the new version and nothing else: it holds the last
   replayed save, and, taken last, it is what makes the version
   complete;
8. swap (7.3);
9. start (7.3).

The house is down from step 1 to step 9. A failure or a conflict in
steps 3 to 7 destroys the new version, aborting any zfs_rebase run on
it, and then lets its name on the active version go (as built,
m5-owned: kept where the destroy is refused, for the next start); the
house is back on its last working foundation, its active version is
started again, and it stalls (7.4). As built (m5-revert, PROPOSAL):
the new version is destroyed where it is not complete, which before
its update snapshot it never is. A complete version at its name is
not the roll's: one a revert left for the prune, a roll asked by hand
between a restore's switch and its convergence's prune. zfs_rebase
refuses the name, the house stalls, the version is left whole for the
prune, and a roll after the prune is a fresh build. Steps 2 to 7
write only into the new version, a snapshot of the active one and its
own data, and the active one's `shtetl:making`, so nothing needs
putting back, and step 9 runs on every way out.

After a roll: the prune (8.2), then the next foundation version
waiting, if any.

A crash during a roll is not a failure. Starting, the actor finds a
version that is not complete and destroys it, and the roll runs again;
a complete version that is not yet the one mounted is a swap left
undone, and it is done. As built (m5-owned, PROPOSAL): the house's
versions are those carrying its `shtetl:house` and the one a version
of it names in `shtetl:making`, whatever that one's own properties
say, so a crash in the root's clone form, at its conflicts gate, or
before its result is placed leaves nothing the start cannot find. The
version named, not complete, is destroyed as any is, every open
zfs_rebase run on it aborted first (a clone form's abort takes its
result away), and the name let go once it is gone; a name naming no
version, the crash having come before anything was made, or a
complete one, the swap cut short, is let go at the start, and nothing
is destroyed for it.

### 7.3 Stop, swap, start: the one difference

|       | container | system |
|-------|-----------|--------|
| stop  | jail -r | outer space: reboot -r into a root on a memory disk |
| swap  | the active version unmounted, the new one mounted at /containers/<house> | zpool set bootfs |
| start | jail -c | a real reboot |

Containers (PROPOSAL, probe P2). The jail's path is /containers/
<house>, the same for every version. The swap unmounts the active
version and puts its mountpoint back to its own path, then sets the
new version's to /containers/<house>. As built (m5-owned, PROPOSAL):
with its mountpoint the old version lets go of its `shtetl:making`
(7.1), the new version being complete and carrying its own
`shtetl:house`; a swap cut short before that leaves the name naming a
complete version, which the next start keeps and lets the name go. At
each start the host writes /etc/jail.conf.d/<house>.conf whole from
the active version's shaken recipe, read from its create or update
snapshot (section 5), and never reads it back. The jail is made and
removed from that block: jail -r undoes mount.devfs, and its other
removal steps, only for a jail its configuration names
(usr.sbin/jail/jail.c; box run 1, 14.1). Setting the new version's
mountpoint while it is mounted at its own path moves it and its
children to /containers/<house> (libzfs remounts them; box run 2,
P2.5). ZFS mounts a second dataset over the same path without a word
(P2.7), so keeping one version mounted is shtetl's to do: the swap
unmounts the old one first.

As built (m5-jail): the block holds what main's did (ruled 2026-10-14
on main) and then the house's jailconf; the shaken recipe is read
through the snapshot of the dataset that holds var/db/shtetl, the one
mounted nearest above it, since a foundation's var is often a dataset
of its own. Start is jail -cm, not -c: it makes the jail, and leaves
one that runs already as it is, so a start after a crash, or after a
restart of the daemon, is a first start. A create starts the jail
last, and the daemon's start starts every container; the daemon's
stop stops none, and the containers outlive it (ruled 2026-11-05,
Q-J1).

The house's own data (ruled 2026-12-22, 18, Q-R4; PROPOSAL, as
m5-own-line is to build it). The start's block step mounts each of
the house's own datasets on the host at /data/<house>/<path> where it
is not mounted already, and then makes, in the active version's tree,
the directory at /<path> on which the jail will see it. The block
names each own dataset as a nullfs view, a `mount +=` line, read-write,
from /data/<house>/<path> to <path> in the jail's root. The views come
after the jailconf's lines, so that a jailconf's `mount = ...` line
cannot drop them, and they are written in path order, so that a view
is mounted before any view below it. jail -cm mounts them, and jail
-r unmounts them, its own and no other jail's (P7.8). The own
datasets stay mounted on the host while the jail is down, through a
roll as well, since only a revert changes them. A dataset shared with
other houses adds views to their blocks too (7.5).

Systems (PROPOSAL, probes P3, P4). A system's versions are boot
environments under zrun/systems: each version's root has
`mountpoint=/`, and its root and children `canmount=noauto`, so that
zfs mount -a never takes another version's; rc.d/zfsbe, which runs
before it, mounts the booted one's children. The loader can boot any
kept version by hand. Stop is the outer space protocol (ruled
2026-10-15): a memory disk made a pool, the system's current root
sent into it, `vfs.root.mountfrom` pointed at it, `reboot -r`. shtetl
starts again there from rc, finds itself on that pool, and does steps
2 to 8 of the roll for that system and nothing else: in outer space
the system is stopped, so none of its containers start. Start is a
real reboot, which loads the new kernel. A failed roll reboots into
the bootfs it did not change.

As built (m6-boot-envs, PROPOSAL; ruled 2026-12-23, Q-Y1 to Q-Y3):
each version's mountpoint is its own name, not `/` (section 4). A
system the host does not run has no stop, swap or start. Its versions
are mounted at their own path only while a create, a roll or a restore
makes or reads them, and its start, which those acts end with too,
trims its own data's line and unmounts its active version. Its roll
is a container's with no jail: the active version is mounted at its
own path first, since zfs_rebase reads its saves there, and both
versions are unmounted at the end. The queue never rolls a system;
only the person's `shtetl roll S` does (Q-Y1). The system the host
runs, its active version mounted at `/`, is never mounted or
unmounted by shtetl, and its roll and its restore are refused, `S:
booted`, until m6-outer-space builds the stop through outer space.
Where the host runs another of S's versions, booted by hand from the
loader's menu, S's roll and restore are refused, `S: the host runs
V`, before anything is done, since either would take S's active
version while the host runs the other (SY16, m6-booted-older; ruled
2026-12-25).
`shtetl pkg S` is refused at its packages step, the version not being
mounted, since a system's packages wait (sprints/future-work.md).

As built (m6-outer-space; ruled 2026-12-24, Q-O1 to Q-O5): `shtetl
roll S` and `shtetl restore S V` of the system the host runs, and
`shtetl activate S` of a system it does not run, are each one forked
step of S's job, outer space's entry. The step snapshots the tree at
`/` as `<date>-outerspace`, of kind outerspace. It makes a swap-backed
memory disk of twice the tree's referenced bytes, rounded up to a
GiB, and the pool shtetl-outer on it, with no cache file and its top
canmount=off. Each feature the kernel supports is enabled there, as
zpool(8)'s create enables them, since libzfs's create enables none
and such a pool refuses the root's stream (found by m6-vm). It sends
each filesystem whole below shtetl-outer/root, canmount noauto, or
off where the source's is off, and puts the record on the copy's
root: shtetl:act, shtetl:act-house, shtetl:act-from and, for a
restore, shtetl:act-version. Then it sets
vfs.root.mountfrom and signals init to reroot. A failed step takes
away the pool and the disk, and a roll's failure stalls S as any
roll's failure before its update snapshot does. The daemon that
starts in outer space reads the record on `/`. No container's jail
starts there, and no house takes the next version waiting. Once no
house is busy, the daemon asks the act as the person's command would,
unattended; for an activation, it saves the house whose active
version was copied. When the act is over, whether it was done,
stalled or refused, the daemon sets bootfs to S's active version and
signals init to reboot. Where the daemon cannot start in outer space,
it waits shtetl.conf's `outer.wait` seconds (3600 built in, 0 at
once, -1 never) and then reboots with bootfs untouched, and so it
does where its lock or socket is refused before it starts, the lock
its own, since it opens ZFS first and reads the record there
(m6-outer-wait, ruled 2026-12-25). The replay
leaves the outerspace snapshot out, and the prune destroys it, the
lake's copy first, once the snapshot after it has arrived on the
lake. On a root no house owns, the entry destroys it itself.

### 7.4 Stalls

A stall is a state kept in ZFS like every other: `shtetl:stall`, the
step and the reason, on a foundation's dataset or on a house's active
version. A stalled object does not roll, neither on its schedule nor
when its foundation moves (ruled): it waits at its last working
version until the person restarts it with `shtetl roll`, which clears
the property. A conflict is a stall like any other failure. An
automatic roll never waits on a person; a roll the person starts with
`shtetl roll H` is attended, and at a conflict it waits for them, with
zfs_rebase's picker open in their terminal and the house down while
they answer (ruled). `shtetl freeze H` sets a stall by hand (7.2).

Without the property, a house whose roll failed would find its
foundation still newer and roll straight into the same failure.

A stall is shown by `shtetl status` and logged to syslog, one line,
the step and why, the only line a roll puts there (ruled 2026-10-20).
A scheduled roll, `shtetl roll F --scheduled` from the person's
crontab (ruled 2026-12-23, 18), is refused by a stalled foundation,
"F: stalled", so that the stall waits for the person.

As built (m7-status): `shtetl status` shows the spaces, then each
foundation's line, then each house's line followed by its queue,
"house H queued V1 V2", the foundation versions the queue would take
for it (7.2) after the version a roll of it is on, or else after its
active version's origin, by their snapshots' names, oldest first, and
no line where none waits; then the beam's (8.1). `shtetl status NAME`
shows the lines of that foundation or house alone. A queue is read
as the queue reads it, its house's recipe resolved from zconfig as it
is now; one that cannot be read is said, "house H: queued: why", the
other lines are shown, and the command exits 1. Syslog is as ruled
on 2026-10-20: errors alone, one line each.
What a roll's programs write, a line of each step's start, and what
the roll says of itself is in /var/log/shtetl/F.log, the foundation's,
replaced when a roll of it is asked. Notifying the person is a
pluggable interface, worked out at the very end (ruled; M7).

As built (m7-notifier; ruled 2026-12-23, 18): shtetl.conf's
`notify { program = "..."; }`, a section of the settings, since every
other key at shtetl.conf's top is the default recipe's (PROPOSAL),
names the program, an absolute path or a path in zconfig. At each
stall that a failure makes, a house's roll, the queue's ask of a house
or a foundation's roll, shtetl reads shtetl.conf as it is then and runs
the program with no arguments. Its standard input is the stalled
object's status line, "house H stalled WHY" or "foundation F stalled
WHY", and what it writes goes to notify.log in the log directory. A
freeze, and the freeze a restore leaves, are the person's and are not
told, and nor is a foundation's first roll, which stalls nothing. A
program that exits with anything but 0 is said to syslog, "notify:
exited N", and the stall stands as it is.

### 7.5 Data one container shares with another

This section is the ruling of 2026-12-22 (18, Q-R4) in outline, and
PROPOSAL in its details, which m5-nest built; its syntax and naming
are those of the ruling of 2026-12-23 (18, Q-S1), which m5-syntax
built. The author's example is nginx and apache. nginx's recipe has
the dataset www in its data. apache requires nginx as a container and
nginx's www as a dataset, and it has its own dataset apache, placed
in nginx's www.

A container requires another container's datasets by listing them:
`requires { nginx = [ "www" ]; }`. The list form of the key,
`requires = [ "nginx" ];`, keeps its meaning, which is a container and
none of its data, and so does `nginx = true`. The lists that two files
give for one container are their union. A container sees each dataset it requires
read-only, at the path that the dataset has in its owner's jail. A
required dataset that the other house does not have on the run, or
has only as a placeholder there, is refused when the container is
made, before any dataset of its own is made (ruled 2026-12-23, 18),
and at every start. As built, this check reads the run's
datasets and not the other recipe, because the run is authoritative
and the other house may have been made from an older recipe.

An own dataset given `in = "O:D"` is placed in the dataset D of the
house O, which its house requires: `apache { in = "nginx:www"; }` is
nested in nginx's www, at www/apache in the jails. In ZFS it is not
nested: it is data/apache/apache, beside data/nginx/www, with no
placeholder above it but data/apache. It carries shtetl:in, the name
of the house it is placed in, and shtetl:at, the path of that house's
dataset in a jail, read from the run when the house is made, so that
nginx's start finds it among the run's data, and knows its path in a
jail, without reading apache's recipe. The datasets below it,
apache/cache, inherit both, and are seen at www/apache/cache. The
merged recipe is refused when `in` names a dataset it does not
require, when an `in` is on a dataset below another of the data, and
when a dataset of the data with no `in`, of its own or above it, lies
below a required dataset, since it would sit in nginx's www where
nginx cannot see it. So no walk
of nginx's datasets reaches apache's, no property of nginx's www is
inherited by apache's, and a rollback of either one touches only that
one. The nesting exists only in the jails' views.

A jail that sees a dataset also sees every dataset nested in it,
read-only unless it is its own, because a nullfs view does not show
what is mounted below its source on the host (P7.1). nginx's jail
therefore sees its www read-write at /www and apache's dataset
read-only at /www/apache. apache's jail sees nginx's www read-only at
/www and its own dataset read-write at /www/apache. A start mounts on
the host every dataset that its jail's views come from, where it is
not mounted already, so that the houses can start in any order. The
views are sorted by path, so that each comes before any view inside
it, and two views at one path are refused. A
nested view's directory is made in the outer dataset on the host, at
/data/nginx/www/apache, by the start of each house whose jail has the
view. That directory is the only thing that one house's start writes
into another house's data.

A create of a house whose datasets are nested in another's changes
the views of every jail that sees the outer dataset. Ruled 2026-12-23
(18, Q-N3, (b)): the new views are mounted into those jails while
they run, and no jail is restarted. Each of those houses is owed the
new house's views, and when it is next idle a job of its own, "#
views" in its log, mounts each of them with mount -t nullfs -o ro at
its path below the jail's root, where jls finds the jail running and
the mount table does not hold it already, and then writes the jail's
block again with every view. jail(8) cannot add a mount to a running
jail itself, since jail -m runs no mount commands, so shtetl mounts
the view and the block names it for the stop, which unmounts it with
the rest. The block is written after the mounts, because jail -r
stops at a `mount +=` entry that is not a mount point and leaves the
jail's other mounts. A mount that is refused fails the job, and the
block is not written. A house whose jail is not running gets its
block written, and its next start mounts the views. A house being
made, or one that failed at the daemon's start, is owed nothing,
since its own start mounts what it sees.

A revert of a house rolls its own data back (8.1). If the rollback
removes the directory on which a running jail's nested view sits,
that view can no longer be reached, jail -r cannot unmount it, and the
jail cannot start again (P7.7). Ruled 2026-12-23 (18, Q-N2, (c1)):
such a revert is refused while any jail that has a view on that
directory runs, unless the person asks for those jails to be stopped.
As built in m5-nest, the check is the revert's first step, after the
beam has brought the version back to the run, since the lake's copy
may lag the run. For each dataset D of the reverted house's own data,
it finds the snapshot that D's trim will go to, by the restored
version's line (trim.c sh_trim_to, the trim's own rule, nothing
done). For each dataset of another house that is nested in D, D being
the nearest dataset above it of its own house or of the house it is
placed in, it looks for the nested view's directory in that snapshot,
through D's .zfs/snapshot directory. A dataset whose directory the
snapshot lacks is stranded. This reads the snapshot itself rather
than comparing createtxgs, as the ruling's outline proposed, because
the directory is what the view needs, and it stays right when a
nested house is made again. Every other house whose jail sees a
stranded dataset is counted: a house being made by the recipe its
ask resolved, any other by its active house.conf, and a house that
failed at the daemon's start not at all, since it has no jail and its
next start makes the directory again. Without the flag, the revert
fails at that step, before any jail is stopped, with "nested: apache
sees www/apache, which the version predates: restore with
--stop-nested", naming each counted house and the path it sees, and
it is undone as any failure before the update snapshot is. With
`shtetl restore H VERSION --stop-nested`, the counted houses are held
from that step, "house K held H" in status, and the revert's own job
stops their jails, as steps just before it stops its own, so that no
job waits on another. When the revert ends, whether it succeeded or
failed, each held house starts again in a job of its own. While a
house is held so, it takes no roll and refuses what a busy house
refuses. The check fails, with the flag or without, when a counted
house is busy, "nested: K is rolling". Every other revert stops no
jail but its own house's. A create that requires the data of a house
being reverted is refused at its ask. A crash between
a revert's update snapshot and its start leaves the trim to the
daemon's next start, which starts every house at once (Q-H1). A house
that requires the reverted one may then start first, and the trim
would strand its views as P7.7 did. The startup tree, which is future
work, is to order those starts (sprints/future-work.md).

Who may read and write inside the shared data is left to the views
and to the files' owners (ruled 2026-12-23, 18, Q-N1). A view is
read-write only for the dataset's own house, and read-only for every
other house that sees it. A change to another house's data is made by
that house's own recipe, in its commands. A recipe cannot make a
dataset read-only: `readonly` is refused among its properties, as
`mountpoint` and `canmount` are, so shtetl on the host can always
write, and a nested start can always make its directory (ruled
2026-12-23, 18). Inside the data, the files'
owners and modes decide, as they do anywhere, and the recipe's create
commands set them. nginx and apache24 both run as www, uid 80 in the
base system, so the uids agree between their jails.


## 8. Beam and prune

### 8.1 Beam

Every dataset's copy converges to its owner's (ruled): foundation
versions from zlake to zrun, house versions from zrun to zlake. In
origin order -- a foundation version before any house version cloned
from it, a dataset's snapshots oldest first -- every snapshot a space
should hold and lacks is sent, by one rule found by guid: from the
newest snapshot of the dataset's history whose guid the receiving
space already holds, wherever that is there. A dataset it has gets an
incremental; a dataset new to it is received as a clone of its
snapshot of that guid (`zfs receive -o origin=`), sent from the
owner's snapshot of it (probe P5); a dataset with no such guid, a
foundation's first version or a house's own data, gets a full
stream. No send -p; the `shtetl:*` properties are copied after
each receive (ruled 2026-10-11).

Every receive is resumable (lzc_receive_resumable). A send that breaks
off leaves `receive_resume_token` on the receiving dataset, and the
next attempt resumes from it (lzc_send_resume, with the token decoded
to an nvlist by zfs_send_resume_token_to_nvlist). Nothing is destroyed
on a failure. A broken beam is a beam not yet converged (probe P1).

A zlake on another host, which the lake remote would name, is out of
scope for now (ruled 2026-10-20): zlake and zrun are on one host. The
beam actor converges after every snapshot and on a timer, and holds
nobody up. A foundation version's arrival on zrun is what its houses
roll on.

As built (m4-beam): one actor for the pair, over three roots below
both spaces' roots: lake/foundations to the foundations
run/foundations holds, then run/containers and run/systems to
lake/containers and lake/systems. The ruling of 2026-12-22 (18,
Q-R4; PROPOSAL, as m5-own-line is to build it) adds a fourth root,
run/data to lake/data, for the houses' own data. Each data/<house>
there is a top, which is complete once it holds its create snapshot,
as a version is. A foundation is on zrun only while
a house there relies on it (8.2): the beam brings a copy there up to
date and makes none; a house's pull makes one, from the version it
needs on (M5).
A convergence is a job of looks and streams. A look reads both spaces
whole. A receive to resume below a copy's root is resumed first, and
that look does nothing else; otherwise the copies' shtetl:*
properties are made their owners', set or let go, on each filesystem
and on each snapshot of a version all there, and then each dataset's
lacking snapshots are planned by the rule above, a parent and a
clone's origin first, each stream a call forked (sh_job_fork). A look
that sent anything is followed by another. A version's top, the
root's child it is in, gets its snapshot's properties last, once
every dataset of the version is there: a version whose top's copy
holds them has arrived, "# arrived SNAP" in beam.log, and that mark
is what a house actor starting (M5) reads. A stream that fails holds
up only the streams that need it, its dataset's later ones and the
copies below one it was making; the rest go on, and the top it is in
is sent nothing more until the next convergence (ruled 2026-10-20). A
receive whose stream's snapshot is gone stays for the person's
receive -A: the beam never destroys to recover (ruled). The beam
converges at the daemon's start, when a roll makes a version, and
hourly; failing, a minute after, doubled with each failure to the
hour. A failure is said to syslog once, "beam: why", when the
convergence before did not fail so; status has a line "beam failing
WHY" for each, then "beam retrying at HH:MM", the local time the next
convergence is set for. While it converges, status says "beam
converging STEP, N versions left", N the versions the stream under
way and those after it bring, a version a top's snapshot, counted
once over its datasets (m7-status, ruled 2026-12-23, 18). The copies' roots are readonly, inherited: an
incremental receive refuses a copy changed since its base (dmu_recv.c,
"there must be no changes since fromsnap"), and with atime on a read
is a change (main's probe P8); the lake's copies are mountpoint none.
Every copy is canmount=noauto, set by the receive that makes it (4).

Restore is a beam the other way, by hand: a house version and its
foundation version from zlake to zrun.

As built (m5-restore): `shtetl restore H VERSION`, with
`--stop-nested` for the jails a revert would strand a view of (7.5,
m5-nest), VERSION a version
of H the lake keeps, one dataset's name below lake/containers, as
status and beam.log name it, H's by its shtetl:house; H's active
version is refused. The house names <run>/containers/VERSION on its
active version's root, `shtetl:making` (7.1; m5-owned, PROPOSAL), and
asks the beam (sh_beam_restore), which
plans the lake's copy's tree to run/containers by the rule above, the
other way, found by guid in the run: a dataset from the foundation a
clone stream onto the run's copy's version (which O8 of 8.2 keeps
there, ruled 2026-11-29, Q-R2). A version holds none of the house's
own data since the ruling of 2026-12-22 (7.1), so a restore brings
none back. The top is born H's, shtetl:house
set by the receive itself, and nothing else of the lake's is copied,
so the version is not complete on the run; a house version on the run
that is not complete is its restore's or its roll's, and the beam
sends nothing of it and leaves its copy's properties as they are. A
version the run holds still is restored by the same path, the beam
having nothing to send. Told, before the convergence's prune, the
house runs one job: the version's placeholders canmount=off, as the
active version's datasets of the same place are; it mounted at its
own path; the jails of the houses that require H's datasets stopped,
each by its own job (7.5, m5-nest); the jail stopped; the final save
on the active version, which also takes H's own data (7.1);
H frozen on the restored version, `shtetl:stall` "frozen" (ruled
2026-11-29, Q-R1; as built, m5-revert), a stall it had replaced
(PROPOSAL: a roll's stall was of a roll from the version the revert
leaves), so that the switch carries it; then its update snapshot, -r,
which makes it complete and the newest (PROPOSAL, the issue's: a
house version is ordered by its newest create or update snapshot,
8.2); the swap (7.3); the start, which trims H's own data back to
the restored version's last state before the jail starts (7.1); and
the houses stopped for it started again. A failure before the update
snapshot, the beam's among them, starts the old version again, its
stall as it was, and destroys what there is of the restored one where
it is not complete, then lets the name go; after it, the next start
finishes the swap, which lets it go. A crash before
the update snapshot leaves a version that is not complete, which the
next start destroys, a receive to resume on it taken away first. As
built (m5-owned): the start finds it by the active version's
`shtetl:making` whatever its own properties say, so a stream cut with
no `shtetl:house` on the top, as the box may leave one (Z19's box
note), is cleaned as one that kept it; a version the run held, its
restore cut so, is complete, and kept, a previous one.

A restore is a revert (ruled 2026-11-29, 18, Q-R1; as built,
m5-revert). Once the restored version is active, every version of H
newer than it is destroyed, on the run and on the lake, since it is
the broken one the person went back from: the old active version, and
any between the two. The restore's job does not destroy them. The
house's line does, at the start of the convergence that the restore's
end asks for and of every one after it, read from ZFS alone (8.2;
PROPOSAL, the implementer's: a crash or a refusal part way needs
nothing kept beside ZFS, since the next start keeps the restored
version active by its update snapshot, frozen, and the next
convergence's line takes the others). The house's own data goes back
to the restored version's last state, and what the newer version
gained goes with it (the author: "yes the www-U snapshot should burn
too, leaving it at www-T"). It goes back by a plain rollback along its
one line of snapshots (ruled 2026-12-22, 18, Q-R4: "we just roll back
www-U to www-T from the existing lineage @T->@U"). The start's trim
destroys on the run every snapshot of it taken while a newer version
was active and rolls each dataset back (7.1). The house's line
destroys the same snapshots of the lake's copies (8.2). The run's copy
keeps the newer one's foundation version as a later one (8.2), so
`shtetl roll H` after it lifts the freeze and builds fresh onto it
from the restored version's saves, under the destroyed version's name,
free in both spaces (7.2). The marker (m5-owned) is let go at the swap
and plays no part.

### 8.2 Prune

Counts, not ages:

- run.keep: versions of each house kept on zrun, the active one
  counted (2 built in, the active and the previous), less than
  lake.keep (ruled);
- lake.keep: versions of each house kept on zlake (5 built in);
- roll.depth: the saves a roll replays, a count or an age (the
  author: "a date length or count length").

Pruning waits for beaming (ruled): a version leaves a space only
when the other space no longer needs it there. First, a house's line
(ruled 2026-11-29, 18, Q-R1; as built, m5-revert, the rule's place
the implementer's, PROPOSAL): its active version, the newest complete
one on zrun, is the line's end (7.1), and every version of the house
on a later foundation version than the active one's, by the createtxg
of the run's copy's snapshot of its origin's guid, is past it, what a
restore went back from. The line runs at the start of each
convergence, before the beam's first look (PROPOSAL, the
implementer's, which Q-R4 offered as its choice (b); ruled 2026-12-22,
18). On zlake it first trims the copies of the houses' own data (as
built, m5-own-line, PROPOSAL): each dataset of a copy goes back to the
newest snapshot that its owner on zrun still holds. Every snapshot
newer than that one is destroyed, newest first, and the copy is then
rolled back to it, under the same `shtetl:trim` marker that the start
uses (7.1). The run's own data loses snapshots only to the start's
trim, so what the owner no longer holds is exactly what a restore went
back from. The copies are not judged by `shtetl:on`, as the plan first
said, because the beam copies a snapshot's properties in a later look,
from its owner: a snapshot that the beam sent before the run's trim
destroyed it would never receive its tag, and it would stay. The
rollback is needed because the beam's receives are not forced, and a
copy whose contents changed since its newest snapshot refuses an
incremental. If the copies kept those snapshots, the run's next save
would be sent as an incremental onto a copy whose newest snapshot is
not the stream's base, and the receive would refuse it. A crash
between a copy's destroys and its rollback leaves the marker, which
the next convergence's line finds before the beam's look. If that
rollback is refused as well, the look lets the marker go, since the
owner does not hold it, and the copy refuses the run's next
incremental until a person rolls it back (ruled 2026-12-23, 18, Q-L1:
accepted, and said in docs/configuration.md).
Then each version past the line goes from both spaces whatever the
keeps, the latest first, pruned as any house version is (below): from
zrun first, complete ones only (one not complete is its roll's), then
the copies on zlake, complete or not (one the beam had not finished),
once zrun holds no version of the name, or the beam would send it
back. A refusal stops the house's line in that space until the next
convergence; a version that is a clone of nothing the run's copy holds
has no line. Then, at the end of the convergence, what each keeps:

- zrun, a house's versions: the newest run.keep complete ones, the
  active counted; an older one goes once its copy on zlake has
  arrived at its newest snapshot. A version not complete is its
  roll's.
- zlake, the copies of a house's versions: the newest lake.keep that
  have arrived; an older one goes once zrun no longer holds the
  version, or the beam would send it back.
- zrun, a foundation: held only while a house there relies on it
  (ruled 2026-11-03). Its copy keeps every version from the oldest
  one a filesystem on zrun is a clone of, since a house rolls through
  each in order (7.2); with none, the copy goes whole. So a house
  needing an old version pulls it into a run that holds nothing of
  the foundation, and rolls forward from it. Ruled 2026-11-29 (18,
  Q-R2), as built (m5-restore): the clones in either space counted,
  as on zlake, so that every version a house version is a clone of
  stays on zrun, whether that house version is on zrun or only on
  zlake, for its restore, a copy taking no older snapshot.
- zlake, a foundation's versions: required and forward, as zrun's
  copy, the clones in either space counted, by guid (ruled
  2026-11-03); the base of zrun's copy's next stream is among them.
  With none required, only the newest is kept for now; once
  foundations are made on demand, a foundation nothing on zrun relies
  on goes from both spaces (sprints/future-work.md).

A house version is pruned by destroying it, children first. Since the
ruling of 2026-12-22 no filesystem is a clone of a house version's
snapshot, so nothing is promoted first (7.1). A foundation's
version is its snapshot on every dataset of the foundation. Versions
are ordered by createtxg, a house version by its origin's, never by
name. As built (m5-restore, PROPOSAL): a house version by its newest
create or update snapshot's, in its space, which a roll's agrees with
and a restore's update snapshot makes the newest; the house's start
picks its active version by it too. Saves on an active version are not pruned; they go with the
version, and a roll carries roll.depth of them forward. The snapshots
of a house's own data are never pruned, so its line grows for the
life of the house; a keep for them is future work
(sprints/future-work.md).

The beam runs the houses' lines at the start of each convergence and
prunes the keeps at its end, each time with both spaces read anew
(built, m4-prune: one pruner where this plan had three). A
roll, a foundation's or a house's, tells the beam of its version, so
what the new version frees goes at the convergence that carries it;
the house actor and the foundation actor prune nothing themselves. A
roll only adds a newest version, which no prune takes. Each version
pruned is a line of beam.log, "# prune NAME"; a refusal is a failure
of the convergence, said as the beam's are, once to syslog, "beam:
prune: why", and as a line of status while it fails (ruled
2026-11-03).


## 9. Actors

| actor | one per | reads when it starts | takes | tells |
|-------|---------|----------------------|-------|-------|
| foundation | foundation recipe | its newest snapshot; written@ since it; `shtetl:stall` | roll, pkg | version, stall |
| house | house | its versions by `shtetl:house`, and the one it was making by `shtetl:making` (m5-owned), the newest complete one; the foundation versions on zrun newer than its origin; `shtetl:stall` | roll, save, pkg, freeze, restore | snapshot, stall |
| beam | pair of spaces | both spaces' snapshots; resume tokens | converge | arrived |
| builder | host | nothing | a turn | turn over |
| notifier | host | nothing | stall | the person, through its interface |

There is no clock actor (ruled 2026-12-23, 18): a foundation's
schedule is a line of the host's crontab, which runs `shtetl roll F
--scheduled` as a person would run the roll.

Everything else is a process an actor runs and watches: zfs_rebase,
make, git, pkg, jail, a forked lzc_send. A step that takes long, a
build or a rebase, is such a child, and the actor answers messages
while it waits, its state naming the step under way; an actor that did
the step itself would answer nothing for an hour.

A roll found under way when the actor starts is continued or redone
from what ZFS shows (6, 7.2), so no act needs a record of its own.

shtetl is a daemon, started by rc (ruled). The `shtetl` command sends
the daemon a message over a local socket and prints the reply. Every
act a person runs is a message, and so is every scheduled one.


## 10. The runtime: C (ruled)

One process, one kqueue loop. An actor is a struct with its state and
a queue of messages, taking one at a time. Children are watched with
EVFILT_PROC, the command's socket with EVFILT_READ, timers with
EVFILT_TIMER. Nothing restarts the daemon by itself (ruled): what
would kill it would kill it again. Started again by a person, it finds
every actor where ZFS says it stands. ZFS is reached through one layer
over libzfs and libzfs_core, with a fake beside it for the mac, as on
main.

The author on the C (ruled): "we need to be very careful about the
advantage of error checking vs over-verbosity. Clean C doesn't have to
be verbose, but verbose C is painful." CLAUDE.md says what that means
for the code. Allocation, the most verbose of all checks, is not
checked at its calls: shtetl's own few allocators log a failure to
syslog and exit (ruled).

Elixir was looked at and found viable, and set aside for one language.


## 11. What the model removes

| on main | why it existed | why it is not needed |
|---------|----------------|----------------------|
| the staging tree, update.suffix | an update needed a place beside X | every foundation version gives a new version name |
| cutover and abandon, their undo lists, carrying on when run again | the update changed X itself | the swap is last, and a failure destroys what was new |
| an update refused while staging exists | one staging name per house | rolls queue, and the queue is read from ZFS |
| zlake's archive, retention.archive, "archive name taken" | an old tree needed a new name | version names are never reused; old ones are pruned by count |
| config snapshots, the sync before written@, three-word names, shtetl:config, shtetl:patches, shtetl:revision | finding what built a snapshot | the shaken recipe inside every snapshot |
| the patch pause, --continue, --skip, --abort, paused.conf | a patch failing part way through a build | roll back, stall, and start over on a warm obj cache |
| beam's forward-only checks, destroying a half-received beam, "a save whose mirror failed is done" | sends were blocking calls | convergence over resumable receives |
| age retention in date(1) units | pruning by age | counts |
| /usr/local/etc/cron.d/shtetl | schedules | the person's own crontab line, `shtetl roll F --scheduled`; shtetl installs and writes no cron file (ruled 2026-12-23) |
| S-staging, the one-shot boot, systems' own verbs | systems differed from containers | one house roll; only stop, swap and start differ |
| "builds meeting one under way wait their turn" (a TODO) | concurrent builds | the builder's queue |


## 12. Carried from the first history

Code: the configuration language -- parse, syntax, schema, cascade,
show, err, tree -- with its matrix family C, docs/configuration.md,
docs/ucl-primer.md and the doc checker. The schema loses what the new
model has no use for (update.suffix, retention.archive, age
retention) and gains run.keep, lake.keep, roll.depth and the remotes.
And the ZFS layer's lessons with it: src/fbsd/zfs.c over libzfs, its
fake, and the cells that keep the two in step.

Knowledge, as evidence, probed again where this model leans on it in
a new way:

- the M0 probe results of 2026-10-11 (planning.md 13.1 on main);
- zfs_rebase: one dataset per run; base, from and onto mounted at
  their mountpoints; history replay with --allow-unrelated --base;
  -m; a hold's release force-unmounts that snapshot's .zfs view, so
  nothing is open under it when a rebase ends;
- the foundation install: delete-old before installworld, install -C,
  the kernel through a scratch directory, installworld's backups
  removed; the build root reset by git; one obj cache per foundation;
- libzfs: setting a mountpoint mounts canmount=on datasets; written@
  needs a txg sync first; an incremental receive finds FROM anywhere
  among the target's snapshots;
- the outer space protocol (ruled 2026-10-15);
- jails: jexec, pkg -j, digits-only names refused;
- snapshot names `<object>@<fver>-<fbranch>-<date>-<kind>`, the date
  `2026-10-15T09_30_12Z` (ruled 2026-10-15).

Not carried: everything in the first column of section 11.


## 13. Epics and milestones

| milestone | done when |
|-----------|-----------|
| M0 | the probes have run on the box and the VM, and the plan holds their results |
| M1 | the skeleton: the C tree, its gate and make check; the ZFS layer with its fake; the daemon's loop, an actor that starts from ZFS after a crash, and the command over the socket |
| M2 | shake: the language carried and trimmed, the remotes; a shaken recipe made and injected |
| M3 | foundations: a real build in zlake on the box, a stall and a restart, pkg, the builder |
| M4 | beam and prune: both directions, resume after a cut, the counts, pruning that waits for the beam |
| M5 | containers: create, save, pkg, the roll on a foundation's arrival, the swap, a stall, freeze; a real jail rolled across two foundation versions on the box |
| M6 | systems: outer space, boot environments, a roll through a reboot, on a VM |
| M7 | status and syslog, the notifier's interface, the scheduled roll |

Epics: design, probes, skeleton, config, foundations, beam, houses,
systems, clock, housekeeping. The issues of M1 to M7 are written with
the M0 ruling.


## 14. M0: the probes

Box scripts on throwaway md pools, like main's M0: `probes/run.sh`, a
shared `lib.sh`, results committed back under
`probes/results/<time>/`. Each probe's cells, listed in its
header, are its matrix.

- P1 resume. A full send, an incremental and a clone stream between
  two pools, each cut part way and resumed from its token, each ending
  with the source's guids; a fresh receive refused while a token
  stands.
- P2 the active version. Two versions of a container, every dataset
  canmount=noauto; the active one mounted at /containers/H with its
  children, a jail on it; the next one mounted at its own path beside
  it, as during a roll; the swap with the jail stopped; the jail
  started again on the new one.
- P3 boot environments (VM). Two system versions under a systems
  dataset with var and usr/local, all canmount=noauto; bootfs switched;
  each boots with its own children mounted by rc.d/zfsbe and none of
  the other's.
- P4 outer space (VM). The protocol; a service rc starts on the
  memory-disk root snapshots a dataset of the disk pool, sets bootfs
  and reboots; the machine comes up on the new bootfs.
- P5 the house's own data. www cloned onto the next version from the
  final save, promoted, the old version destroyed, through two rolls;
  the lake following by the guid rule before and after each promote.
  The ruling of 2026-12-22 (18, Q-R4) replaced this model, and P7
  tests the one that replaced it.
- P6 the replay. A house's saves replayed onto a new foundation
  version as 7.2 step 3 does it, a conflict answered, the result held
  equal to one rebase of the final save, and the replay timed: the
  house is down for it.
- P7 own data through views (added 2026-12-22). Two jails, one for
  nginx, which owns www, and one for apache, which requires nginx's
  www and owns www/apache. Their datasets sit side by side outside
  both jails' roots, and each jail sees them through nullfs mounts.
  The probe checks each view's access, rolls each dataset back while
  the other house's jail runs, and checks that jail -r removes only
  its own views.

Then the ruling: the probes' results folded into this plan, and the
issues of M1 to M7 written.

### 14.1 Results

Box run 1, 2026-10-19, at 68bc7f8 (results 1c23d85): 31 ok, 4
failed. FreeBSD 15.1-RELEASE-p2, zfs-2.4.2.

- P1, 14 of 14: a full stream, an incremental and a clone stream,
  each cut part way, resume from their tokens with the source's
  guids; a fresh incremental is refused while a token stands; a token
  whose source snapshot is gone does not resume, and receive -A takes
  it away. 8.1 stands.
- P5, 10 of 10: the house's own data cloned from the final save,
  promoted, the old version destroyed, through two rolls; the lake
  follows by the guid rule with -o origin= before the promote and
  after it. 7.1 and 8.1 stand.
- P2, 8 ok before the failure: canmount=noauto versions stay
  unmounted through an export and import; setting a noauto dataset's
  mountpoint does not mount it; two versions mount side by side at
  their own paths. P2.5 failed on the probe, not the model: its jail
  was made from the command line, and jail -r undoes mount.devfs only
  for a jail its configuration names. The probe now makes and removes
  the jail from its block (b7c72e3), which is how 7.3 says shtetl
  does it; a rerun is owed.
- P6 did not run: the box's zfs_rebase predates -m. GitHub's main
  (69d8223) has it; a rerun is owed after installing it.
- P3 and P4 wait on a VM.

The harness itself worked end to end: the summary, the cleanup after
P2's failed setup (its devfs mount taken away before the pools), and
the send.

Box run 2, 2026-10-19, at 422bf9c (results 7e9be07), P2 and P6:
13 ok, 2 failed.

- P2, 13 of 13, with the jail made from its block: jail -r takes
  devfs away; the swap leaves v1 unmounted with its own mountpoint and
  v2 with its var at /containers/H, and the jail started again runs on
  v2. Answers: setting a mounted version's mountpoint moves it and its
  children there by itself (P2.5); a second dataset mounts over the
  same path with exit 0, both stacked (P2.7). 7.1 and 7.3 stand, and
  7.3 says the swap unmounts the old version first.
- P6 again did not run: /usr/local/sbin/zfs_rebase still refuses -m.
  `zfs_rebase 2>&1 | grep merge-non-conflict` prints the usage line of
  a build that has it.

Box run 3, 2026-10-20, at 7e9be07 (results 388144a), P6 alone
on zfs_rebase 69d8223: 16 ok, 0 failed.

- P6, 16 of 16: four saves replayed onto the next foundation version
  as 7.2 step 3 says, the clone form and then three dataset forms;
  step 3 stops at its conflict over /etc/motd, answered from, and
  --continue goes through; the new version holds s1 s2 s3 and then the
  update snapshot. The result equals one rebase of the final save in
  type, mode, owner, size, link, sha256 and flags, and holds what each
  side meant. Answers: the four steps took under a second on these
  small trees (P6.5), so a real house's time waits for M5's box run;
  every file's time agrees with the one rebase's, and only the times
  of the two directories the replay wrote in (etc, share) differ,
  being the moments of the two runs (P6.8). 7.2 stands.

VM run 1: shtetlvm, FreeBSD's 15.1-RELEASE ZFS VM image under bhyve on
the box (probes/vm.sh), 2026-10-21, at 3ae9d48 (results eb1e88b), P3 and
P4: 25 ok, 0 failed. zfs-2.4.2.

- P3, 15 of 15: two versions under zroot/s2sys, each a clone of the
  booted environment with var and usr/local of its own, roots
  mountpoint=/ and everything canmount=noauto. Set as bootfs, each
  booted with its own /, /var and /usr/local, none of the other's
  datasets mounted; bectl listed both; bootfs set back, the machine came
  up where it started, the probe's datasets gone. P3.6, the loader's
  boot environment menu: the author found the menu unresponsive and
  could not open it; assumed to list both, to be looked at again
  (ruled 2026-11-03, 18). Answer (P3.4): below
  the version's own /var, the image's zroot/var/audit, crash, log, mail
  and tmp are mounted, the pool's, outside every boot environment, so
  shared by all of a system's versions. 7.3 stands; m6-boot-envs is to
  say which of a system's /var is its version's.
- P4, 10 of 10: the root, 3.3 GB referenced, sent into a 7g swap-backed
  memory pool in 3 seconds; vfs.root.mountfrom pointed at it and
  reboot -r; in outer space / was the memory pool's root, a dataset of
  the disk pool took a snapshot, and bootfs was set; the rc script's
  real reboot came up on the new bootfs; set back and cleaned up.
  Answer (P4.7): 7.56 GB of user memory in outer space, of the VM's
  8G. 7.3 stands.

Dev VM run 1 of P7: the dev VM, 2026-12-23 05:17 UTC, at c15fe24
(results 20261223T051709Z), FreeBSD 15.1-RELEASE with zfs-2.4.2. The
count was 16 ok and 0 failed.

- P7.1 answers that a nullfs view does not show a filesystem mounted
  below its source on the host. Each dataset that a jail sees
  therefore needs a view of its own (7.5).
- P7.2 to P7.6 and P7.8 pass. Each jail sees both datasets and can
  write only through its read-write views. A dataset rolls back while
  other jails see it through views, even with a file in it held open.
  nginx's www rolls back with apache's jail running, as long as the
  snapshot still holds the directory that apache's nested view sits
  on. jail -r removes only the views of its own jail.
- P7.7 is a finding. nginx's www was rolled back to a snapshot from
  before that directory existed, while apache's jail ran. The
  rollback succeeded, but apache's view of its own data was left on a
  removed directory. Nothing could reach the view by its path, jail -r
  could not unmount it, and apache's jail could not start again. So a
  revert stops the jails of the houses that require the reverted
  house's datasets before it rolls them back (7.5, PROPOSAL; asked as
  Q-N2).


## 15. Verification

- The matrix comes first for each phase (CLAUDE.md). An actor's cells
  are its states crossed with its messages crossed with what it can
  find in ZFS when it starts: fresh, part way through each step, after
  a crash at each step.
- A fake ZFS behind the layer for the mac, checking in the order the
  real layer does, and a box cell for each behavior the fake claims.
- Every act is killed at each of its steps in a test, and the actor
  started again must land in a state the matrix names.
- The box for foundations and containers; a VM for systems.


## 16. Risks

- A house is down for the whole of its roll, the replay included; it
  grows with roll.depth and with what the saves changed. P6 took
  under a second over small trees; M5's box run times a real house.
- Systems need zrun on the boot pool, since bootfs is a pool property.
  main had the same constraint.
- Space: each house keeps run.keep versions, and each pins its
  foundation version.
- An active version whose foundation never moves collects saves
  without bound (8.2).
- The probes may show a PROPOSAL wrong; P2 and P5 are the ones most of
  section 7 stands on.


## 17. Out of scope

Several run hosts sharing one lake (nothing in the beam rules it out),
and a lake on another host at all (ruled 2026-10-20). shtetl updating
the recipe repositories: a `shtetl upgrade-conf` may come later, or
never (ruled 2026-10-20). A TUI. Moving a house to another foundation
recipe. Dropping a foundation's datasets. The notifier's channels,
until M7.


## 18. Rulings

### 2026-10-18 (the re-architecture)

The author's message that opened this history:

    We need to zoom out and re-architect. I'd like a new branch with a
    new history. You should write a claude guideline doc that includes
    "All lines of code must be justified. Simplicity is good. Edge
    cases are a sign of bad pipelining. Instead of catching all
    edge-cases, write interfaces that make them disappear".

    we fundamentally have a config language which has been pretty
    successfully nailed down. That's working well. We shake a config
    and inject it into the final built object. This is all good.
    Because we now inject the config into the built object, we no
    longer need to take config snaps at all. zconfig is JUST a
    collection of remotes and recipes.

    The existing config layering scheme is good. We can keep the two
    layer defaults & imports over object configs and imports scheme.

    Fundamentally we want much more of an actor model. We may even
    want to rebuild in elixer or something built around this concept.
    (Consider if this is viable)

    Foundations are simple. Each foundation gets its own dataset and
    updates are snapshots on that dataset. Easy, nice, linear.

    Containers/Systems (henceforth collectively known as Houses)
    update packages and saves in linear snapshots. They update
    foundations into new datasets. This can be scheduled in a new,
    simpler, world because we can name each House:
    zrun/[Type]/<Foundation>-<House Name>. As the foundation is moved,
    the dataset namespace is new. Pruning is simply a matter of
    removing no longer desired versions.

    This is better than -staging because it rolls instead of
    requiring resolution before the next update.

    When patches fail to apply cleanly on a foundation it stops
    rolling. when rebases fail to apply cleanly on a house, it stops
    rolling. An alert system to the user could be implemented.

    Beaming is a matter of eventual consistency between zrun and
    zlake. This can be treated as a networking problem, NOT a
    blocking call.

    Keeping a date length or count length of snapshots between house
    rebases onto new foundations is still good. Auto pruning the
    number of kept old versions of houses on zrun and zlake can be
    reduced to a count number and not a date length. We also no
    longer need zlake/archive since we can just have zlake/[House
    type]/[house name] now that house names are UUIDs.

    Systems still require a guarantee of stoppage before updating.
    Containers can do this on a running system by calling stop.
    systems must stop the computer to do their final stage of update.
    This can be scheduled or manual. All updates therefore can be
    scheduled or manual. All houses can be treated homogeneously. The
    only real distinction is whether stop is a jail stop or
    outerspace reboot followed by real reboot (to catch new kernel).

And on the planning:

    Make a new sprint folder, and don't be afraid to work from
    scratch. Borrow project planning ideas from the zfs_rebase local
    sprint json as well as its ruleset in that project's memory. It
    works quite well

So: a second history on branch v2, with CLAUDE.md (the author's
sentence first, then the zfs_rebase project's rules) and this sprint
folder with the zfs_rebase project's tracker format. The configuration
language and its two layers are kept. The shaken recipe goes into
what it built. Foundations are one dataset with linear snapshots.
Houses are containers and systems alike: linear snapshots on a
version, and a new version for each foundation version they roll
onto. A failed patch or rebase stops that one object rolling and
tells the person. Beaming is convergence. Old versions are pruned by
count, and there is no archive. Stop and start are the one difference
between the two kinds of house.

### 2026-10-18 (the fourteen answers)

Asked fourteen questions on the first draft of this plan, the author
answered:

    1. that's still correct. A house can't update until a new
    foundation gets to zrun, THAT's the trigger.
    2. Your intuition is correct. the foundation snapshot name will be
    used in the house dataset name
    3. yes, number one. This is a collection of:  FreeBSD src remote.
    Patch repos. Recipe repos (plural). lake remote (not git, but
    zfs).
    4. zconfig is still a zfs dataset. the user may snapshot. but does
    we do not need to any more.
    5. stack with the shaken recipe. A new foundation build will be
    done if the recipe changes and the user can guide all this. We
    don't need to.
    6. Only one house version of a container is mounted at any given
    time. That's the active one. During an update the mounted dataset
    is swapped. simple.
    7. your intuition is correct. Simply roll back to the latest
    working version of that foundation and mark it stalled until the
    user steps in and restarts it.
    8. If a house is stuck in a conflict. it's stalled. Much like a
    foundation, a stalled house simply doesn't react to new
    foundations coming in. It rolls back to its last working
    foundation and waits there. If a house is mid-build and a new
    foundation comes in, this isn't actually a problem. This is a
    message queue. The house doesn't look for a new update message
    until it's in a state where it's ready to update. In this way,
    houses roll through every foundation beamed down.
    9. There is no such thing.
    10. Yes, shtetl status and syslog. No further detail will be
    fleshed out here until the very end. The notification should be a
    pluggable interface.
    11. yes, pruning must wait for beaming consistency
    12. Yes, shtetl is a daemon now
    13. Ok, we keep it in C, but we need to be very careful about the
    advantage of error checking vs over-verbosity. Clean C doesn't
    have to be verbose, but verbose C is painful.
    14. Then it'll be picked up by the next manual or automatic build.
    What is a switch? what is this? Stop the number of triggers
    ballooning. It's a simple Foundation > House cascade with
    automatic rolls

So: foundations are built in zlake and beamed to zrun, and a
foundation version reaching zrun is what a house rolls on; houses are
written on zrun and beamed to zlake. A house version is named for the
foundation snapshot. The remotes are the FreeBSD src remote, the patch
repositories, the recipe repositories and the lake remote. zconfig
stays a dataset that shtetl never snapshots. A house stacks on the
shaken recipe its foundation version carries. Only the active version
of a house is mounted, and a roll swaps it. A foundation that fails
rolls back to its latest working version and stalls until the person
restarts it; so does a house, and a stalled house takes no new
foundation versions. Rolls queue, and a house rolls through every
foundation version that reaches zrun. There is no switch, no roll
while live and no catch-up: a house's roll is one sequence, from
stop to start. Stalls show in shtetl status and syslog, and the
notifier is a pluggable interface left to the end. Pruning waits for
the beam. shtetl is a daemon, written in C, without verbosity. A
changed house recipe is picked up by the house's next roll.

### 2026-10-19 (three of four more)

Asked four questions that the fourteen answers raised (open-questions.md),
the author answered, with box run 1 pushed:

    probe pushed.

    1. Correct
    2. What does this actually mean?
    3. This will just never happen. If it does, syslog and die. Don't
    reboot because literally why would this happen. in the case it
    does, then it'll just happen again. This is paranoid behavior.
    4. yep.

So: an automatic roll never waits on a person and stalls at a
conflict; a roll started by hand is attended and waits for its person
at the picker (7.4). Allocation failure is logged to syslog and the
daemon exits, and nothing restarts it by itself (10). Each recipe
repository is a directory of zconfig of its own, and one recipe name
in two of them is refused (4). Question 2, whether a house may hold a
foundation version that has arrived, is asked again in plainer words.

### 2026-10-19 (the last of the four)

Asked again whether a house may hold a foundation version that has
arrived, the author answered:

    Yes, a foundation schedule is the only one. Freeze is a command
    that can be used to pin a house to an update. That's all we build
    for now.

So: the foundation's schedule is the only schedule, and a house rolls
as soon as its foundation's version arrives. `shtetl freeze H` pins a
house where it is, and it is the one control a house has over its
rolls (7.2).

### 2026-10-20 (the two the issues raised)

Asked who updates the recipe repositories in zconfig, and how the beam
reaches a lake on another host (open-questions.md, with the issues of
M1 to M7), the author answered:

    1. shtetl never updates repos, correct. we can write a shtetl
    upgrade-conf or something later. not now, and we may never.
    2. consider this out of scope for now. Do not need to implement
    this

So: shtetl clones a recipe repository that is missing from zconfig
and never updates one; a recipe changes when the person changes it,
and the next roll of what it builds picks it up (4). A lake on another
host is out of scope (8.1, 17): m4-lake-remote leaves the tracker.

### 2026-10-20 (four of M3's decisions)

Told of four decisions M3 made on its own (the pkg roll's
foundation.conf, the head made before the src, the order of the
packages and the commands, two rolls in one second), the author
answered:

    No re-inject on a pkg roll: correct. whatever the foundation's
    shipped pkg list is in the included conf in var is is what's used
    as the list for pkg roll.
    Head made earlier: technically fetching source can be done first
    since source lives outside the final build (destdir) but yes.
    Order of packages and commands: correct!
    Same-second rolls: yes, out of scope. do not concern youself with
    it.

So: a pkg roll leaves foundation.conf as its version wrote it, and the
packages it upgrades are the ones that file lists, not the recipe's as
it is now (6). The head is made and mounted before the src steps, as
built (6). commands-external, then pkg, then commands, as the docs
say. Two rolls of a foundation in one second are out of scope.

### 2026-10-20 (where a roll's output goes)

Told that build run 1 put a build's whole output in syslog, 109,000
lines, and offered a file per foundation for it, with syslog keeping
the daemon's events, the author answered:

    that recommendation seems good. the only think in syslog should be
    one error print per stall

So: what a roll's programs write, and what the roll says of itself,
goes to /var/log/shtetl/F.log, the foundation's, replaced when a roll
of it is asked (7.4). Syslog gets one line for each roll that fails,
"foundation F: STEP: why", and nothing else of a roll; a daemon that
cannot start or runs out of memory still says so there (10). m3-logs.

### 2026-10-20 (the beam's first review)

Told of m4-beam's decisions, the author answered:

    1. received copies being read only is good, but I can't imagine
    that reading from a dataset actually causes an incremental to fail.
    Doesn't it use snapshots as increment points anyway which are
    intrinsically readonly?
    2. ok that works
    3. you're using far too few words here for me to make sense of, but
    it seems correct
    4. Oh, a failing beam can write to syslog too. I'm just saying
    syslog should be a minimal amount of errors, but it should be our
    errors.
    5. Yes, exponential backoff sounds great.
    6. what? Does this mean failing to beam F1 stops F2 from beaming?
    or just F1->increment2?
    7. what does this mean for automatic recovery as in 5?

    RE: prune respect: Yes, archive-zrun and archive-zlake are
    different (whatever the actual keys are), and archive-zrun <
    archive-zlake or else there's a problem.

So: the receiving roots stay readonly (1): the increment point is a
snapshot, but the stream lands on the copy's live filesystem, which
must not have changed since that snapshot (dmu_recv.c,
recv_begin_check_existing_impl, without force), and with atime on a
read writes the access times. A version's arrival is the mark on its
top's copy (2), and the copies' shtetl:* properties are made their
owners' in every look (3). A failing beam says so to syslog (4), its
own errors and few: each failure once, when the convergence before did
not fail so. The retries back off exponentially, a minute doubled to
the hour (5). To 6: as built, the first failing stream ended the
convergence, so F1 held up F2; now a failure holds up only the streams
that need it (8.1). 7 is Q-B1 in open-questions.md. Prune: run.keep
must be less than lake.keep, refused otherwise (m4-prune, 8.2).

### 2026-10-20 (Q-B1: the beam destroys nothing to recover)

Asked whether the beam may destroy what blocks it in the two failures
that never heal by themselves, a receive to resume whose stream's
snapshot is gone from the owner, and a copy whose newest snapshot is
newer than the newest it shares with its owner, the author answered:

    no, keep these unrecoverable stalls. Clearly they are an outcome
    of human intervention and should not be paved over.

So: the beam takes nothing away, neither a receive to resume nor a
copy's snapshot. Both failures stay, said once to syslog and on a
line of status, and hold up only the dataset and what needs it, until
the person who caused them sees to them, with zfs receive -A or by
destroying the copy's snapshot (8.1).

### 2026-11-03 (unmounted by default)

Build run 5's import mounted the beam's copy of box on the run space,
read-only, its empty usr placeholder with it, and failed on usr/local:
the copies came in canmount=on, the default. Asked whether a copy on
the run space should be mounted at all, the author answered:

    foundations in zrun/foundations don't ever need to be mounted
    except possibly for the internals of zfs_rebase. otherwise
    there's no good reason to have foundations mounted. they're just
    clone sources. one system is mounted at a time and all running
    containers are mounted. everything is unmounted by default.

So (4): every filesystem a receive makes is canmount=noauto, set
locally (aef72be), and so is every dataset a roll makes, the lake's
foundation, its datasets and its obj cache (719d2fe). A placeholder
stays canmount=off.

### 2026-11-03 (P3.6, the loader's menu)

Asked whether the loader's boot environment menu listed both versions
in VM run 1, the author answered:

    sorry, I don't remember. I think the loader menu was pretty
    unresponsive if I remember correctly, so I couldn't click into
    it. let's circle back to that and just assume everything is OK
    there.

So P3.6 is taken as passed and stays open to be looked at again on a
later VM run; probe-boot-envs is tested on the rest.

### 2026-11-03 (Q-P1 and Q-P2: a foundation's keep, the prune's account)

Asked (Q-P1) whether a foundation no house is on keeps only its
newest version, the author answered:

    I like that answer, yes, we only keep the latest version of a
    foundation nothing relies on, but we should be even more
    aggressive. Let's delete unused foundations. This way if we need
    an old version of the foundation we can pull from that version
    forward later. Eg if a container we build at time T requires
    foundation@T-3, we can sync T-3. if we kept tracking T only, we'd
    have to do some weird stuff to get T-3..T

and of Q-P2, each version pruned a line of beam.log and a refusal
said once to syslog and in status: "Q-P2 sounds great".

So (8.2): on zlake, where a foundation is built, it keeps its latest
version and the ones something relies on. On zrun a foundation is
held only while a house there relies on it; with none, its copy is
destroyed whole, and the beam no longer carries a foundation to zrun
by itself (5cce65b). A house that needs a version, at its creation or
a restore, pulls the foundation from that version on (M5), into a run
that holds nothing of it, so an older version comes as easily as the
newest. That reading is the implementer's; the words above are the
ruling.

### 2026-11-03 (Q-F1: required and forward; foundations out of sight)

Asked (Q-F1) how a container would reach a point older than its
foundation's newest, the author answered:

    let's just not worry about the old-fonudation problem for now.
    Let's take the simplest answer where we just prune unused
    foundations from everywhere and just keep required + forward.
    Yeah it would have to come with on-demand foundations. We'll want
    the user to interact with the program in a "foundation
    transparent" way anyway. the user should really only care about
    containers and systems and foundations get built behind the
    scenes to fulfill requirements.

So: no going back on a timeline. In both spaces a foundation keeps
every version from the oldest one something is a clone of, forward
(8.2), and a foundation nothing on zrun relies on goes from both,
once foundations are built on demand to meet the requirements of the
containers and systems the person asks for; until then the lake keeps
its newest. Foundations drop out of the person's view: they are
shtetl's to build, keep and prune (sprints/future-work.md).

### 2026-11-03 (a container's foundation: picked, then checked)

Told that m5-create has the person name the foundation, `shtetl
create H --on F`, until a container's requirements choose it, the
author answered:

    oh containers will never lock you into a container, it's just
    that we'll run a compatibility check between the container and the
    picked foundation. I guess the user will have to pick a foundation
    during picking a container, that's true

So `--on F` is the design, not a stopgap: the person picks a
container's foundation as they make it, and the container's
requirements are a compatibility check against the pick, not a way to
choose one; its ver is the check built (m5-create).

### 2026-11-04 (the foundations available to a container)

Told that "lock you into a container" was read as a container bound to
its foundation for good, the author answered:

    oh huh, I guess you could rebase a container onto a different
    foundation during an update. strange, but totally doable. I just
    meant that a container config file won't define a foundation by
    name, just by needed constraint. Any foundation that meets those
    constraints will be available for the container.

So a container's recipe names no foundation, only the constraints it
needs, and every foundation that meets them is available to it; the
person picks one of those as they make it, `--on F`, the check
refusing one that does not meet them. Rebasing a container onto
another foundation during an update is doable, and future work
(sprints/future-work.md).

### 2026-11-05 (Q-J1: the jails outlive the daemon; a startup tree)

Asked whether the daemon's stop should stop every container's jail
(Q-J1, recommended for the host's shutdown), and told that a docs
example started a service in a container's commands, which run in a
chroot before its jail starts, the author answered:

    no, stopping the daemon shouldn't stop the jails.
    and yes, drop the line. We need to create a dependency startup
    tree however. Put this in future work with the rest of the
    containers dependency work

So the daemon's stop leaves every jail running, as built (m5-jail),
and its next start finds them running and leaves them so (jail -cm).
The example's `service nginx start` is gone from the docs: a
container's commands set things up and start nothing, and the jail's
rc starts what rc.conf enables. The containers are to start in the
order their dependencies give, a tree; that is future work, with the
rest of what a container's `requires` is to mean
(sprints/future-work.md).

### 2026-11-05 (Q-H1: one house's failure at the start; rc scripts)

Asked whether ZFS refusing one house as the daemon starts should stop
the daemon's whole start, as built, or leave that house out (Q-H1),
and told that what is left to refuse is a dataset's mount, unmount or
destroy, the pool being the boot pool, the author answered:

    for now just log one error in syslog and mount and start the
    rest. in container dependency future work we'll have a tree of
    dependencies.

    oh, shit, we should have just used rc scripts shouldn't we. We'll
    use those for the future work dependency tree for container
    startup

So a house ZFS refuses at the start is said once to syslog, "house H:
why", and left out, failed, until the next start; every other house
is mounted and started (built, H18, H19). The startup tree of the
containers' dependencies is to be made of rc scripts, rcorder giving
the order; that is future work (sprints/future-work.md).

### 2026-11-05 (a house's packages; one namespace)

Asked, as m5-save-pkg began, which packages `shtetl pkg H` upgrades
and how the verbs tell a house from a foundation of the same name,
the author chose, of the options given:

    Only its own (Recommended): the packages the container's
    house.conf lists, less those its foundation.conf lists. The
    foundation's packages are upgraded by the foundation's pkg roll
    and reach the container when it rolls onto that version, so the
    two never upgrade the same package.

    One namespace (Recommended): a house and a foundation never share
    a name: `shtetl create H` refuses a name a foundation has, and a
    foundation's first roll refuses a house's name. Each verb then
    finds exactly one thing.

So a house's pkg upgrade is its own packages, read, as a foundation's
pkg roll reads its list, from what the version shipped: house.conf
and foundation.conf in its create or update snapshot. And a name
names one house or one foundation, never both; `shtetl pkg NAME` and,
from m5-roll, `shtetl roll NAME` act on whichever it is.

### 2026-11-14 (Q-A1: zfs_rebase -qq)

Asked what to do about zfs_rebase's closing advice ("place it with
zfs inherit mountpoint ...", "continue with: zfs_rebase -c ... -i"),
which lands on the person's terminal in an attended roll and is wrong
there, shtetl running the next step itself (Q-A1, recommended: a way
in zfs_rebase to leave the advice out), the author answered:

    -qq should silence even the ending tooltip messages

So zfs_rebase gains a second level of its --quiet, -qq, latched in
the run's record as the first is: beyond the final check's report,
it leaves out every line, or the part of a line, that names a command
to run next; refusals, what the run did, why it stopped and the exit
status stay (zfs_rebase_tool branch qq, 1cbda8e). shtetl passes it at
every replay start, beside -m (7.2 step 3); the picker's -c carries
none, the tool refusing it there and reading the level from the
record.

### 2026-11-29 (Q-D1: a derived file, remade after the replay for now)

Asked when a roll should remake a derived file whose conflict no
merge answers (Q-D1, recommended: once after the replay, in a chroot
of the new version, as built), and told that the replay's snapshots
between saves then hold the old file beside its merged source, the
author asked whether every dataset's step could instead be brought to
its conflicts gate, the commands run over the merged sources and the
made files answered keep, and whether the limit was zfs_rebase's, a
rebase made in a private mount of one dataset. Told that it was, and
that a source answered onto or from is carried out only by the
--continue that goes on to done, and recommended keeping what is built
until zfs_rebase can do both, the author answered:

    yeah alright let's not go digging into zfs-rebase too hard. the
    issue for zfs-rebase should contain:

    --recursive (we need to define foreign mounts too. eg z_two/bob
    being mounted into the location of z_one/parent/[bob-here])

    --no-finish -> (or maybe this is already done in another way, eg
    we need to get phase 2 (merging) running over accepted files, and
    then stopping, to re-do phase 2 on the next kick if there's
    unanswered files. like a redoable partial completion phase 2.
    This allows us to keep the text merges, not finish the rebase,
    and regenerate the binaries then answer keep and get it all
    kicking in the second run). What I'm saying about "maybe this is
    already done", is maybe --continue should function like this with
    a partial manifest?

and then, of a flag or a plain --continue that does it:

    yeah we probably want like --continue --partial

So derivations stay as built (7.2 step 3, m5-derivations): a derived
file's conflict is answered keep and noted at the gate, and each
distinct command noted runs once after the replay, in a chroot of the
new version; the snapshots between saves keep the old file, and the
update snapshot holds the remade one. The issue is filed with
zfs_rebase's future features (freebsd-development,
sprints/future-features.md, "--recursive and --continue --partial").
When zfs_rebase has both, a roll is to replay save by save across the
house's datasets and remake a derived file at each step's gate, in
the tree as it will be; that is future work (sprints/future-work.md).
A derivation's `source` stays, the recipe's word on what the file is
made from.

### 2026-11-29 (Q-R1 and Q-R2: a restore is a revert; the run's keep)

Asked, of a restore (m5-restore), what a house rolls onto after one
(Q-R1, recommended: only a foundation version newer than every one it
has a version on, as built, so that a roll never makes a version
whose name is taken), and which foundation versions the run keeps for
one (Q-R2, recommended: every one a house version in either space is
a clone of, as built), the author answered:

    R1:
    1) we shouldn't keep web-U as previous to web-T when we roll
    back to T, right? because that means we have a
    non-linear-time-issue. eg T-U-T ? Let's just drop U when rolling
    back to T.
    2) if old web-U exists, which it should, this is what we
    rehydrate. no additional rebasing required.
    3) we just put a frozen userprop flag to stop the auto-roll back
    up to U, right?

    R2: yes the required keep-set of foundations is the superset
    union of all foundations required by all alive houses, whether
    they're hydrated or not (freeze-dried)

and then, told that this was read as web-U kept on the lake and
brought back by a later roll, and asked what a roll should do where
the lake keeps it no more:

    no, if we revert to T, U should be burninated everywhere. a
    rollback happens when U is broken, so we need a fresh build
    attempt if we're ever to un-break it. Your second concern about
    the lake not having web-U is pretty stupid. how would we move on
    on run to get things into lake without run, the authoritative
    pool, being upset about having or not having something available
    in the archive... it just doesn't follow human concerns.

and, told that the newer version's own datasets (www) hold what the
house wrote after its roll, which the restored version's do not, and
asked whether that goes with it:

    yes the www-U snapshot should burn too, leaving it at www-T

So a restore is a revert. Once the restored version is active, after
its update snapshot, every version of the house newer than it is
destroyed, on the run and on the lake: the person went back from it
because it is broken. Its own datasets go with it: the restored
version's www stays as that version holds it, and what www gained on
the newer one is destroyed. The restore freezes the house
(`shtetl:stall` "frozen" set on the restored version, 7.2), so
nothing rolls it until `shtetl roll H`. A roll after it is a fresh
build onto the next foundation version, as any roll is, from the
restored version's saves, and its name is free, the version that had
it gone. So the
queue reads the run alone, as it did before m5-restore, and the rule
m5-restore built for it (O14), which read the lake, goes. The run is
the authority; the lake is its archive, and nothing a roll does turns
on what the lake holds. The work is m5-revert.

And the run's copy of a foundation keeps every version a house
version is a clone of, whether that house version is on the run
(hydrated) or only on the lake (freeze-dried), and every later one,
as built (O8, 8.2): the union of what every house needs, with the
forward versions a house rolls through. No verb removes a house yet;
when one does, its versions stop counting. A house version brought
back always finds its foundation version on the run.

### 2026-11-29 (Q-R3: a revert the lake refuses, left to the person)

Asked, of m5-revert, what to do where the lake refuses its part of a
revert, a person's hold or clone on the lake's copy, and the person
then runs `shtetl roll H` before seeing to it, so that the new
version takes the name the lake's old copy still holds and every
stream of the beam to it fails (Q-R3, recommended: leave it to the
person, as Q-B1 ruled for the beam's other stalls that do not heal),
the author answered:

    yeah that's not something we're going to solve

So it is left to the person, as built: the prune says its refusal in
syslog and status, status shows the stream's failure ("beam failing
WHY", 8.1), and the person destroys the lake's old copy by hand
(tests/MATRIX.md O31).

### 2026-12-22 (Q-R4: one line of own data for each house; nesting by views)

Asked about the first convergence after a revert, which failed once
because the restored version T's www had been made on the run as a
clone of the newer version U's www (Q-R4, recommended (a): the
restore promotes T's own datasets off U's at its switch), and told
the question again in simpler terms, the author answered:

    why is www's T built on top of U, we don't roll T-U-T, we just
    roll back www-U to www-T from the existing lineage @T->@U.
    Simple rollbacks. simple. keep it shrimple shtupid

The page q-r4-www.html, beside open-questions.md, then drew the model
that this asks for. In it each house keeps a single dataset for each
of its own datasets, and a revert is an ordinary `zfs rollback` along
that dataset's one line of snapshots. Shown the page, the author
answered:

    so this new version works pretty well. we just have to make sure
    it works with nested ownership. say nginx owns /www/ and apache
    owns /www/apache/ does rollbacks work ok still?

and then, of how the two containers would be written:

    in recipes, theres both a datasets collection, and a requires
    collection. nginx woould have datasets www, and apache would
    require nginx (require container dependency) and www (require
    dataset dependency) and would have its own dataset www/apache.

    note. I think we made the recipe syntax so you can declare
    mountpoints for additional datasets? anyway either www/ sits
    outside the roots of all containers or its inside nginx's root,
    and then www/apache would be outside apache's root

    note 2. i havent thought about permission bugs with nginx needing
    to read all of www's subfolders and apache needing to be able to
    write to www/apache...

The author was told several things. First, rollbacks work with
nesting if apache's dataset is nested in nginx's only where it is
mounted and not by its ZFS name. Second, the recipes cannot say this
yet, because `requires` names only containers and a recipe cannot
give a mountpoint. Third, the first layout, with www outside every
container's root and each jail seeing the datasets through nullfs
mounts, lets each house revert without stopping the other. Fourth,
one case was to be tested on the dev VM first. Fifth, permissions
would be a question of their own. Asked whether to record the
single-www design with these nesting rules as the answer to Q-R4, the
author answered:

    yeah let's roll all of these together. this is the end goal
    anyway

So none of Q-R4's three choices is taken, and the model of 7.1 that
they patched is replaced:

- A house's own data is a set of datasets outside its versions, below
  data/<house> (4). Each dataset keeps one line of snapshots for the
  life of the house. A revert rolls it back along that line: the
  snapshots taken while a newer version was active are destroyed, on
  the run by the house's start (7.1) and on the lake by the house's
  line (8.2), and nothing is cloned or promoted for it. What U's www
  gained goes, as Q-R1 ruled ("yes the www-U snapshot should burn
  too, leaving it at www-T").
- Nesting exists only where the datasets are seen. In ZFS each
  house's datasets sit beside every other house's, and each jail sees
  them through nullfs views, outside every container's root, which is
  the first of the author's two layouts (7.3, 7.5).
- `requires` gains a container's datasets (7.5).
- A recipe still cannot give a mountpoint. docs/configuration.md
  refuses `mountpoint` among a dataset's properties, and a dataset's
  path is where its house's jail sees it (7.5).
- The work is probe P7 first, then m5-own-line for the single line
  and the views of a house's own data, then m5-nest for shared and
  nested data, then the box run.

PROPOSAL, the implementer's, in these: the names data/<house> and the
mountpoint /data; the property `shtetl:on` and the trim at the start
(7.1); the line at the start of each convergence (8.2); the form
`requires { nginx { datasets = [ "www" ]; } }`; and how views are
written and their directories made (7.3, 7.5).

P7 then ran on the dev VM (14.1). It showed that one thing the author
was told holds only in part. A revert of nginx keeps apache running
only when the snapshot that nginx goes back to still holds the
directory on which apache's nested view sits. So 7.5 proposes that a
revert stops the jails of the houses that require the reverted
house's datasets first, and that is asked as Q-N2. Permissions are
asked as Q-N1, and the restart of running jails that a nested
house's create needs is asked as Q-N3.

### 2026-12-23 (Q-N1 and Q-L1, and the findings M5 left)

Shown the four open questions and the findings that m5-nest,
m5-own-line and m5-box left unbuilt (sprints/roadmap.html), the
author answered each in turn.

Of Q-N1, who may read and write shared data (recommended (a): the
views alone give the split, and the create's commands set owners
where a service needs them):

    yes it should be readonly for everyone except the owner. this is
    intentional. nginx ( or a second sub-app ) shouldn't be able to go
    mucking around with someone else's data. Nginx just reads and
    serves. Anything nginx needs to edit will have to be edited via
    commands in the recipe or something. Your read is correct here.

So (a) is ruled, as built. A dataset is read-write only in its own
house's jail, and every other jail that sees it reads it. A change to
another house's data is made by that house's recipe, in its commands
(7.5).

Of Q-L1, a crash in the middle of trimming the lake's copy
(recommended (a): accept the case and say it in the docs):

    yeah we don't need to cover all exact edge cases it's... futile.

So (a) is ruled, as built, and docs/configuration.md says what a
person sees in that case and what to do (8.2).

Of m5-nest's third finding, that a dataset another house nests in
must not be read-only on the host, since the nested start makes a
directory in it:

    Yes, that's true. To be fair, shtetl should be opinionated anyway.
    Instead of forcing all the recipes to declare their own nitty
    gritty aspects, we should just opinionate a one-size-fits-all
    option. Datasets created are writeably by the jail owner, and
    readable by all others. The orchestrator can write to all

So shtetl decides who writes, and a recipe does not. A house's own
data is read-write in its own jail and read-only in every other jail
that sees it, as the views already make it, and shtetl on the host
can write to all of it. `readonly` joins `mountpoint` and `canmount`
among the properties that a recipe may not give. m5-nest builds it.

Of m5-own-line's finding that a recipe giving www/x before www made
www a placeholder and lost its properties:

    Yes, all datasets must exist first in hierarchical order. Requires
    datasets are checked and then can be used as parents in the
    datasets section.

So a create first checks that every dataset it requires of another
house is on the run, and only then makes its own datasets, in path
order, a parent before its children, as a foundation's build already
does (4, 7.5). m5-own-line builds it.

Of zfs_rebase losing a stop that arrives before its conflict picker
opens (m5-box, Findings):

    We can write and fix this in the zfs_rebase project then

So it is filed and fixed in zfs_rebase's own project, and nothing
changes in shtetl.

Of the conflict over /var/log/userlog, which pw writes both in a
foundation's commands and in a container's (m5-box, Gotchas):

    like... maybe? this isn't a real concern I don't think and we can
    reason about it later

So it is left as it is, written down in m5-box's worklog only.

The answers to Q-N2 and Q-N3, and to m5-nest's first finding, asked
for more before a ruling. open-questions.md puts each of them again,
with what the author asked and the choices as they now stand.

### 2026-12-23 (Q-N2: a revert to before a nested house, refused unless asked)

Asked again with three choices, (a) to stop every house that requires
the reverted house's data on every revert, as built, (b) to stop them
only when the revert goes back to a snapshot older than a dataset
nested in that data, and (c) to refuse such a revert, the author
answered:

    honestly C might be right on Q-N2. Just refuse to roll back nginx
    to before apache exists without first doing something manual to
    apache...

shtetl has no command that stops one house, since freeze only holds a
house from rolling. So the manual step was put as (c1), a flag on the
restore that asks for the stop, or (c2), commands to stop and start a
house. The author answered:

    yeah c1 works for N2.

So (c1) is ruled (7.5). A revert to a snapshot older than a dataset
nested in the reverted house's data is refused while a jail with a
view on its directory runs, and the refusal names those houses; with
the restore's flag, the revert stops them and starts them after its
own start. Every other revert stops no jail but its own house's. It
is to be built in m5-nest; until then (a) stands as built. It was
built later that day (adfecef) with the flag named --stop-nested, and
passed on the box at 215b4f2 (NS34).

Asked on the way whether apache's dataset could be mounted on the
host inside nginx's, at /data/nginx/www/apache, a test on the dev VM
on 2026-12-23 showed why not. On a scratch pool, zn/nginx was made
and snapshotted, then zn/apache, a dataset beside it whose mountpoint
lay inside nginx's mount, for which ZFS made the directory. zfs
rollback -r zn/nginx to the snapshot from before succeeded and
removed the directory, and zn/apache stayed mounted where no path
reached it, as P7.7's view was; zfs unmount zn/apache could still
take it down. Such a mount sits on the directory even while apache's
jail is down, so stopping apache would no longer be enough. The
author agreed: "oh right we want non-nested mounts specifically so
that zfs doesn't muck with our data". The host mounts stay apart. The
author's further point, that apache's dataset needs no www layer in
its ZFS name, is taken up in the recipe syntax proposal (Q-S1,
recipe-syntax-proposal.md).

### 2026-12-23 (Q-N3 (b); Q-S1 adopted, with requires for sees)

Asked whether a new nested house should be mounted into the running
jails that see the outer dataset (Q-N3 (b)), and whether to adopt
the recipe syntax of recipe-syntax-proposal.md and build it with
Q-N2's (c1) and Q-N3 before M5 closes (Q-S1 (a)), the author
answered:

    I like your new recipe syntax, but sees should be requires. N3,
    yes, option b. and yes, build this neew recipe syntax and
    everything all togheter

So Q-N3 is ruled (b) (7.5). When a house is made whose data is
nested in what other houses see, each of their running jails gets
the new views mounted into it, and its block is written again with
them; no jail is restarted for it. Q-S1 is ruled (a), with the
proposal's sees named requires: a container gives its foundation's
datasets' properties in root, its own data in data, and the data it
borrows in requires, `requires { nginx = [ "www" ]; }`, with
`requires = [ "db" ]` still a container required for none of its
data. Own data nested in a borrowed dataset is placed with `in =
"nginx:www"`. All of it is built together with Q-N2's (c1), in one
pass and one box run, before M5 closes.

Three things in the proposal were found wrong as it was built, and
are settled here:

1. Blocks of one kind in shared files are built already. A file of
   the default may hold a foundation, container and system block
   (docs/configuration.md 6), so the proposal's sections need
   nothing new. On the same day a commit had taken one such block
   out of commands-external's example as if it were refused (2eab64e);
   it is put back.
2. `shtetl show RECIPE --on F` is left to future work. It needs the
   foundation's version mounted where the daemon can read it, and
   neither the run's copy nor the lake keeps one mounted.
3. A container's properties on its foundation's datasets were
   documented (docs/configuration.md 4) but never built in this
   history: a house's clones took none of them, nor the foundation's
   own. Each version a house makes now takes the merged recipe's root
   properties, the foundation's and the house's, as the root key
   says.

Q-S1 (0cad762), Q-N3 (b) (ce6ba15) and Q-N2 (c1) (adfecef) were built
on 2026-12-23 and passed together on the box at 215b4f2:
tests/box/results/20261224T021206Z.log, 146 ok and 0 failed, and
build-20261224T021341Z.log, 166 ok and 0 failed. m5-own-line, m5-nest
and m5-syntax were closed then, and M5 with them.

### 2026-12-23 (m7: no clock actor; the beam's lag)

Asked how a foundation recipe should say when shtetl rolls it on its
own (m7-clock: an interval, a day and time, or cron syntax), and what
status should say of the beam's lag (m7-status: the streams left and
the next retry, the versions one space lacks, or nothing more), the
author answered with two questions:

    can you not parse cron syntax with a library? or even just
    offload the work onto cron proper by reading the config and
    making a cron entry?

    why would there be "3 streams left"? can't you always converge in
    one step by doing a several snapshot send at once?

Told that FreeBSD installs no cron parser (usr.sbin/cron/lib is an
internal library), that a cron file shtetl wrote from the recipes
would be a derived file to keep in step with zconfig, as main's
/usr/local/etc/cron.d/shtetl was, and that a person's own crontab line
running `shtetl roll F --scheduled` needs nothing of shtetl but that
flag; and that a convergence is many streams because a stream carries
one dataset (zfs send -I too), zfs send -R makes the other side an
exact copy where the lake and the run differ by design, and a cut
stream resumes one dataset's stream at a time, the author answered:

    yeah let's not build a clock actor into shtetl. it's a little sad
    that we will then have a file OUTSIDE shtetl that we need to
    maintain, but we'll come back to this later. ok let's use number
    of versions left.

So shtetl has no clock (2 rule 4, 9). A foundation's schedule is a
line the person writes in the host's crontab, `shtetl roll F
--scheduled`: the roll a person asks, except that a stalled
foundation refuses it, since only the person's roll lifts a stall
(7.4), and that it names a foundation, a house rolling when its
foundation's version arrives. m7-clock builds that flag and its docs.
That the schedule lives outside shtetl is future work
(sprints/future-work.md). While the beam converges, status counts the
versions it has left to copy, each top's snapshot a stream of the pass
still brings; after a convergence that failed, it says when the beam
tries again (m7-status).

### 2026-12-23 (Q-Y1 to Q-Y3: systems; the notifier's plug-in)

Asked, as M6 began, whether a system rolls by itself when its
foundation's new version reaches the run, as a container does, or
only when the person asks (Q-Y1); whether a system's create ends by
rebooting the machine into it or by leaving that to the person
(Q-Y2); whether a run may hold more than one system, since bootfs
names one root (Q-Y3); and what a notifier's plug-in is (m7-notifier),
the author chose, of the options given:

    Only when asked (Recommended): a new foundation version only
    queues for the system, and status shows it waiting. The machine
    reboots only when you, or a crontab line you wrote, run shtetl
    roll for it.

    Allow several: several systems may live on the run, but only the
    one bootfs names is active.

    Program named in shtetl.conf (Recommended): shtetl.conf's notify
    key names a program, which may live in zconfig itself. At each
    stall shtetl runs it with one line on its standard input.

and answered Q-Y2:

    creation and activation are not the same thing to a system. you
    can create systems and you can activate systems. running the
    activate word starts the dual reboot process, if this is possible

So a system is made and rolled as a container is, and what differs is
only whether the host runs it. `shtetl create S --on F` makes a
version of S and leaves bootfs alone. `shtetl activate S` is the dual
reboot: the system the host runs stopped into outer space, bootfs set
there to S's active version, and a real reboot into it. A system's
active version is its newest complete one, as a container's is (7.1);
which system the host boots is the one bootfs names, and several may
live on a run, one of them booted. A system the host does not run has
nothing running, so it has no stop, swap or start: its versions are
mounted at their own path only while an act makes or reads them. The
system the host runs is stopped into outer space for a roll or a
restore, bootfs is its swap and a real reboot its start (7.3,
m6-outer-space). The queue never takes a system (7.2): what waits for
it is shown in status, and the person's roll, by hand or from cron,
takes it. The notifier is m7-notifier's: shtetl.conf's notify names a
program, run at each stall with one line on its standard input.

PROPOSAL (m6-boot-envs, the implementer's): a system version's root
keeps a real mountpoint, `/` and its own dataset name, which it
inherits from run/systems, set so in the skeleton, rather than `/` as
P3 probed. rc.d/zfsbe mounts each child of the booted environment
whose mountpoint is the environment's name and a path below it at
that path below `/` (libexec/rc/rc.d/zfsbe, mount_subordinate), so
such a version boots as P3's did, and shtetl mounts it at its own path
wherever the host is, in outer space too, where zfs_rebase reads every
side at its mountpoint (section 12). The VM run, m6-vm, is its
evidence.

### 2026-12-24 (Q-Y4: a system's own shtetl; m6-vm's machine)

Asked how shtetl gets into a system's version (Q-Y4), since a machine
that boots a version without shtetl has nothing to roll it or to roll
it back, and which machine m6-vm reboots, the author answered first:

    is there any state that the existing system that the newly
    create systems need to inherit beyond pkg install shtetl (any
    maybe sysrc shtetl=YES)? I think mostly the behavior should be in
    a shtetl.conf special config flag, but need to work through it...

    I can make a new vm if you give me a configurator script that
    matches the vm characteristics you want.

and then, given the machine's state that FreeBSD keeps inside a boot
environment (rc.conf, the users, sshd's keys, fstab, the hostid, the
loader's console, the crontab) and a shtetl.conf list of paths that a
system's create would copy from the machine into it:

    I think each system just has to install shtetl on its own tbh.
    Systems can also be used as bases to vms within shtetl (eg they
    can be treated like containers and stood up as jails)

So a system is its recipe's alone, and shtetl copies nothing of the
machine into one. Its recipe installs shtetl, turns it on and gives
the machine what it needs, as it would any software and setting: a
`commands-external` piece, run on the host with the version's path in
`$SHTETL_ROOT` (docs/configuration.md 4), can install shtetl from a
checkout into it today, `make install DESTDIR=$SHTETL_ROOT`, and
`sysrc -f $SHTETL_ROOT/etc/rc.conf shtetl_enable=YES`. A system that
carried one machine's identity could not be the base of a VM or a
jail, which the author means systems also to be (sprints/future-work.md,
2026-12-24). m6-vm's machine is a VM of its own, shtetl-sys, which the
author makes on the box with tests/box/sysvm.sh (m6-vm).

### 2026-12-24 (Q-O1 to Q-O3: outer space)

Asked, as m6-outer-space began, what the machine does when shtetl
cannot start in outer space (Q-O1), whether shtetl refuses a person's
commands there (Q-O2), and whether an activation saves the system the
host ran (Q-O3), the author answered:

    stay in outer space for a user defined period, then reboot, or
    stay in outer space if the user gives user input. Eg is this
    something the user could take over and do diagnosis in or is it
    a non-interactive rebooting shell? Set a shtetl.conf variable, 0
    is no pause, reboot with syslog right away, -1 is stay in
    outerspace forever, and 3600 is 1 hour

    I see no reason to ban running commands like usual. In fact, if
    someone booted into outerspace and then kept their system there
    and ran off it, presumably they could go unplug zboot .... lol

    since a system writes new data until its very last second before
    shutdown, yes, we should take a save of R in outerspace (when it
    is finally at rest). This way everything is shelved and backed up
    on zlake.

Outer space is the system's own root booted from memory: rc runs as
at any boot, so the console's login, the network and sshd are up with
that system's settings and users, and the disk pool is imported. A
person can take it over and look into what went wrong. So: where
shtetl cannot start there, it says why to syslog and waits
shtetl.conf's `outer.wait` seconds, then reboots with bootfs as it
was; 0 reboots at once, -1 never. A person who stops shtetl there
(`service shtetl onestop`) while it waits keeps outer space, the
reboot being shtetl's (PROPOSAL). Where shtetl.conf cannot be read,
the built-in wait is 3600 (PROPOSAL). A person's commands in outer
space are answered as at any time. `shtetl activate S` saves, in
outer space, the system whose version the host ran, the save beamed
to the lake as any save is. An act that ends in outer space, done or
stalled, reboots at once, as ruled 2026-10-15.

Asked then whether every save of the system the host runs goes
through outer space (Q-O4), since the author asked "all system saves
are done from outerspace, right? even in the case of an update to a
system while keeping using that system?", and told that `shtetl save
S` snapshots the running system at once, atomically, as a container's
save does its running jail, the author chose:

    Only the run-ending saves (Recommended): a roll's final save and
    activation's save are taken at rest in outer space, because the
    system stops using that version there anyway. shtetl save S stays
    a quick live snapshot while you keep working, with no reboot.

Asked then how the copy's snapshot is kept from the beam (Q-O5),
since the beam sends every snapshot of a house version and a
snapshot destroyed on the run after it reached the lake would leave
every later send of that version refused, the author chose an
ordinary save, and then, told that the save in outer space is the
roll's real end point and that the replay takes every snapshot of the
active version:

    could we kill the kind outer snapshot after outerspace takes a
    successful next snapshot?

    ok let's build it this way. the key should be shtetl:kind
    outerspace

So the copy is made of a snapshot of the tree at `/` alone, taken as
every shtetl snapshot is, `<date>-outerspace`, with `shtetl:kind
outerspace`. The replay leaves that kind out, so the rebase ends at
the save taken at rest in outer space, and roll.depth counts saves
only. The prune, at the end of a convergence, destroys an outerspace
snapshot in both spaces, the lake's copy first, once the snapshot
after it on its version has arrived on the lake: no receive of it can
stand there then. On a root no house owns, which the beam never sees,
the entry destroys it once the copy is made or has failed.

### 2026-12-25 (SY16; a refusal before the start in outer space)

Asked, once m6-vm had passed, about two findings M6 left. The first
was SY16 (issue-docs/m6-boot-envs.md, finding 2): once a system is
activated, the loader's menu lists its versions, and a person may boot
an older one by hand; shtetl then takes S for a system the host does
not run, and `shtetl roll S` would make a new version from the active
one while the host runs the older one. Offered to leave it, to refuse
S's roll and restore while the host runs another of S's versions, or
to act from the version booted, the author chose the refusal:

    Refuse a roll or restore of S while the host runs another of S's
    versions. This is what I recommend, because it is one short
    refusal and needs nothing new. (I agree with this)

So both are refused, `S: the host runs V`, before anything is done,
a stall or a freeze among what is left as it was (m6-booted-older).

The second was m6-outer-space's finding 1: where the daemon's lock
and socket, or ZFS, cannot be had in outer space, main returned before
sh_daemon_run, so outer.wait was never waited and the machine stayed
in outer space until a person rebooted it. Told that the fix is the
daemon reading outer.wait earlier, the author answered:

    I mean sure, seems like a good fix. There's still the case the
    daemon fails to start in outer space at all, but whatever. Cest la
    vie

So the daemon opens ZFS first, where outer space's record is read,
and a refusal of its lock or socket that leaves the lock its own
waits outer.wait and reboots as a refused start does. "already
running" is the lock another daemon's, and that daemon's to keep, so
it waits for nothing (m6-outer-wait). Where ZFS cannot be opened, or
the daemon never runs, nothing waits, as the author allowed.

Asked as well whether to keep the generators of the roadmap and
recipe pages in tools/pages, the author answered:

    I don't think we need to retain these right now... We'll make a
    more permanent recipe walkthrough later
