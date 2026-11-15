# A resolution that does not read pauses (worklog)

Issue fix-gate-document. A PROPOSAL for the owner to rule on:
planning.md 7's rule, a failure puts everything back, is what the code
did, and this narrows it for one case. The matrix came first
(04360a2): W9, G7 - G9. The fix is 74d2ca4.

## What was wrong

A pause at a conflicts gate says "answer PATH, then shtetl update
--continue X", and the person edits the resolution by hand.
sh_res_read refuses exactly what a hand gets wrong: a misspelled
choice ("not a resolution's line"), an #unanswered that no longer
matches the lines, a tree that does not close, a last line with no
newline. uq_gate called it three times and returned -1 on any refusal;
uq_replay passed that up, and sh_update_run's fail ran uq_undo: every
open rebase aborted, the staging tree destroyed, X started again. A
typo in the one file the pause named lost every step replayed and
every answer given. uq_owing read the same document the same way.

## What was built

- sh_res_read (src/core/rebase.c) tells the two kinds of refusal
  apart: 1 for a file that is there but no resolution (every grammar
  refusal, and rs_lines' last line with no end), -1 for one not read
  (fopen failing, no memory). The messages are as they were. Every
  other caller tests != 0 and is unchanged.
- uq_resread (src/core/update.c) reads the document into a memory
  sink, as rb_run and kc_close catch messages. On 1 it writes the
  pause, "IDENT, step K of N: <the reader's words>: mend it, then
  shtetl update --continue X", and returns 1; the reader's words carry
  the file, the line where there is one, and what is wrong, and none
  of it reaches c_err, so a pause counts no error. On -1 the words go
  to c_err as before.
- uq_gate's three reads and uq_owing's go through it, each returning
  what it returns. Nothing else in uq_gate moved.
- The fake rebaser: rbfake_document, a start's document changed once
  it stops at the gate (a tool's document shtetl may not read), after
  its -m. Its own read after the picker goes to /dev/null rather than
  the caller's sink: the real tool's -i has the terminal, so its words
  never reach shtetl's error count, and the fake's had made a pause
  look like an error.

## Decisions beyond the plan (PROPOSAL)

- One rule wherever the update reads the document: at a start's gate
  (the tool wrote it a moment before and nobody has edited it), on
  --continue, after the picker, before the derivations, and in
  uq_owing after done. The first read at a start's gate could have
  stayed a hard failure, since no hand has touched it; it pauses too.
  A document of the tool's that shtetl cannot read is a disagreement
  between the two readers, which giving up does not mend either, and
  the pause names the file and the fault, so a person can tell it from
  a slip of their own and --abort in one command. The same code path
  serves a start's gate and --continue, so a second rule would have
  needed a flag through uq_gate's callers.
- A document not there stays a failure, given up as before. There is
  nothing to mend: the pause would have to tell the person to write
  the tool's document from nothing. zfs_rebase itself refuses to go on
  without it (run.c, no_resolution: "the run wrote it beside the
  manifest and IDENT cannot go on without it", exit 2); only its
  --restart writes the skeleton again, which shtetl does not run, and
  which throws the step's answers away anyway. fopen failing for
  another reason and running out of memory are the system's, not the
  text's, and fail too.
- On a terminal, a document that does not read pauses before the
  picker rather than opening it: the tool's own read refuses the same
  document (run.c reread_skeleton and read_resolution, exit 2), so the
  picker could not take it.
- The pause names the step as the other pauses do ("step K of N"),
  without "at conflicts": in uq_owing the step is done.

## Verification

- check_rebase W9: each grammar refusal returns 1 with its words, the
  last line with no end among them; a file not there returns -1,
  "nope: No such file or directory".
- check_update G7: a gate at var's step 2, paused; each of the four
  slips written into the document, then --continue: exit 1, the pause
  word for word (the file, :10 for the misspelled choice), c_err
  empty, the document byte for byte, the staging tree as text (each
  dataset's zfs_rebase:phase, mount and snapshots) the same, no call
  of the tool, X and X-staging stopped, the from-save's mark. Put
  back, answered, --continue: done.
- G8: rbfake_document spoiling the tool's document at a start's gate
  (paused, no --continue run, mended and done); a picker that leaves
  the document spoiled on a terminal (paused after its one -i call,
  mended, the picker answering, done); a derivation owed after done
  failing, then the document spoiled: --continue pauses in uq_owing
  with no chroot run and the marker kept, then mended runs it where
  placed and removes the marker.
- G9: the document removed, --continue: -1, the file and "No such
  file or directory", given up, X-staging gone, x running.

Mutations, each caught and put back:

1. uq_resread treating every refusal as -1 (the old behaviour):
   G7's first --continue gives up instead of pausing.
2. sh_res_read reporting into c_err instead of the memory sink: the
   pause loses the reader's words, G7's pause check fails.
3. uq_owing returning -1 on a document that does not read: G8's owed
   derivation gives up.
4. the picker's read returning -1: G8's terminal case gives up.
5. rs_lines returning 1 for a file not there: W9 fails.
6. sh_res_read returning -1 for a tree that does not close: W9 fails.
7. the pause dropping the reader's words for the bare path: G7's
   pause check fails.

Mutations 5 and 6 stop the run at check_rebase, before check_update.

make check (check_update 1987 checks, check_rebase 103), make gate,
make xcheck.

## Found on the way, not changed

- zfs_rebase reads a last line with no newline (manifest.c,
  zp_readline); shtetl refuses it. An editor that drops the final
  newline now pauses the update, "its last line has no end", where the
  tool would go on. Accepting it in rs_lines would be one line, but it
  is a change to the grammar shtetl holds, for the owner.
- shtetl's reader skips the header lines #base, #from and #onto; the
  tool checks them by name and guid at --continue (run.c,
  read_resolution, res_input). A hand that mangles one passes shtetl's
  read, and the tool refuses the --continue, exit 2, which uq_gate
  still gives up ("zfs_rebase --continue refused"). A refusal of the
  tool's at a gate touches nothing, so it could pause the same way;
  that is the same question for another exit, left for a ruling.
- uq_gate tests the picker's --continue only for < 0: a refusal (2) or
  failure (3) there is passed over, and the document is read again.
  With this change a picker that leaves a document the tool refused
  pauses on shtetl's read, which is the outcome wanted; the exit
  itself is still unread.
- The cell numbers W9 and G7 - G9 are new: a branch adding cells to
  families W or G at the same time would collide on the numbers.

## The box (owed)

Nothing here has met the real tool. Owed: on the box, an update paused
at a gate (build.sh's U9 pause, shbab's edit), its resolution
mis-edited by hand, --continue paused with the file, line and fault,
the staging tree still there; mended, --continue to done. Also worth
seeing there: the real picker's exit when it meets a document it
refuses, and a missing document still giving the update up.
