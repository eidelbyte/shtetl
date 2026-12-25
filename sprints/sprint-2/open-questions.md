# Sprint 2: open questions

Q-T1 to Q-T6, asked on sprints/tui-design.html, and Q-T8 were ruled
on 2026-12-25 (implementation-plan.md section 9). One is open.

## Q-T7: how shtetl repo records a new repository

You ruled that the TUI may add a recipe repository, through a new
command, `shtetl repo NAME REMOTE`, which records the repository and
clones it at once (Q-T5). Today the repositories are listed in your
shtetl.conf, under `remotes.recipes`. That file is yours, with your
comments and your layout. shtetl's reader refuses a key written twice
in one file, so shtetl cannot add a second `remotes` block at its end.
Either shtetl writes the whole file again, or the repositories move
to files of their own.

(a) Each repository becomes a small file of its own in zconfig,
`repos/NAME.conf`, holding one line, `remote = "URL";`. `shtetl repo`
writes a new file and touches no text of yours, and you add or remove
a repository by hand the same way. `remotes.recipes` leaves
shtetl.conf, and the clone stays where it is today, in zconfig/NAME.
This is what I recommend, since nothing you wrote is ever rewritten.

(b) shtetl.conf keeps `remotes.recipes`, and `shtetl repo` reads the
file, adds the repository, and writes the whole file again, as a new
file renamed over the old one: a crash leaves the old file or the new
one, never half of one, and zconfig is ZFS, so a snapshot before the
write would give an undo too. Every value survives, since show's
writer is held to print what libucl parses back to the same tree
(tests/check_show.c); it needs a small variant that prints one file's
own settings without the layers' comments. Your text does not
survive: shtetl's parser drops comments and its writer has its own
layout, so after the first `shtetl repo` the file reads as
`shtetl show` prints. Keeping your comments is possible through
libucl's own objects (UCL_PARSER_SAVE_COMMENTS), at the cost of a
second writer, in parse.c, and still libucl's layout. Either way, if
you have the file open in an editor when the TUI adds a repository,
your next save drops shtetl's line. (Finding the `recipes` block in
your text and adding a line there is not offered, since that parses
your text as text.)

(c) The clone is the record. `shtetl repo` clones into zconfig/NAME,
and any directory of zconfig holding a git clone is a repository.
`remotes.recipes` stays, for the repositories a new site must clone.
Two places would then name repositories.

Nothing waits on this until t-repo, late in the sprint.

