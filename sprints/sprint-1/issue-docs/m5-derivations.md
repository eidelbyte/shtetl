# m5-derivations: derived files at the replay's conflicts

## What was built

Plan 7.2 step 3 (Q-D1, ruled 2026-11-29: as built, for now; plan
18), tests/MATRIX.md family E. Built in one night with the owner
asleep and the box down.

1. The reader, src/core/resolution.[ch]: zfs_rebase's resolution, the
   one text of the tool's that shtetl reads, read as the tool reads
   it. Its src/manifest.c zr_resolution_parse was ported step for
   step: zp_readline (a last line with no newline is a line), zp_next
   (blank lines skipped everywhere, comments in the tree and after
   it, not in the header), zp_version, zp_header and zp_named (the six
   keys in order, a name and a guid of at most 20 digits within 64
   bits, strict or permissive-merge, two counts of at most nine
   digits), zp_tree and zr_name_line (the root line, directories
   opened by a trailing slash and closed by "..", the escapes of
   src/vis.c, a name one plain component, conflict N with N not 0,
   drift, the four choices, an action's word refused as one, nothing
   more on a line), zr_tail, zr_finish and zp_repeats (a name twice
   blamed on the earliest repeat, #names and #unanswered held to the
   lines). What the tool refuses is refused in its words, "PATH: line
   N: why". A "-" is answered keep and the file written back in place,
   every other byte as it was read.
2. Where the resolution is: sh_rebase_resolution in the rebase layer
   (src/core/rebase.h), /var/db/zfs_rebase/<the dataset carrying the
   record>/resolution in src/fbsd/rebase.c (zfs_rebase.8 FILES;
   src/run.c rundir_of and make_rundir). That dataset is the result in
   the clone form and onto in the dataset form, a dataset of the new
   version either way; shtetl never passes -o, which would move it.
3. The gate, house.c roll_gate: every replay step, attended or not,
   has a then on zfs_rebase's 1. The resolution is read; a conflict
   line whose path, read against the dataset's tree (the dataset's
   place below the version's root, then the line's path), is a derived
   path of the roll's recipe owes its derivation and is answered keep
   if it is unanswered; the document is written back. With nothing
   left, the run is taken on, `zfs_rebase -c IDENT`, step "replay";
   else an attended roll opens the picker as m5-queue built it; else
   the step fails "replay: exited 1", as W7. A document the reader
   refuses fails the step with the reader's words.
4. The derivations, house.c roll_derive, after the house's own
   datasets (roll_own) and before what the recipe gained: for each
   derivation owed, in the recipe's order, its command once, the first
   derived path owed of that command naming the step ("derivations:
   etc/pwd.db"), as `chroot HEAD /bin/sh -e -c COMMAND` with devfs
   mounted on HEAD/dev before and taken off after, the environment the
   recipe's commands get (commands.c). HEAD is the new version's root
   at its own path, every dataset mounted below it.
5. The roll's recipe is resolved before the replay (roll_recipe, now
   the first step roll_plan adds, run once the copy is mounted), since
   the gates need its derivations; roll_derive adds what roll_recipe's
   second half used to.
6. The fake rebaser (tests/rbfake.c): a run stopping at its conflicts
   writes a resolution below rbfake_runs's directory, the test's
   (rbfake_conflicts) or one conflict over /etc/motd; -c takes it on
   to done only when no line ends in "-"; the picker shows the
   document on the person's terminal and answers every name left with
   the choice it reads (keep, onto or from; the tests' "ok" became
   "keep"); done and --abort take the document away. tests/bin/chroot
   runs the test's own command in the root it is given under
   FAKE_CHROOT=run, so a derived file can be held to its source.

## Decisions beyond the plan and the issue

- Q-D1, ruled as built for now: derivations after the replay, once,
  in a chroot of the whole new version, not at each gate in a chroot
  of the run's private mount as the plan (and the issue's text) said.
  v2 replays each dataset on its own, so the private mount holds one
  dataset: a derived file in var has no /bin/sh there, a source in
  another dataset is not there, and a source answered from is carried
  out only after --continue. Main met two of these: it warned and
  skipped the first (update.c uq_derivs), and kept a marker file
  beside the data for the second (uq_owed, uq_owing), which v2's
  rules forbid.
  After the replay every answer is carried out and every dataset is
  mounted, so the three are one pipeline. The restart question goes
  away: what is owed is the roll's, in memory, and a crash is no
  failure: the next start aborts and destroys the incomplete version
  and the roll runs again, gates and all (W11, Q10). The cost, written
  into Q-D1: the replay's intermediate snapshots hold the old derived
  file beside the merged source; only the update snapshot holds the
  remade one.
