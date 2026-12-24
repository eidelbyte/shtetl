# Sprint 1: open questions

Two are open. Q-N3 (2026-12-22, m5-nest) was put to the author again
on 2026-12-23, and the later exchanges of that day are below its
first text. Q-S1 (2026-12-23) asks whether to rewrite the recipe
syntax as recipe-syntax-proposal.md, beside this file, proposes. The
eighteen asked on 2026-10-18, the two the issues of M1 to M7 raised,
the beam's first review, Q-B1 (2026-10-20), the five of 2026-11-03,
Q-P1, Q-P2 and Q-F1 among them, Q-J1 and Q-H1 (2026-11-05), Q-A1
(2026-11-14), Q-D1, Q-R1, Q-R2 and Q-R3 (2026-11-29), Q-R4
(2026-12-22), and Q-N1, Q-L1 and Q-N2 (2026-12-23) are ruled in
implementation-plan.md section 18. The page q-r4-www.html, beside
this file, draws Q-R4 and the design that its ruling chose.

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
and (b) is one mount and one block written again. With (b), a nested
house's create restarts no one, and with Q-N2 ruled (c1), a revert
stops no jail but its own house's unless the person asks it to.

### Asked again (2026-12-23, later)

The author asked:

    ok but doesn't apaches data get mounted into nginx's data? won't
    nginx then see the new folder?

No. On the host, apache's dataset is mounted in a place of its own,
<run>/data/apache/www/apache, and the only thing shtetl puts into
nginx's data is the empty directory named apache. The nesting exists
only in the jails, each through views of its own, which its block
names and its start mounts. nginx's jail, started before apache
existed, has one view, of nginx's www, and through it the directory
is empty. A dataset mounted inside nginx's data on the host would not
show through that view either (P7.1).

The author then asked:

    and on N-Q3, how does option b work? how does that window get
    opened without rewriting the jail config?

A view is a mount, which the host makes, and jail(8) reads a jail's
block only when it starts the jail and when it stops it. So (b) is
two steps on the host while nginx runs. shtetl mounts apache's
dataset read-only on the directory inside nginx's jail's root, and
the running jail sees it at once. Then it writes nginx's block again
with that view in it. The block is rewritten, but nothing reads it
until nginx's next stop, whose jail -r then unmounts the view with the
rest.

The recommendation stays (b).

## Q-S1 (2026-12-23): a simpler recipe syntax

The author asked how the recipe syntax could show the dependency
layouts and the nested datasets more simply, together with foundation
inheritance. recipe-syntax-proposal.md, beside this file, is the
answer. It gives one key for each kind of data: root for the system's
own datasets, data for the container's own, and sees for another
container's. A data entry is placed inside a dataset it sees with
`in = "nginx:www"`. The object form of requires becomes sees. A
nested dataset is named in ZFS without the outer path, as
data/apache/apache, which is the author's point about the www layer,
and its place is stored on it as shtetl:at. Shared files gain
sections by kind.

The choice: (a) Adopt it, and build it together with Q-N2's (c1) and
Q-N3's ruling in m5-nest before M5 closes. (b) Adopt it, as an issue
of its own after M5 closes. (c) Keep the syntax as it is.

Recommendation: (a). The three changes touch the same code, one box
run then covers them, and only the box has houses made with the old
keys.
