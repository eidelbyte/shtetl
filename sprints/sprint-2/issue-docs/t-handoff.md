# t-handoff: the update, and the terminal handed to the picker

## What was built

The update from the TUI (plan 5, Q-T3 ruled (b)): u rolls a house
onto the next version waiting, as an attended roll, and the TUI draws
the roll's steps as the daemon tells them. When the replay stops at
its conflicts, zfs_rebase's picker runs on the person's terminal and
the TUI touches nothing until the next record.

- The wire. Two record kinds, SH_WIRE_STEP ('s') and SH_WIRE_HAND
  ('h'), each holding a step's name. On an attended roll's
  connection the daemon sends one as each step of the roll begins:
  HAND for the step that runs on the person's terminal, the picker,
  and STEP for every other. The reply comes after them, as before.
- The job. struct sh_job has a listener, j_begun and j_barg, told in
  job_next as each step begins, with its name and its sp_term.
  sh_job_init clears it, so only a job that sets it has one.
- The roll. struct sh_hattend gains ha_step. roll_job() in house.c
  makes the roll's job ready and, where the roll has a person, sets
  the job's listener to the person's ha_step. It is used for the
  roll's job, for outer space's entry, and for the undoing after a
  failure, so the undoing's steps are told too.
- The daemon. house_roll() sets ha_step to held_step(), which puts the
  record into the connection's output and watches it for writing.
  writable() no longer hangs up a connection whose reply is held: it
  lets go of what it wrote, or of what the socket refused when the
  person has gone, and waits for the roll's end (held_done).
- The command. sh_command() takes a struct sh_person in place of the
  three descriptors: the descriptors, a listener for the steps
  (pe_step and pe_arg), and pe_sig, the signal that half-closed the
  request, or 0. The shtetl command passes no listener, so it drops
  the steps and prints the reply alone, as before.
- The TUI's key. u on a house asks "update H?" in the key bar, and y
  sends roll H. On the system the host runs it warns first: "update S
  through outer space? this session ends; a conflict stalls it". u is
  first in both key bars. To keep the details bar within 80 columns,
  "up/dn version" became "up/dn".
- The TUI's requests. main.c sends every request from the person's
  terminal, descriptors 0, 1 and 2, as the shtetl command does from
  one. Only a roll's request is attended, so only a roll tells steps.
  frame() draws the page, which the loop and the step listener share.
- The steps drawn. stepped() is the TUI's listener. A STEP record
  says "shtetl roll H: STEP" in the key bar (tv_step in page.c) and
  draws the page. A HAND record marks the terminal as the picker's,
  and nothing is drawn. The TUI reads no key during the whole
  request, since it waits inside sh_command.
- The screen taken back. At the next record, or at the reply, the
  TUI calls tv_screen_back(): endwin(), and ALT_ON again where the TUI
  took the alternate screen by hand. The next refresh comes back as
  from a shell: ncurses puts back its modes and its keypad, enters
  the alternate screen (smcup) and repaints the whole screen
  (tty_update.c, ewSuspend, _nc_mvcur_resume and _nc_screen_resume).
- The signal. A SIGINT, SIGTERM or SIGHUP while a request waits
  half-closes it, as for the shtetl command: the picker ends and the
  roll goes on unattended. Once the reply is in, the TUI raises the
  signal again, and its own handler puts the terminal back and ends
  it, as the signal would have outside a request.

## Decisions on the way

- One record per step, its kind saying where the step runs. The plan
  speaks of "a record as each step of the roll begins ... and a
  record when the step just begun runs on the person's terminal".
  Sent as two records, a STEP then a HAND for the picker, the TUI
  would draw the picker's STEP and then learn that the picker has
  the terminal, and the draw could land on the picker's screen. With
  HAND in STEP's place, the TUI never draws for the picker's step.
- The undoing's steps are told. A roll refused before its update
  snapshot is undone by a second job (roll_end). That job is the
  roll's too, so its steps go to the person as well: stall, the
  start's steps, abort and undo.
