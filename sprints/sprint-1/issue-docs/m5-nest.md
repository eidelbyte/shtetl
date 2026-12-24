# m5-nest: data one container shares with another

## What was built

Plan 7.5, the ruling of 2026-12-22 (plan 18, Q-R4) in outline, with
its details PROPOSAL and Q-N1 to Q-N3 built as their recommendations
until they are ruled. The author's example is nginx, which gives
www, and apache, which requires nginx's www and gives its own
www/apache. tests/MATRIX.md family NS (NS1 to NS16) and row CK25
were written first (615ab45); CC53 was added when the merge was
tested. It was built on the mac, and the box passed NS15 on
2026-12-23 (m5-box).

1. The language (schema.c). An entry of requires may now be an
   object as well as true. Its one field, datasets, is a list of
   dataset paths, each checked as a datasets key is (CK25). The list
   form, `requires = [ "nginx" ]`, keeps its meaning, a container and
   none of its data. Across layers, the list form over an entry with
   datasets keeps the datasets, and datasets given in two files is
   refused as "already defined", as every field but a dataset's
   property is (CC53). shtetl show writes the list inside the entry,
   and house.conf reads it back.
2. The views (house.c house_views, which replaces own_views). A
   jail's views are now computed from every house's data below
   <run>/data. They are the house's own datasets, read-write at a
   start and read-only in a roll; each dataset that its requires asks
   for, read-only; and every dataset nested in one it sees,
   read-only. A dataset is nested in a seen one when its path lies
   below the seen one's path and it is either of the same house or
   tagged shtetl:in with that house's name. The rule repeats until
   nothing more is added, so a chain of nestings is followed. Each
   source is mounted on the host where it is not, whosever it is, so
   the houses can start in any order (NS7). The views are sorted by
   path, which puts each view before any inside it. Two views at one
   path are refused, "PATH: seen from two datasets" (NS3). A required
   dataset that the other house does not have on the run, or has only
   as a placeholder, is refused, "requires.O: D: no such dataset"
   (NS1).
3. The tag (house.c make_datasets, nested_in). An own dataset whose
   path lies below a dataset that its house requires gets shtetl:in,
   the name of the house whose dataset holds it nearest (NS2). That
   lets nginx's start find apache's dataset among the run's data
   without reading apache's recipe. The shtetl:house that each
   dataset reports is the one inherited from data/H.
4. The directories (jail.c sh_views_dirs). Each view's directory is
   made, never through a link, inside the source of the nearest view
   before it that holds its path, or beneath the root where none does
   (NS4). For apache that is /data/nginx/www/apache, inside nginx's
   www on the host. The commands' chroot (cm_dirs) and the jail's
   block (start_block) both use it, so the create's commands see
   nginx's www read-only with their own dataset read-write inside it
   (NS8). commands.c no longer needs shake.h, and jail.c now does.
5. The restarts (Q-N3, house.c owe_restarts and house_restart),
   replaced on 2026-12-23 by the views job of Q-N3 (b), below. When
   a create ends well, every other house whose views now include one
   of the new house's datasets is owed a restart. sh_house_next takes
   the restart first, before any roll and whether the house is
   stalled or not: the jail is stopped, the block is written again,
   and the jail is started, by a job of the house's own, with
   "# restart" in its log (NS10, NS5). A house that sees none of the
   new datasets is not restarted (NS6). A house being made is skipped,
   since its own start computes its views.
6. The holds (Q-N2, house.c holds, restored, let_go), replaced on
   2026-12-23 by the check of Q-N2 (c1), below. A revert's ask
   now takes the list of houses. Every other house whose recipe asks
   for one of the reverted house's datasets is held. A house being
   made counts by the recipe its ask resolved, which sh_house_create
   now keeps (hm_check), and any other house by its active
   house.conf. A held house shows "house K held H" and refuses what a
   busy house refuses, "K: held"; the queue takes nothing for it
   (NS11). The ask is refused while one of those houses is busy, "H:
   K is upgrading", and nothing is held or asked of the beam then
   (NS12). The revert's job stops each held jail just before its own.
   When the revert ends, however it ends, each held house starts
   again by a job of its own, which stops its jail first where it
   runs (NS13). A create that requires the data of a house being
   reverted is refused at its ask, "requires.O: O is restoring"
   (NS16), which closes the window between that ask and its views. A
   revert of the nested house holds no one, since a view survives the
   rollback of its own source (P7.5, NS14). When the daemon stops a
   revert, its held houses are let go and their jails are left as
   they are.

## Q-N3 (b), built 2026-12-23

The author ruled Q-N3 (b) on 2026-12-23 (plan 18): a nested create
mounts its views into the running jails that see them, and restarts
none. The cells NS22 to NS26 were written first (d784590), and NS10
was retired.

- owe_views replaces owe_restarts. When a create ends well, every
  other house whose views include one of the new house's datasets is
  owed the new house's name, in h_owed, a list that replaces the flag
  h_restart. A house being made and a house that failed at the
  daemon's start are skipped, as before, since their own starts
  compute their views (NS24).
