# Restoring a save (step 13)

`shtetl restore NAME SAVE` takes a container back to a save of the
version it runs: its system files and its own data, on the lake too,
and starts it again, not frozen. What came after the save is gone.

`shtetl restore NAME VERSION` stays as it is. NAME's version holding a
snapshot SAVE decides which of the two is meant; no name is parsed.

## Ruled (the author, 2026-12-28)

Asked whether a last save should be taken first, which the restore
would destroy at once, being newer than SAVE; recommended, none, and the
TUI asks before it sends the request:

    2 is correct about restoring a save

## The steps

1. Refused where SAVE is not one to go back to: a snapshot of the active
   version, from the one that completed it on, that the own data holds
   too. An older state is another version, and `restore NAME VERSION`
   reaches it.
2. Refused, or `--stop-nested`, where another container's data is nested
   in data that SAVE does not have yet, as for a version.
3. The version is marked, `shtetl:lakeback`: the lake's copy is to follow
   it.
4. Everything newer than SAVE is destroyed, a save at a time, the newest
   first. The container still runs, so a refusal stops nothing.
5. The jail is stopped, and the version is marked again, `shtetl:back`,
   which names SAVE.
6. The start, as every start: where `shtetl:back` is set, each dataset
   of the own data and then of the version is rolled back to SAVE, and
   the mark let go. Then the jail starts.
7. At its next convergence the beam's first step trims the lake's copy
   of a version marked `shtetl:lakeback` to what the run holds, as it
   does the own data's, and lets the mark go.

Stopped before step 5, the container is as it was, less the saves
destroyed. Stopped after it, the next start finishes.

## What changed from the design

The design had the lake go back first, in the beam's own turn, since a
lake newer than the run is a stall left to a person (2026-10-20, "no,
keep these unrecoverable stalls"). The run would then have waited for
the lake, and a lake that is away would have stopped a container from
going back to a save it holds. The mark says the same thing without the
wait: the lake follows where shtetl set it, and a copy that is newer
for any other reason is still left to a person.