- The held reply is marked before the roll begins. A system's roll
  whose save is refused ends inside sh_house_roll: every step of its
  undoing is a call, so undo_end tells the person before
  sh_house_roll returns. house_roll used to set c_held after that
  return, which left c_held set on a connection whose reply was
  already framed. That did no harm while writable() hung up on every
  complete write. Now writable() keeps a held connection open, so the
  stale mark would have left it open for ever. house_roll therefore
  sets c_held before the roll and clears it on a refusal; held_done
  clears it at the end. act() now judges a held reply by the act's -1
  and not by c_held, which a roll that ended at once has already
  cleared. HO5 covers this, and its break (c_held set after the roll,
  as before) leaves the connection open past the test's 10 s.
- The person's struct replaces the descriptors. The TUI needs two
  things the shtetl command does not: the steps, and the signal that
  half-closed its request. A struct for the person at the terminal
  holds both with the descriptors, so sh_command keeps one parameter
  for the terminal. The command keeps its behaviour: Q15 says it
  prints the stall and exits 1, so sh_command reports the signal and
  does not raise it itself.
- The TUI ends on a signal caught during a request, after the reply.
  Ctrl-C outside a request ends the TUI. During a roll it first ends
  the picker through the half-close, as for the command, and the TUI
  ends once the reply is in, so the picker has put the terminal's
  modes back first. Without the raise, a SIGTERM or SIGHUP during a
  roll would be lost, and after a hang-up the TUI would run on with
  no terminal.
- Every request goes from the terminal, not only the roll. The shtetl
  command sends its terminal with every request it makes from one,
  and the daemon lets go of descriptors that no act takes (D26). The
  TUI does the same, so main.c has no branch for the roll. The cost
  is three descriptors passed and closed, and one tcsetattr of the
  same modes, every two seconds.
- u is asked of a house, not only where the UPDATE badge shows. The
  plan says "u on a house with an UPDATE badge asks first". page.c's
  rule for acts is to ask them of whatever is on the band and let the
  daemon refuse, so u on a house with nothing waiting is asked, sent,
  and the daemon's "H: up to date" is said. u on a foundation asks
  nothing, because roll F is a foundation's roll, another act.
- The question does not name the version. The daemon picks the oldest
  version waiting when it rolls; the details pane lists what waits.
  The outer-space warning needs the bar's room: at 80 columns it fits
  whole for a name of five letters, and a longer name cuts its last
  words, with y/n kept.
- No facts asked during a roll. The page keeps the facts it had when
  the roll was sent, so the house's row shows its state from before
  the roll until the reply, and the key bar says the step. Asking the
  facts at each step would nest a request inside the roll's, under
  sh_command's signal handlers, for a row the reply refreshes anyway.
- This follows plan 5 and not my own tracker note from t-houses,
  which said to end curses before sending and start it again after.
  The plan explains why that cannot be made safe: a record sent as the
  picker starts races it. The TUI keeps curses and takes the screen
  back after.

## Verification

On the mac:

- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0.
- make gate: cstyle clean on 115 files. tools/xcheck-freebsd.sh: every
  source passes.
- Each new cell was checked by breaking the code it covers:

| break | caught by |
|-------|-----------|
| c_held set after the roll, as before | HO5: the connection is not closed within 10 s |
| act() judging the held reply by c_held | HO5: the records are not the steps and one reply |
| no step told (job_next's call skipped) | HO1 |
| the undoing's job made with sh_job_init, no listener | HO1 |
| the picker sent as STEP | HO2 |
| sh_command calling a listener it does not have | HO3: the command's child dies |
| pe_sig left 0 | HO4 |
| writable() hanging up a held connection | Q13: the command is not told the stall |
| u asked of a foundation | TA14 |
| no outer-space warning | TA13 |
| the step left out of the bar | TA12 |
| u missing from the key bar | TV cells comparing the bar |

On shtetl-sys, at bfc24ee:

- make check-freebsd: 25 programs ok, rc=0. make freebsd built shtetl
  and shtetl-tui with no warning.
- The TUI live, under tmux at 80 by 24 in C.UTF-8, with a daemon of
  this commit in the service's place:
  - The key bar read " u update  s save  f freeze  a activate  enter
    details  1-3 pages  q quit".
  - u on the foundation box asked nothing. u on s2sys asked "update
    s2sys?  y/n", without the outer-space warning, since the host
    runs zroot/ROOT/default and not s2sys. n let it go.
  - In s2sys's details pane the bar read " up/dn  u update  s save  f
    freeze  r restore  a activate  esc back  q quit", and u asked the
    same question there.
  - s and y gave "save s2sys: done", the request sent with the
    terminal, and snapshots @2026-12-26T01_01_20Z-save appeared.
  - The daemon held 14 descriptors before and after several facts
    requests, each sent with the terminal's three: none kept.
  - Ctrl-C ended the TUI with exit status 130, its death by SIGINT,
    and the pane came back clean.
  - The shtetl command from a terminal printed status as before, exit
    0.
- My mistake on the way: I sent `shtetl roll nosuch` from that
  terminal, meaning a refusal, but roll of an unknown name is a
  foundation's first roll. It stalled at its recipe and ran its
  clean-up, which put the build space's src checkout back at HEAD. It
  made no dataset, and I removed the log it left,
  /var/log/shtetl/nosuch.log. The service started again knows no such
  foundation.
- Cleaned up: my daemon stopped, the tmux servers killed, and the
  service started again.

Deferred:

- TA15, the hand-off itself on a real terminal: a container's roll
  whose replay stops at its conflicts, the picker drawing alone and
  the TUI taking the screen back. The box has no container with a
  version waiting, and a roll of s2sys there must not be done. This
  is t-box's, with a container of its own, as the plan says.
- HO4's TUI side, the TUI ending after a signal caught during a roll,
  goes with TA15 in t-box.

## Gotchas

- The picker ends on the normal screen. Its after-endwin lines, its
  queue of messages, are printed there, under the TUI's alternate
  screen, so they are in the person's scrollback after the TUI ends.
  Where the cursor sits on the normal screen after two programs have
  each saved and restored it is up to the terminal. t-box should
  look at both on a real terminal.
- SIGWINCH goes to the terminal's foreground group, which is the TUI.
  The picker runs in the daemon's session and gets none, so a resize
  while the picker runs is not seen by the picker. The TUI's ncurses
  notes it, and the TUI's next draw takes the new size.
- Keys pressed during a roll's steps wait in the terminal's input.
  The picker reads them if it runs, and the TUI reads them after the
  reply if it does not. The shtetl command has the same type-ahead.
- In zsh, `rm -f build/tui_*.o` with no such files is an error that
  ends a `&&` chain; the first make check of this issue never ran
  because of it.

## Commits

- bfc24ee t-handoff: the update, its steps, and the picker's turn
- this worklog and the tracker, in the commit after it

## After t-box

The box run answered the first gotcha above. Under tmux, the picker's
exit of the alternate screen puts the cursor back where the TUI began,
and its last lines are printed there, on the normal screen. The TUI's
endwin at the take-back then left the alternate screen a second time,
and the terminal put the cursor back where the TUI began once more, so
the shell's next line was written over the picker's first. After C-c at
the picker, the box showed "tui-exit 130" over "zfs_rebase: " in
"zfs_rebase: stopped by SIGTERM while the editor ran". tv_screen_back
now enters the alternate screen first, which saves the cursor below the
picker's lines, flushing stdout after it since putp writes through
stdio, and then calls endwin; a signal held through a request is raised
after the take-back, not before. The TUI does not leave the alternate
screen at the HAND record instead: the picker starts in the daemon at
the same time, and the two switches would race. Commit 4e033a6; the
box's check of it is t-box's.
