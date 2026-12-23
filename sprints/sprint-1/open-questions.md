# Sprint 1: open questions

Two are open, Q-N2 and Q-N3 (2026-12-22, m5-nest). The author's
answers of 2026-12-23 asked for more before a ruling, so each is put
again below its first text. The
eighteen asked on 2026-10-18, the two the issues of M1 to M7 raised,
the beam's first review, Q-B1 (2026-10-20), the five of 2026-11-03,
Q-P1, Q-P2 and Q-F1 among them, Q-J1 and Q-H1 (2026-11-05), Q-A1
(2026-11-14), Q-D1, Q-R1, Q-R2 and Q-R3 (2026-11-29), Q-R4
(2026-12-22), and Q-N1 and Q-L1 (2026-12-23) are ruled in
implementation-plan.md section 18. The page
q-r4-www.html, beside this file, draws Q-R4 and the design that its
ruling chose.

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

### Asked again (2026-12-23)

The author answered:

    It shouldn't, I think. www is defined as a dataset that is created
    at container birth, so you can't revert it out of existence without
    removing the container (this DOES invalidate apache bc apache
    requires nginx). Then, the modifications to each dataset revert
    independently and the total mounting is done outside the actual
    container ownership scheme

Of m5-nest's first finding, which this question decides, the author
answered:

    I don't know what this means, maybe my other discussion of nesting
    will explain my opinions on the subject

Both points of the answer hold. nginx's www exists from nginx's birth,
so no revert of nginx removes it. A revert of nginx never touches
apache's www/apache either, because that is a dataset of its own, and
each dataset reverts alone. What a revert of nginx can remove is
smaller than a dataset. It is the empty directory named apache inside
nginx's www. Every mount has to sit on a directory, and apache's view
at /www/apache sits on that one. The directory is part of nginx's
data, because nginx's data is what fills /www. shtetl makes it when
apache is created, so every snapshot of nginx's www taken after that
holds it, and every snapshot taken before does not. Rolling nginx's
www back to one of the older snapshots deletes the directory from
under apache's mount. ZFS allows that while the mount is there, and
the mount is then stranded, as P7.7 showed. Rolling back to a newer
snapshot leaves both the directory and apache alone.

So all the mounting is shtetl's, as the author says, but the spot on
which one mount sits is stored in another house's data. No layout
avoids that, because nginx's own files and apache's mount share the
one directory /www. What shtetl can choose is what it does around the
one kind of revert that removes the spot.

The choice now: (a) As built, apache's jail is stopped before every
revert of nginx and started after it, whatever the snapshot holds.
(b) apache's jail is stopped and started only when nginx goes back
to a snapshot that is older than a dataset nested in nginx's www.
shtetl can tell this from ZFS alone, by comparing the snapshot's
createtxg with that of the nested dataset's first snapshot, which the
create takes after the directory is made. It never looks inside the
snapshot. In every other revert apache keeps running. (c) A revert
of nginx to a snapshot older than a dataset nested in its www is
refused.

Recommendation: (b). It leaves apache alone in every revert that
cannot hurt it, as the author expects, and it stops apache only in
the one case that would strand it. The check is one property read for
each nested dataset.

m5-nest's first finding is a narrower case of the same thing. Two
actions that a person starts would have to overlap. apache is rolling
to a recipe that has just added a requirement on nginx's www, and in
the same seconds someone reverts nginx. The revert decides which jails
to stop by reading each house's current recipe. apache's current
recipe does not require nginx's data yet, so apache is not stopped.
If apache's roll then starts its new jail while nginx's www is being
rolled back, a view nested in nginx's www can be stranded in that new
jail, as in P7.7. The fix would be to read the recipe that a rolling
house is rolling to as well. Recommendation: leave it unbuilt, since
it needs two actions by a person within the same few seconds.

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

### Asked again (2026-12-23)

The author answered:

    Why can't nginx see the newly mounted in data? is it an app
    problem or an orchestration problem?

It is an orchestration problem, not an app problem. A jail sees
exactly what is mounted under its root directory, and FreeBSD lets
the host add a mount there at any time, while the jail runs. The jail
sees a new mount at once. nginx itself needs nothing either, because
it opens a file when a request asks for it. Only if nginx's own
configuration had to name apache's directory would nginx need a
reload, and that is the recipe's business whatever shtetl does.

nginx does not see apache's data today only because shtetl mounts a
jail's views at one moment, when it starts the jail, from the list in
the jail's block. apache's data did not exist when nginx's jail
started, so nothing has mounted it there since. The restart in (a)
was my choice. I chose it so that the start is the one place that
mounts views, and the stop is the one place that takes them away.

The choice now: (a) As built, nginx is restarted when it is next
idle, and it is down for a second or two. (b) When apache is made,
shtetl mounts the new view into nginx's running jail and writes it
into nginx's block, so that nginx's next stop takes it away with the
rest. nginx stays up. (c) Nothing is done, and nginx sees apache's
data from its next start.

Recommendation: (b). The restart buys nothing that the jail needs,
and (b) is one mount and one block written again. With (b) and Q-N2's
(b), a nested house's create restarts no one, and a revert stops only
the jails that it would otherwise strand.
