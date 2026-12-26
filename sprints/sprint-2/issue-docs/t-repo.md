# t-repo: shtetl repo NAME REMOTE

## What was built

A new verb, `shtetl repo NAME REMOTE` (plan 4; Q-T5, Q-T7), which
adds a recipe repository: it clones REMOTE into zconfig/NAME and
names it under `remotes.recipes` in shtetl.conf. The TUI's page 2
(t-recipes) sends it from its field for a new repository.

- site.c, sh_site_add: reads shtetl.conf's own tree (not merged with
  the built-in settings), checks it as it is, merges
  `{ remotes { recipes { NAME = REMOTE } } }` into it with the merge
  the site's layers use (a key keeps its place, so a repository
  already named gets its new remote where it stands; a new one goes
  last), checks it again, and writes it whole to a new file of
  zconfig, shtetl.conf.new, through show's writer.
- show.c, sh_show_conf: show's writer in a bare variant, one file's
  own tree with no layer's comment (Q-T7's ruling, "a variant that
  prints one file's own settings without the layers' comments"). The
  writer's code is shared; sw_bare only drops the comments.
- src.c, sh_src_clone: one recipe repository cloned as a job step,
  "NAME: clone". sh_src_recipes, the foundation build's clone of the
  repositories missing, now calls it, so the two clone by one rule
  (the remote through sh_src_url, the directory zconfig/NAME).
- daemon.c, act_repo: the verb. Refused at once, with nothing
  written, where zconfig is not mounted, where another repository is
  being added ("NAME: adding", the one under way), where repos.log
  will not open, and where sh_site_add refuses. Otherwise a job of two
  steps: the clone, then the switch, a rename of shtetl.conf.new over
  shtetl.conf. Its end drops the new file where the job failed. The
  reply is held until the end; the steps are told meanwhile where the
  request came from a terminal.
- The connection's held reply is no longer an attended roll's alone.
  struct conn's c_held was the house whose roll held the reply; it is
  now what to tell when the person goes, with its argument: the roll's
  sh_house_hangup (through roll_gone, for its type), or the
  repository's repo_gone, which stops the clone.
- The daemon's stop: a repository under way has its job stopped and
  its new file dropped.
- The usage gains "shtetl repo NAME REMOTE"; docs/configuration.md
  says what it does in the recipe repositories' paragraph and the
  remotes.recipes row.

## Decisions on the way