- sh_house_next takes what a house is owed first, whether it is
  stalled or not, as it took the restart. house_mounts begins a job
  of the house's own, with "# views" in its log, and the job's one
  call, views_mount, computes the house's views again. For each view
  of a house that it is owed, views_mount looks for ROOT/PATH in the
  mount table (getmntinfo), and where it is not there it adds a
  mount step (jail.c sh_jail_mount). That step runs `jls -j NAME ||
  exit 0; exec mount -t nullfs -o ro SRC DST`, so nothing is mounted
  when the jail is not running (NS24). Then a step writes the block
  again with every view (start_block), after the mounts, since jail
  -r stops at a `mount +=` entry that is not a mount point (NS22). A
  view that a start has mounted since the create is found in the
  mount table and is not mounted again (NS23, on the box only, since
  the mac's fakes mount nothing). A refused mount fails the job,
  "house H: mount: exited 1", and the block is not written (NS25).
  While the job runs, status shows the house as starting, as the
  restart did.
- house_restart remains for the houses that a revert holds.
- tests/bin/mount fails when FAKE_FAIL is mount, as the other fakes
  do. check_house's nginx now has a package, so that its upgrade
  keeps it busy while the test asks it to take its views (NS23).

## Q-N2 (c1), built 2026-12-23

The author ruled Q-N2 (c1) on 2026-12-23 (plan 18): a revert that
would strand a nested view is refused while the jails with that view
run, unless the restore is asked to stop them. The cells NS27 to NS35
were written first (d784590), and NS11, NS12, NS13 and NS15 were
retired.

- The ask holds no one any more, and holds() is gone. A restore
  keeps the house list (rs_list, rs_n) and its flag (rs_stop) for its
  job. sh_house_restore takes the flag, and the daemon's
  act_restore takes `restore CONTAINER VERSION [--stop-nested]`,
  refusing any other third word with the usage (NS33).
- restored() now adds a single step, the call "nested"
  (restore_nested), which adds the rest of the revert's steps
  (restore_steps) once it knows whom to hold, since the steps that a
  call adds go at the end of the job and the held houses' stops must
  come before the house's own.
- The check reads the restored version's line, and for each dataset
  of the house's own data it asks the trim where it would go
  (sh_trim_to, factored out of sh_trim in trim.c, so that both use
  one rule). For each dataset of another house whose nearest
  enclosing dataset (enclosing) is that one, strands() looks for its
  directory in the snapshot, under the mounted dataset's
  .zfs/snapshot, with lstat. A missing directory marks it stranded,
  and any other lstat error fails the check.
- seen() was split out of house_views, so that the check can ask what
  each house's jail sees without mounting anything. A house being
  made is asked by the recipe its ask resolved, any other by its
  active house.conf, and a failed house is not asked (NS35).
- A counted house that is not active fails the check, "nested: K is
  rolling" (NS30). Without the flag, the counted houses and the
  stranded path each sees are named in one line, "nested: app sees
  www/app, which the version predates: restore with --stop-nested"
  (NS28, NS32), and the revert is undone as any failure before the
  update snapshot is. With the flag they are held from the check
  (NS29), and they are let go and restarted however the revert ends
  (NS31). When the beam refuses, the check never runs, so no one is
  held or restarted.

## Changes from the plan

- The plan said the cascade would refuse a required dataset that the
  other recipe does not give. As built, the check reads the run's
  datasets when the views are computed, at the create and at every
  start, because the run is authoritative and the other house may
  have been made from an older recipe. cascade.c is not changed.
  Plan 7.5 now says so.
- The plan said each held house stops its jail in a job of its own
  and the revert waits for them. As built, the revert's own job stops
  their jails as steps, so that no job waits on another, and each
  held house starts again in a job of its own. Plan 7.5 now says so.
- The views are sorted by path instead of the tree's order. Y9's
  check of a roll's views in check_hroll was changed to the new
  order (srv/db before www).
- sh_house_roll's comment in house.h still said that a roll clones
  the own datasets from the final save, which m5-own-line removed.
  The comment was fixed here. house.h's opening comment now names
  the own data and the sharing.
- check_house's env had no he_lake, which the queue's roll check
  reads. The daemon always sets it, so the test now does too.

## Findings, not built

1. A house that is rolling when another is reverted is counted only
   if its active house.conf sees a stranded dataset, and then the
   check refuses the revert. If only the roll's new recipe would see
   it, the house is not counted, and its start could compute its
   views while the revert's trim runs. This is a narrow window. A fix
   would check the roll's recipe as well, and I have not added that
   branch without asking.
2. A crash during a revert leaves the trim to the daemon's next
   start, which starts every house at once. A house that nests in
   the reverted one may then start before the trim and be stranded
   as in P7.7. Plan 7.5 already says this, and the startup tree is
   to order those starts (future work).
3. If the outer dataset had readonly=on, such as a recipe's
   `www { readonly = true; }`, the nested house's start could not
   make its directory inside it, and that start failed. Ruled on
   2026-12-23 (plan 18) and built then: shtetl decides who writes, so
   `readonly` is refused among a dataset's properties, as mountpoint
   and canmount are (sh_syn_prop, CK13). The docs' and the tests'
   sample property is now `exec = false`.
4. A held house is restarted even when its jail was never stopped,
   for example after a failure between the check and its stop step.
   That costs a few seconds of downtime. I kept one rule rather than
   a branch on whether the stop step ran. Since Q-N2 (c1), a beam that
   refuses the revert holds no one, because the check runs after it.
8. A counted house is one that is active, whether or not its jail is
   running. One whose jail was stopped by hand is counted, and the
   flag is needed for it too. Telling them apart would need jls in the
   check, and the ruling speaks of the jails that run, so this is
   conservative.
5. A house owed views whose own act writes its block anyway, such as
   a roll's start, still runs the views job once more when it is next
   idle. The job finds the views in the mount table, mounts nothing,
   and writes the same block again. This is harmless.
6. Every start now reads the tree of every house's data, so the cost
   of a start grows with the number of houses. With a handful of
   houses it is nothing.
7. Once, while I was testing a mutation, check_house failed at its
   H6 check of the fake pkg's log. That check predates this issue. It
   did not fail again in 30 runs of the real code, so I have left it.

## Tests

- check_schema test_requires_patches: CK25.
- check_cascade test_requires: CC53.
- check_jail: NS4's directories in a view's source, a sibling path
  that is not nested, and a link refused.
- check_house test_nest: NS1 (three ways), NS2, NS3, NS4, NS5, NS6,
  NS7, NS8 and NS10, with the daemon's ask on idle. Since Q-N3 (b),
  NS22 to NS25 replace NS10.
- check_hroll test_hold: NS9 (a roll of the nested house), NS11,
  NS12, NS13 (the beam's refusal, a failed final save, a failed trim
  after the update snapshot), NS14 and NS16. Since Q-N2 (c1), NS27
  (nothing past the line, and a trim back to a snapshot with the
  directory), NS28, NS29 (php held too, lone not), NS30, NS31 (the
  beam's refusal, a failed final save, a failed trim), NS32 (a chain
  of three), NS35, NS14 and NS16, on a new fixture, stranded(), in
  which web is saved on V2 after app's directory exists. beside()
  makes any house on V or V2, since g's opt has no snapshot at V.
- check_daemon: NS33.
- A check that never marks a dataset stranded fails NS32, and one
  that counts failed houses fails NS35.
- I checked that the tests can fail by breaking the code four times.
  Nested views made read-write fail NS5, a dataset made without
  shtetl:in fails NS2, a revert that holds no one fails NS11, and
  held houses let go without a restart fail NS13.

## Verification

make check passes all 21 programs, with doccheck at "39 commands, 17
examples". make gate is clean on 91 files, and
tools/xcheck-freebsd.sh passes every source. On the box (m5-box,
3620f86, 160 ok and 0 failed on 2026-12-23), s2php requires s2app's www
and nests www/php in it. NS2, NS4, NS5 and NS10 pass there, and so does
NS15: s2app's revert to a snapshot without the php directory held
s2php, and s2php's restart by its own job brought the directory and
both views back. On 2026-12-23 Q-N1 was ruled (a), as built (plan
18), and Q-N2 and Q-N3 were put to the author again, with new
recommendations (open-questions.md). Later that day Q-N2 was ruled
(c1) and Q-N3 (b), and both were built, with m5-syntax.

For (b) and (c1), make check passed all 21 programs, with doccheck at
"40 commands, 17 examples", make gate was clean, and
tools/xcheck-freebsd.sh passed every source. The box ran on
shtetl-dev on 2026-12-23 at 215b4f2.
tests/box/results/20261224T021206Z.log, the unit tests on FreeBSD and
families Z and A, ends "== 146 ok, 0 failed", and
tests/box/results/build-20261224T021341Z.log ends "== 166 ok, 0
failed". NS26 passes there. s2php was made while s2app ran, and s2app
was given the view by a job of its own, "# views" in its log once,
with its jid unchanged. Its block names the view, and a stop and a
start of it by hand left nothing mounted in its root and brought the
view back. NS34 passes too. s2app's revert to Q19's save, which has
no php directory, was refused without --stop-nested, with the one line
"house s2app: nested: s2php sees www/php, which the version predates:
restore with --stop-nested" in syslog, and both jails stayed up with
s2php's jid unchanged. Asked again with the flag, s2php was held,
stopped and started again by its own job, and both views and the php
directory were there after. NS4, NS5 and NS17 pass, and the revert's
O16, O19, O30 and Y24 cells pass as before.

## Commits

The matrix (615ab45), and this issue's code, tests, docs, plan and
tracker in one commit after it (1ce16e3). readonly reserved, as ruled
on 2026-12-23, in a commit of its own. Q-N3 (b) in ce6ba15, Q-N2 (c1)
in adfecef, and the box's cells NS26 and NS34 in 215b4f2, after the
matrix's d784590.
