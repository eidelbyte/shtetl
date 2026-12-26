# t-facts-recipes: the facts page 2 shows

## What was built

`shtetl facts` gains two lists, for page 2 of shtetl-tui (plan 3):

- repositories: each recipe repository shtetl.conf names under
  remotes.recipes, in that order, with its name, its remote as
  written, and cloned, true where its directory is in zconfig. Cloned
  is judged as a foundation's build judges it (sh_src_recipes clones
  a repository whose directory is not there), so the two never
  disagree.
- recipes: every recipe file in zconfig. For each kind in turn
  (foundations, containers, systems), the files of zconfig's top come
  first, then each repository's in shtetl.conf's order, and each
  place's files by name. A recipe is a regular file N.conf in the
  kind's directory. Each entry has its name N, its kind, recipe (the
  kind's directory and N, the form `shtetl show` and the roll's
  resolution take, so the TUI builds no name), in (the repository,
  left out for the top) and made.
- made is true where a foundation or house of the recipe's name and
  kind is listed in the same facts. A house's recipe is its kind's
  directory and its name (house.c, layers in facts.c); a foundation's
  is foundations/NAME (roll.c). A foundation is listed by the rule
  status uses (a first roll that failed has no version and is not
  listed), now one helper, shown(), used by both places.

Both lists are written only where shtetl.conf is read, the same read
that gives a house its layers. Before this issue a refusal of
shtetl.conf was left for the houses' queues to say, and the facts
said nothing of it. With page 2 there are facts that depend on it
alone, so the facts now say it once, "recipes: why", and return 1.
With no config space neither list is written and nothing is said
(FA1, unchanged).

A kind's directory not there gives no recipes of that kind and says
nothing; a repository not cloned has no directory, so it falls under
the same rule. A directory that is there and cannot be read is said
with its path in zconfig, and the other recipes are written.

## Decisions on the way

- A refused shtetl.conf is now said by the facts (FA34). It is said
  under the error's prefix as "recipes: ", so a TUI that shows the
  facts' complaints says which part could not be given. When a house
  also has a queue to read, the queue says the same refusal under its
  own prefix; this is not new (the queue read shtetl.conf before) and
  the two say different things: the house's queue, and the page's
  recipes.
- A file in a kind's directory that is not N.conf, or a directory
  named N.conf, is not a recipe and is left out without a word. The
  roll's resolution looks only for N.conf files, so nothing else in
  the directory is ever read as a recipe.
- The same recipe in two places (the top and a repository, or two
  repositories) is listed once for each place, each with its in. The
  resolution refuses such a recipe when it is used; the facts say
  what is there, and both entries say made where the house of that
  name is listed. t-recipes should show the two together and mark
  them; nothing here decides how.
- Not given: the layer files a recipe imports (the design's "common/
  tls imported by 2"). The tracker's text for this issue does not ask
  for them, and they are what t-graph draws; they come with it. Also
  not given: when a repository was cloned (the design's "cloned 3d
  ago"). Nothing in ZFS or the repository's own files says it except
  a directory's times, which are not a fact shtetl keeps; t-repo can
  ask for it if the page needs it.

## Verification

On the mac:

- check_daemon, check_house: ok.
- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0.
- make gate: cstyle ok on 115 files, clean. Every changed line within
  80 columns; ASCII only. xcheck-freebsd: every source passes.

The cells are FA30 to FA34 (tests/MATRIX.md), all in
tests/check_daemon.c, in the first daemon test, after FA27. Each was
broken once, in one round against the final test, and each break
was caught. FA30 to FA32 share one check (line 882); FA33's is at
888 and FA34's at 898:

| break | caught by |
|-------|-----------|
| every repository said cloned | FA30 |
| the kinds out of order | FA31 |
| the repositories' recipes before the top's | FA31 |
| a directory named N.conf kept | FA31 |
| a file of any name kept | FA31 |
| in left out | FA31 |
| a system never made | FA32 |
| a foundation never made | FA32 |
| a house's kind not compared | FA32 |
| an unreadable directory not said | FA33 |
| a refused shtetl.conf not said | FA34 |

On shtetl-sys, at 14d4dca:

- make check-freebsd: 25 programs ok, rc=0; make freebsd builds
  shtetl and shtetl-tui with no warning.
- Live, the service stopped and the new daemon run by hand:
  `shtetl facts` returned 0 with nothing on standard error. Its
  recipes were box (foundation, recipes foundations/box) and s2sys
  (system, systems/s2sys), both made, neither with in; no
  repositories key, as its shtetl.conf names none. shtetl-tui opened
  on page 1 as before and q left it with rc=0. The daemon was then
  stopped and the service started again.
- Not run live: a recipe repository, cloned or not. shtetl-sys's
  zconfig is the m6-vm run's stage and is not changed for this; the
  mac's cells cover it, and t-repo, which adds a repository, will
  run one on the box.

## Gotchas

- The first break of "a house's kind not compared" passed: no recipe
  of one kind was named for a house of another. The test now writes
  systems/db.conf beside the container db, and expects it unmade.
- The mac's make judges by whole seconds. The break script restores
  facts.c in the same second the broken build was made, so a make
  check right after it ran the last break's binary and failed at the
  recipes check. Touch the source, a second later, before the real
  run.
- shtetl-sys's zconfig names no recipe repository; its live facts
  give the top's two recipes, box's foundation and s2sys's system,
  both made, and no repositories key.
- The TUI ignores keys it does not read, so the new lists change
  nothing on page 1; t-recipes is the first reader of both.

## Commits

- Code, tests and matrix: 14d4dca.