- The clone first, the settings last, against the order the plan's
  tracker text gave ("the whole file written again ... then cloned at
  once"). With the setting written first, a clone that fails, a
  mistyped remote above all, would leave shtetl.conf naming a
  repository that is not there; every foundation build then tries to
  clone it (sh_src_recipes) and stalls at that step, until the person
  edits shtetl.conf by hand. With the clone first, the rename is the
  one switch and the last step (CLAUDE.md, "write new, switch once"):
  a clone that fails changes nothing, and git takes back what it had
  fetched. The new file is written before the clone, so its likelier
  failure (no space) comes before anything is cloned.
- The person going stops the act. An attended roll goes on without
  its person; this act has changed nothing until its switch, so
  stopping it loses nothing, and a Ctrl-C means stop. The clone is
  sent SIGTERM; git removes the directory it was cloning into.
- One at a time. Two at once would each write shtetl.conf.new from
  the same shtetl.conf, and the second switch would drop the first's
  repository.
- The log is /var/log/shtetl/repos.log, appended, a "# NAME: clone"
  line before git's words, as every job's log has. A failed clone's
  reply is the step and its status ("NAME: clone: exited 128"), as a
  stalled build's is; git's own words are in the log. repos.log is
  opened before the checks, so a refused request may leave it there,
  empty: an empty log is no state, and opening it later would need
  the new file taken back on its failure.
- The file as it is is checked before the repository is merged in.
  The merge replaces a value that is not an object, so a `remotes`
  that is a string, which shtetl.conf's check refuses, would be
  written over unseen (RP4).
- A request that brought no terminal gets the held reply too, and no
  steps: the shtetl command takes steps only where it was given a
  listener, and from a script it has none.

## Findings (no branch added)

- The switch refused after the clone has been made leaves the clone,
  a directory of zconfig that shtetl.conf does not name (RP11).
  Nothing reads it, but a second `shtetl repo NAME` is then refused by
  git ("already exists") until the person removes it. Taking it back
  would mean a recursive removal in the daemon, for a rename in one
  directory that has just been written to; CLAUDE.md asks before such
  a branch is added, so it is not.
- A repository named foundations, containers or systems passes the
  name rule (sh_syn_name). Cloned, it would sit where zconfig's top
  keeps its recipes of that kind; where the top has that directory,
  git refuses it. This was so before t-repo for a shtetl.conf written
  by hand; the rule for a repository's name is shtetl.conf's check,
  and it is not changed here.
- A person editing shtetl.conf by hand while a clone is under way has
  that edit written over at the switch, which writes what was read
  before the clone.
- A daemon killed with SIGKILL mid-clone leaves shtetl.conf.new; the
  next `shtetl repo` writes over it. Nothing reads it.

## Verification

On the mac:

- check_daemon, check_show, check_src, check_site: ok.
- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0.
- make gate: cstyle ok on 115 files, clean; every changed line within
  80 columns, the docs within 72; ASCII only. xcheck-freebsd: every
  source passes.

The cells are RP1 to RP14 (family RP, tests/MATRIX.md), in
tests/check_daemon.c's test_repo, called before the first daemon
section's stop, and RP2 at D23 and D24; and CW10 in
tests/check_show.c, where every recipe the show cells print is also
printed bare and parsed back. RP15, a remote given as a host and a
path, is deferred to t-box: the tests reach no network.

The test's git is a wrapper main writes into the scratch directory
and puts first on the PATH: it waits while the file hold is there,
then runs the git the PATH has. With it, a clone is caught under way
for the cells of a second request, the person going, the switch
refused and the daemon stopping. HOME is the scratch directory, so the
person's git configuration plays no part.

Breaks, each put in alone and the test run:

| break | caught by |
|-------|-----------|
| the words not counted (fewer than three refused, more taken) | RP1 |
| zconfig's mount not checked | RP2 |
| shtetl.conf not checked as it is | RP4, a remotes not an object written over |
| shtetl.conf not checked with the repository | RP3 |
| no step told from a terminal | RP5 |
| steps told to a request with no terminal | RP8: the command, which has no listener, crashes |
| a layer's comment written | RP5 |
| a list's comments written | RP5 |
| a blank line before a heredoc | RP5 |
| the switch before the clone | RP8: shtetl.conf changed by a clone that failed |
| the new file kept after a failure | RP8 |
| no one-at-a-time refusal | RP9, in 10 s |
| the person going ignored | RP10 |
| the switch's refusal not said | RP11 |
| the new file kept at the daemon's stop | RP13 |
| the build's clone rule turned over | check_src GR3 |
| the bare print losing settings | CW10 |

Three breaks were first written so that they did not compile, and
were written again. The busy break first hung the test (the second
request waited on a clone held for ever); requests sent by hand now
read their reply in 10 s, and the test's exit lets go of the hold.

On shtetl-sys, at fa139b0:

- make check-freebsd: 25 programs ok, rc=0; make freebsd builds with
  no warning.
- Live, zconfig (zroot/s2vm/config, the m6-vm run's stage) first
  snapshotted, the service stopped and the new daemon run by hand:
  - `shtetl repo t1 file:///home/claude/up-t1`, a repository made in
    the home directory: 0; cloned; shtetl.conf written again with
    recipes inside the existing remotes, after src, its other
    sections kept; the facts gave t1 cloned and its recipe t1web in
    t1, not made.
  - A remote git cannot read: "t2: clone: exited 128", 1, no t2, git's
    words in /var/log/shtetl/repos.log. t1 again: git's "already
    exists", 1. A name with a dot: the check's words, 1.
  - From a terminal in tmux, `shtetl repo t3
    https://git.freebsd.org/src.git`, and Ctrl-C six seconds in, with
    t3 and shtetl.conf.new there: "t3: clone: killed by signal 15",
    1; t3 gone (git's own clean-up, on FreeBSD), the new file gone,
    shtetl.conf the same to its md5, no git left running.
  - Then the daemon stopped, zconfig rolled back to the snapshot and
    the snapshot destroyed, repos.log and the test's repository
    removed, the service started again: zconfig, the logs and
    shtetl status as before.
- The command's exit status after Ctrl-C is the reply's, 1, not
  130: the shtetl command does not raise the signal it was sent, as
  for an attended roll. The TUI raises it (t-handoff).

## Gotchas

- The shtetl command dereferences its listener for a step record; a
  request with no terminal must get no steps (the daemon's rule, as
  for rolls), or the command crashes.
- A heredoc that holds one line comes back from libucl without its
  final newline, so it is one line and the writer quotes it. The
  test's heredoc has two lines.
- check_daemon's daemon must not restart before N15 counts the jail
  starts in the fake's log; test_repo, which restarts it, runs just
  before the first section's own stop.

## Commits

- Code, tests, matrix and docs: fa139b0.
