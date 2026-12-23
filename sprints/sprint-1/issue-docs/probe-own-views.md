# probe-own-views

## What was built

probes/P7-own-views.sh, cells P7.1 to P7.8, tests the layout that the
ruling of 2026-12-22 (plan 18, Q-R4) asks for. In that layout each
house's own data is a dataset of its own outside every container's
root, and each jail sees it through a nullfs mount. The probe makes
two jails on the run pool. The jail s2p7n stands for nginx, and its
own dataset is data/ng/www. The jail s2p7a stands for apache, which
requires nginx's www and owns the dataset data/ap/www/apache. Both
datasets are mounted on the host, side by side, below the probe's
data directory. Each jail's block has an exec.prepare that makes the
two mountpoint directories and two nullfs mount lines: one for
nginx's www at /www, and one for apache's dataset at /www/apache.
nginx's view of its own www is read-write, and its view of apache's
is read-only. apache's view of nginx's www is read-only, and its view
of its own is read-write.

The cells are these:

- P7.1 asks whether a nullfs view shows a filesystem that is mounted
  below its source on the host.
- P7.2 checks that both jails see /www and /www/apache through the
  two views.
- P7.3 checks that each view lets its jail write only where it should.
- P7.4 checks that exec.prepare made the directory `apache` inside
  nginx's www, and that nginx's next snapshot holds it.
- P7.5 rolls apache's dataset back while both jails run, with a file
  in it held open.
- P7.6 rolls nginx's www back to a snapshot that has the `apache`
  directory, with apache's jail running.
- P7.7 rolls nginx's www back to a snapshot from before the `apache`
  directory existed, with apache's jail running, and records what
  happens.
- P7.8 checks that jail -r removes every view it mounted and no other
  jail's.

## Decisions

- The probe uses jails whose roots hold only sh, cat and sleep from
  /rescue. They need nothing more, and they start in a moment.
- The probe records a write as "wrote" or "refused", because the exit
  status of a refused write differs between a read-only mount and a
  missing directory.
- P7.8 runs before P7.7, because P7.7 can leave mounts that no jail
  can remove.

## Verified

sh -n and dash -n pass. The run on the dev VM is below.

## Commits

c15fe24 (the probe).

## Box run 1

The dev VM ran the probe on 2026-12-23 at 05:17 UTC (12-22 on the
author's clock), at c15fe24, with FreeBSD 15.1-RELEASE and
zfs-2.4.2. The results are in probes/results/20261223T051709Z, and
the count was 16 ok and 0 failed.

- P7.1: a nullfs view does not show a filesystem mounted below its
  source. Each dataset that a jail sees therefore needs a view of its
  own, as plan 7.5 says.
- P7.2 to P7.4 pass. Both jails see both datasets, each writes only
  where its views allow, and the mountpoint directory that
  exec.prepare made is in nginx's next snapshot.
- P7.5 passes. apache's dataset rolls back while both jails run and a
  file in it is held open. Both jails then read the rolled-back data.
- P7.6 passes. nginx's www rolls back to a snapshot that still has the
  `apache` directory, and apache's jail keeps running and reading
  through both views.
- P7.8 passes. jail -r removes only its own views.
- P7.7 is the finding. nginx's jail was stopped first, as a revert
  stops it, and the rollback of nginx's www to its first snapshot
  exited 0. That snapshot was taken before the `apache` directory
  existed. In apache's running jail, /www showed nginx's old file, and
  /www/apache/f was "No such file or directory". apache's view of its
  own data was still mounted, but on a directory that the rollback had
  removed, so nothing could reach it by its path. `jail -r` of
  apache's jail removed the jail and then failed to unmount both
  views, with "Device busy" for the outer one, and exited 1. nginx's
  jail started again without trouble, because its exec.prepare made
  the directory again. apache's jail could not start again, because
  its old views were still mounted ("Resource deadlock avoided"). The
  probe's cleanup removed the stuck mounts afterward.

## The finding

Before the probe, I told the author that with this layout a revert of
nginx would stop only nginx's jail and that apache would keep running.
P7.6 and P7.7 show that this is true only when the snapshot that
nginx goes back to still holds the directory on which apache's view
is mounted. If nginx goes back to a time before apache was created,
apache's jail is left with views that cannot be reached or removed,
and it cannot be started again until someone unmounts them by hand.

No change of interface makes this state impossible. A jail's nested
view has to sit on a directory inside the outer dataset, because that
is how a path inside a nullfs view is reached, and a rollback can
remove that directory. The pipeline can, however, make sure that no
jail is running on the outer dataset when it is rolled back. The plan
therefore proposes that a revert of a house first stops the jails of
the houses that require one of its datasets, and starts them again
after its own start (plan 7.5, PROPOSAL). The rule has no condition
on nesting or on the snapshot's contents. It costs those houses a few
seconds of downtime during a revert, which is a rare act that a person
starts. Because this changes what I told the author, it is asked as
Q-N2 in open-questions.md, and m5-nest builds the recommendation
until the author answers.
