# m5-own-line: a house's own data on one line of snapshots

## What was built

Q-R4 as ruled on 2026-12-22 (plan 18): "we just roll back www-U to
www-T from the existing lineage @T->@U. Simple rollbacks." A house's
own data now lives outside every version, keeps one line of
snapshots for the life of the house, and goes back along that line
when the house is reverted. tests/MATRIX.md family Y (Y1 to Y24) and
row S13 were written first (a3e11e5), with rows of families B, P, H,
W, E and O edited and P4 and O22 retired. It was built on the mac, and
the box passed its cells on 2026-12-23 (m5-box).

1. The skeleton (spaces.c). The run gains `data`, mountpoint /data
   and canmount off, and the lake gains `data`, mountpoint none and
   readonly on (S13, Y1).
2. The create (house.c make_datasets). It makes data/H first, a
   placeholder with canmount off and shtetl:house H, so that every
   house has its place even with no dataset of its own (Y3). Each
   dataset the recipe gives and the version lacks is made below
   data/H at its path, with the recipe's properties and canmount
   noauto, and mounted on the host at /data/H/PATH. A path whose
   parents the recipe does not give gets placeholders, canmount off
   (Y4). The datasets step now queues the rest of the create, since
   the commands need the views that it computes. A create that fails,
   or one cut short and found at the next start with no complete
   version, destroys data/H with the version (make_end; the start's
   cleanup in sh_houses_start, Y7).
3. The views (jail.h struct sh_view, commands.c sh_commands_views,
   house.c own_views). Each own dataset that is not a placeholder is a
   view: its host mountpoint seen at its path below the jail's root.
   The commands' chroot mounts them with mount -t nullfs after devfs,
   each directory made first by sh_shaken_mkdir beneath the head and
   never through a link, and unmounts them, deepest first, before
   devfs goes (Y5). The create's views are read-write. A roll's
   gained commands and its derivations get the same views read-only,
   so that a command that writes to the own data fails loudly instead
   of writing into a directory that the jail will never see (Y9, Y10).
4. sh_shaken_mkdir (shake.c, I16): a directory below a tree, made
   0755 with those on the way, never through a link at any step, and
   refused as "PATH: a link". jail(8) also refuses a mount path with a
   link in it, so the block's mount lines are safe twice over.
5. The jail's block (jail.c sh_jail_write, house.c start_block). The
   start mounts each own dataset on the host where it is not mounted,
   makes its directory in the active version's tree, and writes a
   line `mount += "SRC ROOT/PATH nullfs rw 0 0";` for each after the
   jailconf's lines, in the tree's order, parents first (Y11). A link
   where a view's directory goes fails the start, "house H: block:
   PATH: a link", and the jail is not started (Y12).
6. The snapshots (house.c take, take_active). A create's snapshot, a
   save, a pkg upgrade's snapshot, a roll's final save and a restore's
   final save each take the active version's tree and data/H's tree
   in one lzc_snapshot. Each snapshot carries shtetl:kind and
   shtetl:on, the guid of the active version's origin (Y6, Y8). A
   roll's or a restore's update snapshot takes the new version alone.
7. The roll. roll_own and its step are gone, so nothing of the own
   data is cloned (plan 7.2 step 6).
8. The start's trim (trim.c sh_trim, sh_line_read, sh_line_later;
   house.c start_trim, the first step of every start). Each dataset of
   data/H goes back to the newest snapshot before the first one past
   the line, where a snapshot past it follows one on it. The target's
   guid is first written in the dataset's shtetl:trim; every newer
   snapshot is destroyed, newest first; the dataset is rolled back to
   the target; and the marker is let go (Y13, Y17). A start that finds
   nothing past the line does nothing, so a jail that ran on through a
   restart of the daemon keeps what it wrote; a tag of a guid the
   run's copy does not hold, and no tag at all, count as on the line
   (Y14). A start that finds the marker goes to the snapshot it names
   and rolls back even with nothing newer left (Y15). A refusal fails
   the start once, "house H: trim: why", and the next start trims
   again (Y16).
9. tree_unmount (house.c release). Before ZFS unmounts a version, every
   devfs and nullfs mount below its mountpoint is released, the deepest
   first, by the system's call, so that a failure part way through the
   commands' views leaves nothing that ZFS will not unmount (Y23).
