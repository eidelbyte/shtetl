# Sprint 1: open questions

One open, Q-R4 (2026-12-03, m5-box). The eighteen asked on
2026-10-18, the two the issues of M1 to M7 raised, the beam's first
review, Q-B1 (2026-10-20), the five of 2026-11-03, Q-P1, Q-P2 and Q-F1
among them, Q-J1 and Q-H1 (2026-11-05), Q-A1 (2026-11-14), and Q-D1,
Q-R1, Q-R2 and Q-R3 (2026-11-29) are ruled in implementation-plan.md
section 18.

## Q-R4 (2026-12-03): the first convergence after a revert fails once

The box run of m5-box made a real revert: `shtetl restore s2app` of a
version, call it T, that only the lake still held, over the active
one, U. It went as ruled (Q-R1): the house frozen on T, U destroyed on
the run and then on the lake, T's www keeping what T held. But in that
same convergence the beam failed to send T's www to the lake, and
said so in syslog:

    beam: send .../T/www@...-update: .../lake/.../T/www@...-update:
        Invalid argument

The beam retried a minute later (its retry after a failure) and sent
it, so nothing was lost; the lake's copy of T just got its update
snapshot a minute late, and the person saw an error for a revert that
worked.

Why. T's www is a dataset of the house's own. When the restore brings
T back, every snapshot of the lake's T/www is already on the run,
inside U's www (U's www was promoted when the prune took T from the
run). So the beam does not stream it: it makes T's www on the run a
local `zfs clone` of U's www at that snapshot. T's www then has no
snapshot of its own except the restore's update snapshot; the only
base it shares with the lake's T/www is its origin, which lives in
U's www. OpenZFS marks a stream sent from a snapshot of another
filesystem as a clone stream (dmu_send.c), and refuses a clone stream
into a filesystem that already exists, EINVAL (dmu_recv.c: "Can't recv
a clone into an existing fs"). At the end of that convergence the
prune destroys U, promoting T's www first (O22), after which T's www
holds the base itself, and the next convergence sends normally. So
every revert of a house with a dataset of its own fails once.

The choice: (a) the restore promotes the restored version's own
datasets off the newer version's at its switch: after the swap, when
U no longer runs, and before the beam is told. The convergence then
sends T's www from its own snapshot, and the prune destroys U with
nothing to promote. The prune's promotion stays for a crash between
the swap and the promotion. (b) The beam runs the run's half of each
house's line (the revert's destroy, with its promotion) before its
look, not only after the pass; the pass then finds T's www promoted.
That changes the order of every convergence. (c) As built: the first
convergence after a revert fails that stream and says so, and the
retry sends it; the docs and the box test say so.

Recommendation: (a). The state the kernel refuses is made by the
restore and lives only until the revert's prune, so the restore is
where it can be made not to exist: it already owns the switch, and
after the swap the newer version is stopped and going, so promoting
off it touches nothing that runs. Nothing is built yet; the box test
expects a clean convergence and fails three cells until this is
ruled (O30 in tests/box/build.sh).

The page q-r4-www.html, which sits beside this file, draws this
question. It follows s2app's www through the box run's revert one
step at a time. It also draws the design that the author asked for
afterward, in which each house has a single www dataset and a revert
is an ordinary `zfs rollback`.
