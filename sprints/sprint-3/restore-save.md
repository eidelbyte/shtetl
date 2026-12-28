# Restoring a save (step 13): a design, not built

`shtetl restore NAME SAVE` takes a container back to a save of the
version it runs: its system files and its own data, on the lake too,
and starts it again, not frozen. What came after the save is gone.

`shtetl restore NAME VERSION` stays as it is. NAME's version holding a
snapshot SAVE decides which of the two is meant; no name is parsed.

## What makes it safe

The lake's copy goes back first, then the run's. Stopped in between, the
run still has everything, the beam sends the lake what it lost, and the
restore has simply not happened. The other way round, the lake would
hold snapshots that the run no longer has, and that is the stall ruled a
person's to clear (2026-10-20, "no, keep these unrecoverable stalls").

## The steps

1. Refused where SAVE is not on the active version, or is older than the
   snapshot that completed the version: going back past that one would
   leave a version that is not complete. An older state is another
   version, and `restore NAME VERSION` reaches it.
2. Refused, or `--stop-nested`, where another container's data is nested
   in data that SAVE does not have yet, as today.
3. The beam, in its own turn so that nothing is being sent, takes the
   lake's copy of the version back to SAVE, and sends nothing of this
   container until the restore is over.
4. The jail is stopped.
5. The container's own data goes back to its snapshot of the same act,
   then the version's datasets go back to SAVE.
6. The jail is started. The beam trims the lake's copy of the data at
   its next round, as it already does.

## Still to find out

- Stopped inside step 5, some datasets are back and others are not. The
  version goes last, so SAVE is still named as the newest thing to go
  back to, and asking again finishes it. Whether the next start should
  finish it unasked needs a mark in ZFS, as `shtetl:trim` is for data.
- A dataset of the container's data made after SAVE has no such
  snapshot. There is no way to add one today.

## For the author

Should there be a last save first, as a restore of a version takes one?
It would be destroyed at once by step 5, since it is newer than SAVE, so
it saves nothing. Recommended: no last save, and the TUI asks before it
sends the request, as it does for a version.