10. The beam (beam.c). A fourth root, run/data to lake/data, owned by
    the run; data/H is sent once its top holds a create snapshot, as a
    version is, and its copies' shtetl:* properties, the snapshots'
    included, are made the owner's (Y18). A new hook, be_line, runs at
    the start of each convergence, before its first look; the daemon
    wires it to sh_prune_line (Y19). Its refusal is said as the
    prune's is, "beam: prune: why" (Y22).
11. The prune (prune.c). The houses' lines moved out of the keeps into
    sh_prune_line, at the start of each convergence: first the lake's
    copies of own data are trimmed (lake_data), then the versions past
    each house's line go as before (O21, O23). The keeps stay at the
    end, take nothing of the own data, and promote nothing, since no
    filesystem is now a clone of a house version's snapshot (Y21).
12. docs/configuration.md says where a container's own datasets live,
    how its jail sees them, and why a roll's commands see them
    read-only.

## Decisions beyond the ruling

- The lake's copies are trimmed by their owner, not by shtetl:on (plan
  8.2 as built, PROPOSAL). Each dataset of a lake copy goes back to the
  newest snapshot that its owner on the run still holds. The plan
  first said that the lake would judge its snapshots by shtetl:on as
  the run does. That has a hole: the beam copies a snapshot's
  properties in a later look, from its owner, so a snapshot that the
  beam sent before the run's trim destroyed it never gets its tag, and
  the lake would keep it for ever. Every later incremental onto that
  copy would then be refused. The run's own data loses snapshots only
  to the start's trim, so the snapshots that the owner no longer holds
  are exactly the ones a restore went back from (Y19).
- The lake's trim rolls the copy back after its destroys. The beam's
  receives are not forced (lzc_receive_with_cmdprops with force off),
  and a copy whose contents changed since its newest snapshot refuses
  an incremental. Destroying the newest snapshot leaves its contents
  in the copy until a rollback. The plan said only "destroys".
- The lake's trim uses the same shtetl:trim marker as the run's, and
  the line runs before the look, so a crash between the destroys and
  the rollback is finished by the next convergence. One case is left:
  if that rollback is refused too, the look then removes the marker,
  because it makes a copy's shtetl:* properties match its owner's.
  This was asked as Q-L1, with (a) accepting the case as the
  recommendation, and it is built as (a). Q-L1 was ruled (a) on
  2026-12-23 (plan 18), and docs/configuration.md now says the case.
- The trim is its own module, src/core/trim.c, with the judgment as a
  callback, so that the start and the lake's line share one rule for
  the marker, the destroys and the rollback.
- Every house gets data/H, a placeholder, even with no own dataset, so
  that every snapshot takes the same two trees and the start, the
  beam and the prune need no branch for a house without own data.
- A house made before this change has no data/H, so its saves and its
  start fail, since the tree they take is not there. Such a house is
  to be made again (plan 7.1, PROPOSAL); nothing but the box runs one
  yet.
- Two acts of one house in the same second now collide on data/H's
  snapshot names even across versions, since data/H spans versions
  (a roll's final save and a restore's final save, for example).
  Same-second names were ruled out of scope (tests/rbfake.h), and the
  tests space such acts a second apart (check_hroll rolled() and Q4).
  On the box, a roll takes far longer than a second.

## Findings, not built

- A recipe that gave "www/x" before "www" made www a placeholder,
  since the datasets step walked the recipe in its own order and made
  a parent it met first as a placeholder. www's properties were then
  lost, and with the new views www itself was not seen by the jail.
  Ruled on 2026-12-23 (plan 18) and built then: make_datasets first
  checks every dataset the house requires (required, the check that
  house_views makes, now cands_want), and then makes its own datasets
  in path order, as roll_mount does for a foundation. Y25 and NS1 in
  check_house cover it, and each fails when its half is broken.
- A foundation that later gains a dataset at a path where the house
  has own data: the jail's view of the own data covers the
  foundation's dataset at that path. Nothing breaks, and the house's
  data is what the jail sees, but the foundation's dataset there is
  hidden. Not built.

## Verification

