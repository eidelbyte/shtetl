# Sprint 3: questions for the author

## How do you go back after a bad package update?

`shtetl pkg nginx` now takes a snapshot first, but no shtetl command
goes back to it. `shtetl restore` goes back to an earlier version, and
refuses the one that is running. A save made by hand with `shtetl
save` has the same gap.

It could be `shtetl restore nginx SAVE`: stop the container, take it
and its data back to that snapshot, and start it. Everything after the
snapshot is lost, data included, so a database would lose what was
written since.

Recommended: yes, as a step of its own after the new format.
