# Sprint 1: open questions

One open, Q-R3 (2026-11-29, m5-revert). The eighteen asked on
2026-10-18, the two the issues of M1 to M7 raised, the beam's first
review, Q-B1 (2026-10-20), the five of 2026-11-03, Q-P1, Q-P2 and Q-F1
among them, Q-J1 and Q-H1 (2026-11-05), Q-A1 (2026-11-14), and Q-D1,
Q-R1 and Q-R2 (2026-11-29) are ruled in implementation-plan.md section
18.

## Q-R3 (2026-11-29): a revert the lake refuses, then a roll by hand

A restore is a revert (Q-R1): once the restored version is active,
the prune at the end of the next convergence destroys every newer
version of the house, on the run first and then on the lake. Suppose
the lake refuses its part, because a person put a hold on the lake's
copy or cloned it: the run's version is gone, the lake's copy stays,
and the prune says so in syslog and in status. If the person then
runs `shtetl roll H` before seeing to it, the roll builds the next
version fresh on the run, under the same name, since a version is
named for its foundation version. The lake's old copy now holds the
name of a version it is not a copy of, and every stream of the beam
to it fails: the stall of Q-B1, a copy newer than what it shares with
its owner, which the beam does not pave over. Clearing the hold does
not end it, since the new version is on the same foundation version
as the old copy, so the old copy is no longer beyond the house's line;
the person has to destroy it by hand.

The choice: (a) as built: leave it to the person, as Q-B1 ruled for
the beam's other stalls that do not heal, the status line naming the
copy. (b) The prune also destroys a lake copy whose name the run
holds when the run's version shares no snapshot with it, by guid: the
copy of a version destroyed and made anew. (c) Destroy on the lake
first and the run after, so the name on the run is free only once the
lake's copy is gone, and have the beam send nothing of a run version
beyond its house's line meanwhile.

Recommendation: (a). It takes a person's hold or clone on the lake
and a roll by hand inside that window. (b) is a second rule for a
state only a person makes, and (c) trades it for a resend of the
broken version to the lake whenever the run's destroy is refused,
which is the likelier refusal (a version still mounted or held).