- Matrix first (a3e11e5): family Y, S13, and the edited rows.
- make check (21 programs, doccheck 38 commands and 16 examples), make
  gate (cstyle on 91 files), and tools/xcheck-freebsd.sh (every
  source, trim.c and house.c's getmntinfo included) before the commit.
- check_spaces S13 and Y1; check_shake I16; check_jail Y11's block.
- check_house: Y2 (data/web a placeholder, www below it with lz4 and
  noauto, mounted on the host, nothing of it in the version), Y5 (the
  nullfs mount after devfs and the umount before it), Y6 (the create
  snapshot on both trees, shtetl:on the origin's guid), Y11 (the
  block's view line and its directory), H12 with the own data mounted
  again at the start, Y12 (a link refused, no jail), Y7 (a cut
  create's data destroyed at the start; data/web gone after a failed
  pkg, a refused snapshot and a jail that does not start), Y8 (a save
  and a pkg upgrade take data/web), Y3 (bare's placeholder taken, no
  view), Y4 (app's var/db/x below placeholders, its view in var).
- check_hroll: Y9 (nothing cloned; the line is the create's and the
  final save's, both on V, with no update; the gained command saw
  www and srv/db read-only); W13 and Y14 (a restart asks no rollback:
  a failure armed for one is still armed afterwards); Y14 (an unknown
  guid and no tag kept); Y15 (the marker by hand: newer snapshots
  destroyed, rolled back, let go); Y17 and Y13 (a restore's own final
  save trimmed by its start, back to OLD's final save, the marker let
  go, for a run-held and a lake-only restore); Y21 (the prune after the
  restore keeps the line as the trim left it); Y16 and Y15 (the
  restore's trim refused at data/web's rollback after its destroy:
  said once, no jail, the marker left; the next start finishes it).
  O13's freeze is now the second set of the job, since a version from
  the lake has one placeholder, usr, and no srv.
- check_prune: every fixture without own data in its versions; O6,
  O21 and O23 with the line run first; Y19 (the lake's d3 and d2 gone,
  d1 kept, the run's own data untouched by the prune); Y19 (a snapshot
  past what the run holds goes untagged; one the run holds stays
  untagged); Y21 (the keeps take nothing of the own data); Y22 and Y15
  (the lake's rollback refused after its destroy: said, the marker
  left on the copy, finished by the next line).
- check_beam: Y18 (no stream before the create snapshot, then full
  streams parent first, shtetl:house, shtetl:on and shtetl:kind made
  the owner's, arrived once, a save after it an incremental); Y19 (the
  line told once per convergence, before any stream); Y20 (after a
  revert, the line trims the lake's copy and the next save goes onto
  it as an incremental, nothing said); Y22 (the line's refusal said as
  "beam failing prune: ...", the next convergence finishing it).
- check_daemon: the fixtures gain data/web, data/db and data/app; D1
  and Q13 pass as before.

## Gotchas for the next issues

- sh_zfs_user on a snapshot inherits from its filesystem, and a
  marker set on data/H is inherited by data/H/www as a user property.
  The trim reads shtetl:trim with sh_zfs_props, which reads only the
  dataset's own properties, for that reason.
- zfake_fail stays armed until a call consumes it. A test that arms a
  failure to prove a call is not made should consume it afterwards,
  as check_hroll's Y14 does with a rollback by hand.
- The commands' views are steps that sh_commands_steps adds after the
  devfs mount and before its umount; the derivation chroots in a roll
  add their own around the first derivation, with hr_cm.cm_head set
  before.
- The beam's look makes a copy's shtetl:* match its owner's, removing
  what the owner lacks. Anything shtetl writes on a lake copy alone is
  gone at the next look.

## Owed

- The box was owed Y10, Y23, Y24 and O30, and all of them passed on
  2026-12-23 (m5-box, 3620f86, 160 ok and 0 failed). The lake's trim
  at the convergence after the revert was clean on real ZFS.
- Q-L1 was ruled (a) on 2026-12-23 (plan 18).
- m5-nest, requires and nested views (plan 7.5), has been built since
  (1ce16e3). Q-N1 was ruled (a) on 2026-12-23, and Q-N2 and Q-N3 were
  put to the author again then. Both were ruled that day and built,
  with m5-syntax, which names a house's own data data/H/K in ZFS.
- Nothing is owed now. The box ran again on 2026-12-23 at 215b4f2
  with the new syntax (tests/box/results/build-20261224T021341Z.log,
  "== 166 ok, 0 failed"), and Y10, Y23, Y24 and O30 passed there
  again.

## Commits

The matrix (a3e11e5), and this issue's code, tests, docs, plan and
tracker in one commit after it (1ecf0b3).
roll_derive's comment still said the own datasets were cloned before
the derivations ran; it was corrected on 2026-12-23 in a commit of its
own. The dataset order, as ruled on 2026-12-23, in a commit of its
own after the ruling's.