- The private mount was found (/var/db/zfs_rebase/<dataset>/mnt,
  zfs_rebase.8 FILES, src/run.c make_rundir) and is not used.
- A resolution the reader refuses is a stall naming the file and the
  fault, "replay: PATH: line N: why", and like every stall in v2 it
  undoes the new version (plan 7.2: "A failure or a conflict in steps
  3 to 7 destroys the new version"; ruled 2026-10-18, answer 7). The
  issue's brief asked for a stall that keeps the new version, on the
  premise that an unattended conflict already stalls without undoing;
  it does not (W7, house.c roll_end), and keeping a version across a
  stall would be a roll taken up again, against the plan's crash rule.
  Main's concern, a person's slip in a hand-edited document, does not
  arise: shtetl reads only what zfs_rebase wrote, before any person
  sees it, and the person answers in the tool's own picker, which
  reads its document back with every refusal --continue makes.
- The header's three names are held to their shape, not to the
  manifest's (the tool's read_resolution, res_input, does that at
  --continue); shtetl reads no manifest and writes the header back as
  it was. A mismatch is the tool's refusal, exit 2, a stall.
- The document is written in place, no temp file: the run stands at
  its gate, and a crash part way is the run's abort at the next start,
  which takes the document away with its directory.
- What owes a derivation: a conflict line on its derived path, any
  choice (a line -m merged, keep, or one the person changes in the
  picker is remade all the same); a drift line does not. The source
  is read by nothing (Q-D1 says so).
- The roll's recipe, the one zconfig resolves now, gives the
  derivations, not the old version's house.conf: "a changed recipe is
  picked up by the next roll" (7.2 step 4). Resolving it before the
  replay also stops a roll whose recipe will not resolve before
  anything is replayed.
- A conflict only on derived paths reaches no person, attended or
  not: shtetl answers it and goes on (m5-queue's gotcha).
- The headless continue carries no -m: nothing is left to merge.
- The unattended stall's words stay "replay: exited 1".

## Verification

- Matrix first (48b2b09): family E, E1 - E16, and Q-D1 asked.
- make check, 21 programs; check_resolution (E1 - E4, 65 checks) new;
  check_hroll E5 - E13 and E15 (E14 maps to W11 and Q10); check_daemon
  D28's fixture now lays the foundation version's foundation.conf,
  the recipe being read before the replay, and its second roll stalls
  lending resolv.conf to a tree the fixture never laid, where it
  stalled reading the recipe before.
- The derived file is held to its source: tests/bin/chroot runs the
  test's `tr a-z A-Z < etc/master.passwd > etc/pwd.db` in the new
  version's tree, and the active version's etc/pwd.db and var's
  db/services.db hold what it made of the sources laid there.
- Mutations, each by hand, each caught, each restored: the gate
  answering nothing (E5: the fake's -c sees a "-", the roll stalls);
  every derivation run, not each command once (E11: three chroots);
  a line's path read without its dataset's place (E9: var's
  /db/services.db not matched, the roll stalls); the attended roll's
  document not written before the picker (E7: the picker shows pwd.db
  unanswered); the reader's repeat check gone (E2).
- gate; xcheck-freebsd.
- Not held on the mac, owed to the box (m5-box; the box was down):
  E16, a real conflict on etc/pwd.db replayed by the real zfs_rebase,
  the reader reading what the installed tool writes and pwd_mkdb run
  in the chroot; E10's content, the derivation reading the source as
  from placed it (the fake makes no content); the picker showing
  derived lines answered keep, by hand.

## Gotchas for the next issues

- A real zfs_rebase run whose document comes out complete (-m merged
  every conflict) goes on to done itself, exit 0; the gate meets exit
  1 only with something left, and goes on itself when shtetl's keeps
  complete it.
- A resolution's paths are the dataset's own tree. The version's path
  is the dataset's place below the root and then the line's, because
  roll_place inherits every mountpoint and a recipe cannot set one
  (sh_syn_prop refuses the property).
- The replay's intermediate snapshots hold stale derived files (Q-D1):
  the next roll's replay meets them, and its own end remakes the file.
- FAKE_CHROOT=run runs the test's command on the host, in the root it
  names: only commands that write below it.
- m5-box: an attended roll whose conflicts are all derived opens no
  picker; one with others shows the derived lines answered keep.

## Owed

- m5-box: E16; E10's content; the picker by hand with a derived
  conflict beside another.
- Nothing for Q-D1, ruled 2026-11-29 (plan 18): as built until
  zfs_rebase has --recursive and --continue --partial; then the
  derived file is remade at each step's gate (sprints/future-work.md).

## Commits

48b2b09 (matrix, Q-D1), 3d47ad0 (the reader), 80f5a5e (the gate and
the derivations), and this worklog's.
