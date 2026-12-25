# Sprint 2: open questions

Q-T1 to Q-T6, asked on sprints/tui-design.html, were ruled on
2026-12-25 (implementation-plan.md section 9). One is open.

## Q-T7: how shtetl repo records a new repository

You ruled that the TUI may add a recipe repository, through a new
command, `shtetl repo NAME REMOTE`, which records the repository and
clones it at once (Q-T5). Today the repositories are listed in your
shtetl.conf, under `remotes.recipes`. That file is yours, with your
comments and your layout. shtetl's reader refuses a key written twice
in one file, so shtetl cannot add a second `remotes` block at its end.
Writing the whole file again from what shtetl read would lose your
comments and your layout.

(a) Each repository becomes a small file of its own in zconfig,
`repos/NAME.conf`, holding one line, `remote = "URL";`. `shtetl repo`
writes a new file and touches no text of yours, and you add or remove
a repository by hand the same way. `remotes.recipes` leaves
shtetl.conf, and the clone stays where it is today, in zconfig/NAME.
This is what I recommend, since nothing you wrote is ever rewritten.

(b) shtetl.conf keeps `remotes.recipes`, and `shtetl repo` edits its
text in place, finding the `recipes` block and adding a line to it.
This makes shtetl read and rewrite your text, which the project's
rules forbid outside the two text contracts.

(c) The clone is the record. `shtetl repo` clones into zconfig/NAME,
and any directory of zconfig holding a git clone is a repository.
`remotes.recipes` stays, for the repositories a new site must clone.
Two places would then name repositories.

Nothing waits on this until t-repo, late in the sprint.
