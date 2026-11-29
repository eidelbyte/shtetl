# Sprint 1: open questions

Two open, Q-R1 and Q-R2 (2026-11-29, m5-restore). The eighteen asked
on 2026-10-18, the two the issues of M1 to M7 raised, the beam's first
review, Q-B1 (2026-10-20), the five of 2026-11-03, Q-P1, Q-P2 and Q-F1
among them, Q-J1 and Q-H1 (2026-11-05), Q-A1 (2026-11-14) and Q-D1
(2026-11-29) are ruled in implementation-plan.md section 18.

## Q-R1 (2026-11-29): which foundation version a house takes after a restore

`shtetl restore H VERSION` (m5-restore) puts a house back on an older
version of itself that the lake kept, say the one it ran on two
foundation versions ago. The house's queue (m5-queue) then decides
what it rolls onto next. Until tonight that was the oldest foundation
version on the run newer than the one its active version came from.
Right after a restore that is a foundation version the house has
already been on, and a house version is named for the foundation
version it came from, so the roll would make a version under a name
that is taken: on the run, where the newer version is still kept, the
roll fails and the house stalls; on the lake, which keeps more, the
roll succeeds on the run and the beam then fails on that name for
good. And the restore would be undone at once, the house rolled
straight back up.

The choice: (a) a house rolls only onto a foundation version newer
than every one it has a version on, in either space, read from ZFS by
guid (the origins of the versions carrying its shtetl:house). After a
restore it stays on the restored version until a foundation version
it has never been on arrives, then rolls onto that from the restored
version's saves. In every other case this is the old rule. (b) As
(a), and the restore also freezes the house, so that it takes nothing
until the person runs `shtetl roll H`. (c) The old rule, with the
restore freezing the house; a later `shtetl roll H` would then hit the
taken name.

Recommendation: (a), built tonight and marked PROPOSAL (house.c,
roll_next; tests/MATRIX.md O14). It needs nothing of its own and keeps
"the name is new for every foundation version" true. A person who wants
the house to stay put after a restore can say so with `shtetl freeze
H`; a house frozen or stalled before the restore stays so after it,
since only `shtetl roll` lifts a stall.

## Q-R2 (2026-11-29): the foundation versions the run keeps for a restore

A house version is a clone of one version of its foundation, and on
the run that clone's source is the run's copy of the foundation. A
ZFS dataset's snapshots only grow at the new end: a copy that holds
versions 4 and 5 can never be given version 2 again. The ruling of
2026-11-03 (Q-P1, Q-F1) keeps a foundation on the run only while a
house there relies on it, from the oldest version a filesystem on the
run is a clone of, forward. A house keeps 2 versions on the run and 5
on the lake, so the versions only the lake keeps, the ones a restore
is for, are clones of foundation versions the run has already pruned,
and could not be restored: the run's copy cannot take their foundation
version back.

The choice: (a) the run's copy keeps every foundation version a
filesystem in either space is a clone of, and every later one, as the
lake's copy already does: the lake's copies of house versions count.
It costs the run the foundation versions between the oldest one the
lake keeps a house version of and the newest, about lake.keep versions
of each foundation instead of run.keep. (b) The ruling as it stands:
a restore only of a version whose foundation version the run's copy
still holds, the previous version and those another house holds back,
refused otherwise. (c) A second copy of the foundation on the run for
an old version: the beam, the prune and the queue all assume one copy
of a foundation on the run.

Recommendation: (a), built tonight and marked PROPOSAL (prune.c,
required; tests/MATRIX.md O8). It widens "a house there relies on
it": a house relies on the foundation versions its kept versions can
be restored onto. Without it a restore is of almost nothing.
