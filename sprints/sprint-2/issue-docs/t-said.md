# t-said: what the picker's step says, the house log's

## What was built and why

Q-T9 found that after Ctrl-C at the picker inside the TUI,
zfs_rebase's last lines stepped right across the shell's screen: the
picker puts back the modes it found, the TUI's curses modes, in which
a newline is no return, and zfs_rebase then writes its lines on the
terminal. The author ruled on 2026-12-26 (plan 9) that one program
owns the terminal at a time and shtetl says the rest: "the problem
we're tryign to avoid is render-smashing".

zfs_rebase already writes every line of a run to standard error,
its account, its refusals and the picker's; only its dry run writes
the manifest to standard output, and shtetl never asks for one. The
picker draws on standard input and output alone, its signal handlers'
restores included (src/plugins/picker/screen.c: newterm(termname,
stdout, stdin), write(STDOUT_FILENO, ...)), and neither checks that
standard error is a terminal. So the change is shtetl's alone:

- src/core/job.c: every child's standard error is the job's pipe. A
  step on a person's terminal keeps it for its standard input and
  output only. The pipe is made for every step, so the terminal's
  special cases in job_spawn, job_exited and sh_job_stop are gone,
  and the two `j_fd >= 0` tests, which a child under way always
  passed now, with them.
- The why of a step on a terminal is the last line it wrote, as a
  forked call's is: what it said was the person's to read before, and
  shtetl now says it for it. A stall reads, for example, "picker:
  zfs_rebase: 1 of 1 name unanswered in the resolution PATH", where it
  read "picker: exited 1". A program off a terminal is still said by
  its status; its words are in the log.
- The person's terminal is sent as two descriptors, input and output
  (src/core/command.c, daemon.c, daemon.h, house.h, house.c, main.c,
  tui/main.c): the daemon would have closed the third unused.
- src/tui/screen.c: the take-back's entry of the alternate screen
  before endwin (t-box, 4e033a6) is undone. It kept the cursor below
  the lines zfs_rebase left on the normal screen; there are none now,
  and endwin's exit of the alternate screen puts the cursor back where
  the picker left it, which is where it began. The take-back is
  t-handoff's again, endwin and the by-hand alternate screen after.
  t-box's other change, the signal raised after the take-back, stays.

zfs_rebase is not changed, and -qq stays as ruled on 2026-11-14:
without it the hints would tell the log's reader to run zfs_rebase
by hand.

## Decisions

- The last line, not the first, is the why. When the picker is
  stopped, zfs_rebase writes the cause ("stopped by SIGTERM while the
  editor ran") and then where the run stands ("the resolution PATH
  stands at the conflicts gate"); the stall says the second. The
  person stopped it, so they know the cause, and the log has both.
  Picking a line by what it says would be parsing zfs_rebase's text.
- The TUI's bar shows the reason cut at the window's edge; at 80
  columns the resolution's path is past it. The command's reply has
  it whole, and the log.
- The fake rebaser says, where a gate stands, as zfs_rebase does,
  that the conflicts are unresolved and then how many names are
  unanswered and where, on standard error; its refusals moved there
  from standard output, as zfs_rebase's are. Its "exited N" stays on standard output: off a
  terminal that is the job's, so a step is said by its status as a
  program's is; on one it is the terminal's, and the step is said by
  its last line on standard error, as a program's is. Without the
  words, an unanswered picker's stall would have read "picker: " and
  nothing.

## Verification

- make check, 25 programs, passes; the gate is clean; the FreeBSD
  cross-check passes.
- J19 (check_job): the child's error logged and not on the terminal,
  a forked call's and a program's failure said by its last line.
  D28 (check_daemon): the picker's refusal for no TERM is the stall's
  why. Q14 (check_hroll): an unanswered picker's stall is
  zfs_rebase's last line. TA11's reply (check_tui) is that stall, cut
  at the bar's edge. HO8 is the new cell; J19, D28, Q14, W19, TA15
  and HO4 are amended.
- Mutations: the terminal step's error left off the pipe fails J19
  (the line not logged) and D28; the why said by status again fails
  J19 (the program's failure).
- The box: tests/box/build.sh passed on shtetl-dev at f455fbe, 243
  ok and 0 failed (tests/box/results/build-20261226T180049Z.log); the
  three checks past t-box's 240 are the new ones reading the house
  log. W19: E10's attended roll from the shell leaves none of
  zfs_rebase's lines on the terminal, and s2app's log holds its words
  at the picker, the rebased tree among them, none of them advice.
  TA15: the shell's screen after the TUI is the shell's own lines
  alone, and the log holds the picker's words. HO4: after Ctrl-C the
  shell's screen is the same, nothing stepped; the stall is
  zfs_rebase's last line, "picker: zfs_rebase: the resolution
  /var/db/zfs_rebase/.../resolution stands at the conflicts gate",
  and the log holds "zfs_rebase: stopped by SIGTERM while the editor
  ran" above it. The log is ASCII.
- Not run: the same on shtetl-sys, whose terminal half ran for t-box;
  the change is to the job runner, which the box run drives whole.

## Commits

- f455fbe t-said: the picker step's words the house log's
- this worklog's verification, the run's log and the tracker, in the
  commit after it

## Gotchas

- `make -s build/check_job` builds nothing new: the test programs are
  built by `make unit`, which takes `TESTS="check_job"` to run one.
- A backslash-newline inside single quotes is literal in sh; a long
  grep pattern goes in a variable.
