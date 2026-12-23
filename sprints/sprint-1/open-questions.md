# Sprint 1: open questions

Four are open, Q-N1, Q-N2 and Q-N3 (2026-12-22, m5-nest), and Q-L1
(2026-12-22, m5-own-line). The
eighteen asked on 2026-10-18, the two the issues of M1 to M7 raised,
the beam's first review, Q-B1 (2026-10-20), the five of 2026-11-03,
Q-P1, Q-P2 and Q-F1 among them, Q-J1 and Q-H1 (2026-11-05), Q-A1
(2026-11-14), Q-D1, Q-R1, Q-R2 and Q-R3 (2026-11-29), and Q-R4
(2026-12-22) are ruled in implementation-plan.md section 18. The page
q-r4-www.html, beside this file, draws Q-R4 and the design that its
ruling chose.

## Q-N1 (2026-12-22): who may read and write shared data

When one container shares a dataset with another (plan 7.5), two
things decide what each container can do with it. The first is the
view. shtetl mounts each dataset into each jail that sees it,
read-write for the house that owns the dataset and read-only for
every other house. In the author's example, apache can write to
www/apache and nginx can only read it, while nginx can write to www
and apache can only read it. The second is the owners and modes of
the files inside the dataset, which work as they do anywhere. Every
jail sees the uid numbers that the host stores on disk. nginx and
apache24 both run as the user www, which is uid 80 in the base system,
so nginx can read what apache writes under the usual modes. Trouble
comes in two cases. One is a user name that has different uids in two
jails, such as a user that a package adds in one jail and not the
other. The other is a dataset whose top directory belongs to root, as
ZFS makes it, when the service needs to write there.

The choice: (a) shtetl does nothing more. The views give the
read-only and read-write split, and the recipe's create commands set
owners and modes where a service needs them, for example
`chown www:www /www/apache`. (b) A recipe can give an owner and a mode
for a dataset, such as `datasets { "www/apache" { owner = "www";
mode = "0755"; } }`, and shtetl applies them to the dataset's top
directory when it makes the dataset. (c) shtetl checks that the uids
agree between the jails that share a dataset.

Recommendation: (a) for now. The views already give the split that
the author described, with nginx reading all of www and apache writing
to www/apache. A create's commands see the house's own data, so they
can set owners where they are needed. (b) can come later if many
recipes turn out to need the same chown.

## Q-N2 (2026-12-22): a revert of a house that another house nests in

`shtetl restore H VERSION` is a revert. It puts the house H back on an
older version and rolls H's own data back to that version's last
snapshot (plan 8.1). Suppose H is nginx, with its dataset www, and
apache keeps its own dataset www/apache nested inside it. apache's
jail sees nginx's www at /www and its own dataset at /www/apache. For
the inner view to sit at /www/apache, there has to be a directory
named apache inside nginx's www, and apache's start makes it there.

Probe P7 rolled nginx's www back while apache's jail ran (plan 14.1).
If the snapshot that nginx goes back to still holds the apache
directory, which it does whenever nginx goes back to a time after
apache was created, apache keeps running and sees everything as it
should. If the snapshot is older than apache, the rollback removes
the directory under apache's inner view. That view can then no longer
be reached, apache's jail cannot be stopped cleanly, and it cannot be
started again until someone unmounts the stuck views by hand. I had
told the author that a revert of nginx would leave apache running.
That is true only in the first case.

The choice: (a) A revert of a house first stops the jails of every
house that requires one of its datasets, and starts them again after
its own start. apache is then down for the few seconds of nginx's
revert, every time, whatever the snapshot holds. (b) The same, but
only when the snapshot that a dataset goes back to lacks a directory
that a nested view sits on. apache keeps running in the usual case,
but shtetl has to look inside the snapshot before every rollback to
decide. (c) A revert refuses to go back to a version that is older
than a house nested in the reverted house's data.

Recommendation: (a). It is one rule with no condition, it cannot
strand a jail, and a revert is rare and always started by a person.
(b) saves a few seconds of downtime at the cost of a check of the kind
the design rules avoid. (c) takes away a revert that the person may
need. m5-nest builds (a) until this is ruled.

## Q-N3 (2026-12-22): a new nested house and the jails already running

A jail sees each dataset through a mount that its block names, and
shtetl writes the block when the jail starts (plan 7.3). When apache
is created, its dataset www/apache is nested in nginx's www, so
nginx's jail should now see apache's data at /www/apache. But nginx's
jail is already running, with a block written before apache existed,
so at /www/apache it sees only the empty directory that apache's start
made. nginx's jail would see apache's data only after its own next
start. The daemon's restart does not restart a running jail (ruled
2026-11-05, Q-J1), so in practice nginx would not see apache's data
until its next roll.

The choice: (a) apache's create restarts every house whose jail sees
the outer dataset, here nginx, as soon as that house is idle. Its
jail is stopped, its block is written again with the new view, and
its jail is started, so nginx is down for a second or two. (b)
apache's create mounts the new view into nginx's running jail by hand
and rewrites nginx's block, so that nginx's next jail -r removes the
view. nginx stays up, but shtetl then changes a running jail outside
its start, which nothing else in shtetl does. (c) Nothing is done,
and nginx sees apache's data from its next start.

Recommendation: (a). It reuses the stop and start that every roll
already does, and the same restart serves the revert of Q-N2. m5-nest
builds (a) until this is ruled.

## Q-L1 (2026-12-22): a crash in the middle of trimming the lake's copy

After a restore, the run's copy of a house's own data is rolled back
along its line, and the snapshots it went back from are destroyed
there (plan 7.1). The lake still holds those snapshots in its copy,
so at the start of the next convergence the house's line trims the
lake's copy too (plan 8.2). It destroys the snapshots that the run no
longer holds, and then it rolls the copy back to the newest one left.
The rollback matters: a copy whose contents changed since its newest
snapshot refuses the run's next incremental send, and destroying a
snapshot leaves its contents in the copy until the rollback.

The trim writes a marker on the copy, `shtetl:trim`, before it
destroys anything, and it removes the marker after the rollback. If
the daemon stops between the destroys and the rollback, the next
convergence finds the marker and finishes the rollback, since the line
runs before the beam looks at anything. There is one narrow case
left. If that second rollback is also refused, the beam's look then
removes the marker, because the look makes every `shtetl:` property
of a copy match its owner on the run, and the owner has no marker.
From then on, the copy refuses the run's sends of that dataset, the
beam says so at every convergence, and a person must roll the copy
back by hand.

The choice: (a) Accept the case and say it in the docs; it needs a
crash at one exact moment and then a refused rollback at the next
convergence. (b) Mark the trim with a ZFS hold on the target snapshot
instead of a property, since the look copies properties but never
touches holds. This adds hold and release calls to src/core/zfs.h,
its FreeBSD layer and the fake. (c) Let the look leave `shtetl:trim`
alone on a copy. This is one branch for one property in the code that
copies properties, a special case.

Recommendation: (a) for now, with (b) as the fix if the case is ever
seen. m5-own-line builds (a) until this is ruled.
