# Sprint 1: open questions

The eighteen asked on 2026-10-18, the two the issues of M1 to M7
raised, the beam's first review, Q-B1 (2026-10-20), the five of
2026-11-03, Q-P1, Q-P2 and Q-F1 among them, Q-J1 and Q-H1
(2026-11-05), and Q-A1 (2026-11-14) are ruled in
implementation-plan.md section 18. One is open.

## Q-D1 (2026-11-29): when a roll remakes a derived file

Some files in a house are made from another file by a command:
etc/pwd.db from etc/master.passwd by pwd_mkdb, for one. A recipe names
them (`derivations`: the file, its source, the command). When a
house's saves are replayed onto a new foundation version and both
sides changed such a file, zfs_rebase stops at a conflict on it that
no merge can answer, since it is binary. The plan (7.2 step 3) says,
as on main: answer it keep and run its command at the conflict,
inside zfs_rebase's private mount of the dataset being rebased, before
zfs_rebase goes on.

In this history a roll replays each dataset of the house on its own,
the root first and then var and the others, so at a conflict the
private mount holds one dataset and nothing else. The command cannot
run there when the file is in var (var/db/services.db: var has no
/bin/sh), nor when its source is in another dataset (services.db's is
etc/services, in the root), nor when the source's own conflict was
answered from, which zfs_rebase only carries out after it goes on.
Main met the last two and handled them with special cases: a warning
and nothing run for the first, a marker file for the second.

The choice: (a) as the plan says: the command at each conflict, in
the private mount, with those cases left out or handled apart. (b) At
each conflict the derived file is answered keep and noted, and once
every dataset is replayed, with the whole new version mounted at its
own path, each distinct command noted runs once, in a chroot of it,
as the recipe's commands do, before what the recipe gained. Every
answer is carried out by then, every dataset is there, and nothing
needs remembering across a restart, since a crash already makes the
roll start again. The cost: the snapshots the replay keeps between
saves hold the old derived file beside the merged source until the
end; only the update snapshot, the one the house runs on, holds the
remade file. Those snapshots are only read by the next roll's replay,
which remakes the file again at its own end.

With (b) a derivation's `source` is read by nothing: it was main's
way to tell the answered-from case apart. It can stay, as the
recipe's word on what the file is made from, or go.

Recommendation: (b), built tonight and marked PROPOSAL in 7.2 step 3
(m5-derivations). It is one pipeline where (a) is three cases, and
it runs the command where the recipe's own commands run. Keep
`source` for now; a later issue may use it, to remake a file whose
source conflicted when the file itself did not.
