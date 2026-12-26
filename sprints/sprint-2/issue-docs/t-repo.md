# t-repo: shtetl repo NAME REMOTE

## What was built

A new verb, `shtetl repo NAME REMOTE` (plan 4; Q-T5, Q-T7, ruled
again 2026-12-26), which adds a recipe repository to shtetl.conf, or
changes the remote of one named already, and does nothing else. The
next foundation build clones it, as it clones every repository
missing (sh_src_recipes). The TUI's page 2 (t-recipes) sends it from
its field for a new repository.

- site.c, sh_site_add: reads shtetl.conf's own tree (not merged with
  the built-in settings), checks it as it is, merges
  `{ remotes { recipes { NAME = REMOTE } } }` into it with the merge
  the site's layers use (a key keeps its place, so a repository named
  already gets its new remote where it stands; a new one goes last),
  checks it again, writes it whole to shtetl.conf.new through show's
  writer, and renames that over shtetl.conf. A refusal on the way
  leaves shtetl.conf as it was and no new file.
- site.c, the check of remotes.recipes: a repository named
  foundations, containers or systems, the directories of zconfig's own
  recipes, is refused, "invalid name: reserved" (ruled 2026-12-26).
  The names are made from the kinds' names, as facts.c makes them.
- show.c, sh_show_conf: show's writer in a bare variant, one file's
  own tree with no layer's comment (Q-T7's ruling, "a variant that
  prints one file's own settings without the layers' comments"). The
  writer's code is shared; sw_bare only drops the comments.
- daemon.c, act_repo: the verb, a call: the words, zconfig's mount,
  then sh_site_add. Its reply is at once.
- The usage gains "shtetl repo NAME REMOTE"; docs/configuration.md
  says what it does in the recipe repositories' paragraph, and the
  remotes.recipes row the names refused.

## Decisions on the way

- The first version (fa139b0) cloned the repository before switching
  the new shtetl.conf in, held its reply until then, took one request
  at a time, stopped on a Ctrl-C and logged to repos.log. The author,
  told so, ruled (plan 9, 2026-12-26): "Why are we cloning and stuff.
  Just edit the file, or edit a temp file and atomic rename... KEEP IT
  SIMPLE STUPID. yeah just fail those three names." 0be2b83 takes all
  of that out; it is a commit of its own since fa139b0 was pushed. Its
  cells for the clone (RP7 - RP10, RP13, RP14) are retired, not
  renumbered.
- A mistyped remote is now written, and the next foundation build
  stalls at that repository's clone, "NAME: clone: exited 128", until
  the person runs shtetl repo NAME again with the right one, which
  changes it in its place. That is the build's rule for a shtetl.conf
  written by hand, too.
- The file as it is is checked before the repository is merged in.
  The merge replaces a value that is not an object, so a `remotes`
  that is a string, which shtetl.conf's check refuses, would be
  written over unseen (RP4).
- One request at a time needs nothing: the act is one call, made
  before the daemon reads the next request.
- The new file's failure is said under its own name
  ("shtetl.conf.new: why"); a write or rename that fails after it is
  open is said under shtetl.conf's.

## Verification

On the mac:

- check_daemon, check_site, check_show, check_src: ok.
- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0.
- make gate: cstyle ok on 115 files, clean; every changed line within
  80 columns, the docs within 72; ASCII only. xcheck-freebsd: every
  source passes.

The cells are RP1 - RP6, RP11, RP12 and RP15 (family RP,
tests/MATRIX.md), in tests/check_daemon.c's test_repo, called before
the first daemon section's stop, and RP2 at D23 and D24; CS14's
reserved names in tests/check_site.c; and CW10 in tests/check_show.c,
where every recipe the show cells print is also printed bare and
parsed back.

Breaks, each put in alone and the test run, each caught:

| break | caught by |
|-------|-----------|
| the words not counted | RP1 |
| zconfig's mount not checked | RP2 |
| the reserved names not refused | RP3; CS14 |
| one kind's directory left out of them | CS14 |
| shtetl.conf not checked as it is | RP4, a remotes not an object written over |
| shtetl.conf not checked with the repository | RP3 |
| the new file's failure said without its name | RP12 |
| the new file kept after the rename's refusal | RP11 |
| the rename's refusal not said | RP11 |
| a layer's comment written | RP5 |
| a list's comments written | RP5 |
| a blank line before a heredoc | RP5 |
| a repository named already moved to the end | RP6 |
| the bare print losing settings | CW10 |

On shtetl-sys, at 0be2b83:

- make check-freebsd: 25 programs ok, rc=0; make freebsd builds with
  no warning. RP11 is passed over there: ZFS on FreeBSD refuses the
  immutable flag to anyone but root ("Operation not supported"), and
  no other way makes the rename alone fail for a person; the cell runs
  on the mac, and on the box as root.
- Live, zconfig (zroot/s2vm/config, the m6-vm run's stage) first
  snapshotted, the service stopped and the new daemon run by hand:
  `shtetl repo t1 github.com/example/t1` answered 0 at once;
  shtetl.conf was written again with recipes inside the existing
  remotes, after src, its other sections kept; nothing cloned, no new
  file; the facts gave t1 named, not cloned. `shtetl repo containers
  ...`: "shtetl.conf: remotes.recipes.containers: invalid name:
  reserved", 1. Then the daemon stopped, zconfig rolled back to the
  snapshot and the snapshot destroyed, the service started again:
  zconfig, the logs and shtetl status as before.
- Of the first version, on the same box (fa139b0): a real clone and a
  Ctrl-C during one. Neither is shtetl repo's now.

## Gotchas

- A heredoc that holds one line comes back from libucl without its
  final newline, so it is one line and the writer quotes it. The
  test's heredoc has two lines.
- The shtetl command dereferences its listener for a step record; an
  act that tells steps must tell them only to a request with a
  terminal, as the rolls do. shtetl repo tells none now.

## Commits

- fa139b0, ab63e02: the first version and its record.
- 3c5cee2: the ruling, in the plan and the tracker.
- 0be2b83: the setting alone; the three names; tests, matrix, docs.
