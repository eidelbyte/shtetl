# t-box: the TUI on the box

## What was built

tests/box/tui.sh, the box run's last stage. tests/box/build.sh
sources it and calls it after the conflicts stage, when the daemon is
up on s2box with box idle and s2web, s2app and s2php active, s2php
requiring s2app's www. The TUI runs as a person runs it: in a window
of the run's own tmux server, under a shell that prints the
terminal's modes (stty -g) before and after it, and its exit status.
Keys are sent to the window, and the window is read back, with its
attributes where colors are checked. In order:

- Where it cannot start (TV20): standard input not a terminal, no
  TERM, a TERM terminfo does not know, a window of 79 by 24. Each
  gives its one line, exit 1, the modes as they were, and nothing
  else on the screen.
- Started and quit (TV19): page 1 on the alternate screen, box's row
  first, the band on color 8, a CURRENT badge black on green, the key
  bar reversed; after q, exit 0, the same modes, and the shell's
  screen back with none of the TUI's.
- Each page against the machine (TV67, new): page 1's names are box
  and then the houses as `shtetl status` lists them; page 2's recipes
  are the ones `shtetl facts` lists, in its order; page 3's spaces on
  the run's pool are the ones ZFS holds, each at its root.
- Three terminals (TV25): under TERM=xterm, eight colors, the band
  reversed and the badges black on their colors; under TERM=vt100,
  no colors, the band reversed and a badge reversed and bold.
- UTF-8 and the C locale (TV37): a running jail's diamond, the tree's
  line and a full beam bar, then *, |, ` and # in the C locale; enter
  opens box's details and a lone esc closes them within 200
  milliseconds.
- Resized (TV21) to 120 by 40, drawn again 120 wide; to 70 by 24, the
  floor's line, exit 1, the same modes.
- Signalled (TV22): SIGTERM gives 143 and C-c 130, the modes the same
  each time. Hung up (TV24): the window killed, no shtetl-tui is
  left.
- The daemon stopped under it and started again (TV23): daemon down
  within three seconds with the rows kept; daemon up within three
  seconds of service's return.
- Page 2's add box (TV49): backspace, C-h and DEL each take one
  character back, and a paste arrives as typed; esc closes the box
  with shtetl.conf unchanged.
- Acts from page 1 (TA9): s on s2web asks, and y saves it, a new
  snapshot and "save s2web: done" in the bar; a on s2web asks, and y
  is refused with the command's own words, "s2web: not a system"; f
  on s2app asks, and y freezes it.
- An update through the picker (TA15): box is rolled with operator's
  line changed again, which s2app's master.passwd conflicts with,
  and s2app, frozen, is held. In a 160 by 50 window in the C locale,
  u on s2app asks "update s2app?", y shows the roll's steps in the
  bar, and then the picker is alone on the terminal. It is answered
  from s2app's version and written; the TUI takes the screen back,
  s2app is active on box's newest version, and the bar says the
  reply. After q, the shell's screen has the picker's last line whole
  and the shell's next line below it.
- The graphs on a real terminal (TV66, new): page 1's graph has the
  edge from s2app's row to its www, read-only in s2php; page 3's
  graph has run/data/s2app/www under the run with both houses that
  mount it; page 3's list has s2php read-only under SEEN BY.
- C-c at the picker (HO4): box rolled once more, s2app frozen, u and
  y, and C-c once the picker is up. The picker ends, the roll goes on
  without it and stalls, and once the reply is in the TUI ends with
  130 and the modes as they were, the picker's two last lines whole
  and the shell's next line below them. s2app is stalled, with no
  clone and no run of zfs_rebase left.
- Page 2's requests (TA22): enter on foundations/box shows the text
  `shtetl show` prints; c on containers/s2tui opens the create box,
  and enter makes s2tui on box, active, its jail up; a repository
  added through the add box is written to shtetl.conf and listed, not
  cloned; the name containers is refused with the command's words and
  shtetl.conf is unchanged.

build.sh's take-down now also stops s2tui's jail and removes its
block.

## Decisions on the way

- Its own file, sourced. The tracker names tests/box/tui.sh. It uses
  build.sh's helpers (cell, x, tm, recipe, ask, house_settled,
  stalled, beamed) and its pool, so it runs as one more stage of the
  same run rather than as a run of its own, which would need a box
  built again.
- The shell around the TUI traps SIGINT, so a C-c reaches the TUI
  alone and the shell lives on to print the exit status and the
  modes. The modes are compared as stty -g prints them.
- The window is read with its wrapped lines joined, since stty -g's
  line is wider than the window, and with the spaces at each row's
  end cut, since the key bar is padded to the full width.
- The colors are read as tmux holds the cells (capture-pane -e). The
  forms were learned on shtetl-sys under tmux-256color, xterm and
  vt100 before the stage was written.
- The refusal from page 1 is a container's activate. The daemon
  refuses it before anything changes, and the bar is compared with
  the first line the shtetl command prints for the same request.
- The picker's two windows are 160 by 50, the size the conflicts
  stage gives the command's attended roll.
- s2tui is created before the repository is added, so the repository
  is the run's last change: the next foundation build would clone it,
  and none comes.
- The update's session runs in the C locale, so that the screens the
  log records (the TUI after the picker, the two graphs) are ASCII,
  as the gate wants of every file under tests. The fifth run's log,
  drawn in UTF-8, failed the gate. TV37 checks the UTF-8 drawing; the
  checks of that session match ASCII text alone.
- TV23's limits are three seconds. The TUI asks for the facts every
  two seconds, and one more second covers the request itself. The
  cell said two.
- Two new cells. TV67 is the issue's "each page against the
  machine's state". TV66 is the notes from t-resources and t-graph:
  SEEN BY and the edges with a house that requires another's data.
- A finding, fixed in the TUI (4e033a6, t-handoff's code). The
  second run's check of C-c at the picker read the exit status as
  "130stopped": the shell's "tui-exit 130" had been written over the
  first twelve characters of the picker's last line, "zfs_rebase:
  stopped by SIGTERM while the editor ran". The picker leaves the
  alternate screen as it ends, the terminal putting the cursor back
  where the TUI began, and prints its last lines there. The TUI's
  endwin at the take-back then left the alternate screen a second
  time, and the cursor went back to where the TUI began again, above
  the picker's lines, where the shell wrote next. The answered update
  had the same flaw, unseen because no check read the shell's screen
  after it. The take-back now enters the alternate screen first,
  which saves the cursor below the picker's lines, and then calls
  endwin, whose exit puts the cursor back there. A signal held
  through a request is now raised after the take-back. Leaving the
  alternate screen at the HAND record, as for a shell, was the other
  way; it would race the picker's own start in the daemon. TA15 and
  HO4 now check the shell's screen: the picker's last lines whole and
  the shell's next line below them, and the two cells say so
  (amended by t-box). FreeBSD's ncurses sends the exit only on the
  first endwin (base/lib_endwin.c), so the signal handler's endwin
  after the take-back sends nothing more.
- The fix's first form failed the third run, and the bytes said why.
  The TUI was run under script(1) through the picker on the box's
  pool, imported again after the run, and the recording showed no
  entry of the alternate screen before endwin's exit, and one after
  the TUI's very last exit. putp writes through stdio's stdout
  (tinfo/lib_tputs.c: tputs with _nc_putchar), and curses writes
  through its own buffer, so the entry waited in stdio's buffer until
  the TUI's exit flushed it: the shell was left on an empty alternate
  screen after the answered update, and after C-c, a death by the
  signal, it was never written at all. stdout is now flushed after
  the putp. The recording also showed zfs_rebase's lines before the
  picker, its replay's account, printed on the TUI's alternate screen
  at the key bar, where the picker's own screen and then the TUI's
  repaint cover them. They are in the house's log
  (/var/log/shtetl/s2app.log), and the shtetl command's person sees
  them on the normal screen.

Left out, each recorded in tests/MATRIX.md:

- A system's activate and restore from the TUI (TA9), which enter
  outer space. The box has no system, and shtetl-sys's one, s2sys,
  is held stalled for the m6-vm run. The unblocking work is a system
  on a machine of its own.
- Page 3's yellow bar and FULL badge on a real terminal (TV52). Page
  3 shows only a pool that holds a space, and the box's one pool
  holds the run, so filling it past 80 percent would fill the run.
  The unblocking work is a space of the box's own on a small pool.
- The acts on shtetl-sys. Its one house is s2sys, which must not be
  rolled or frozen there.

## Verification

- The mac: make check, its 25 programs and the doc check, passes;
  the gate is clean; the FreeBSD cross-check passes. The stage is
  shell, and runs only on the box.
- shtetl-sys, before the stage was written: the TUI by hand under
  tmux against a daemon of this history (9ac031b's binaries), read
  with its attributes under tmux-256color, xterm and vt100, each way
  out giving its exit status and the modes as they were. Then the
  stage's terminal half (TV20, TV19, TV25, TV37, TV21, TV22, TV24,
  TV23, TV49) run there twice, build.sh's helpers stood in: every
  check passed but two of TV37's, which want a running container's
  jail, and shtetl-sys has none. Its service was started again after,
  and s2sys was not touched.
- shtetl-dev, the box run, six times, each log's first line and its
  last read:
  1. 2cac135: died in the stage after 205 ok and no failure, at the
     band helper (the variable shared with the key helper).
  2. a1be346: 237 ok, 1 failed, HO4: the picker's last line written
     over by the shell's, the finding above.
  3. e5900aa: 236 ok, 4 failed, the screen checks of TA15 and HO4:
     the fix's entry held in stdio's buffer. Between this run and the
     next, the TUI was run under script(1) through an answered picker
     on the run's pool, imported again, and the shell's screen came
     out right with the flush.
  4. 2d98ee8: 239 ok, 1 failed, HO4's screen check, which wanted one
     line of the picker's where it prints two, the second beginning
     further right (sprints/sprint-2/open-questions.md, Q-T9).
  5. 9868094: 240 ok, 0 failed; its log, drawn in UTF-8, failed the
     gate.
  6. 5f20fb8: 240 ok, 0 failed, 73 of them this stage's.
  The earlier runs' logs are in ~/box-logs on shtetl-dev; the last is
  tests/box/results/build-20261226T091829Z.log.
- Deferred: a system's activate and restore from the TUI, the yellow
  bar of a pool past 80 percent on a real terminal, and the acts on
  shtetl-sys, each with its reason above and in tests/MATRIX.md.

## Gotchas

- A sourced stage shares every variable with build.sh and with its
  own helpers. The first run died in the band helper, whose counter
  was the key helper's loop variable: after one key the counter was
  "Down", and sh's arithmetic ended the script. A shell error ends
  build.sh without its take-down, which runs only on a signal, so the
  pool, the jails and the daemon were left up and were taken down by
  hand. Helpers called inside $( ) cannot clobber, since that is a
  subshell.
- tmux's capture keeps trailing spaces when it joins wrapped lines,
  so a check of the bar must cut them.
- tmux's capture without -e prints a picker's line-drawing as the
  letters of the terminal's alternate character set (l, q, x).
- The repository TA22 adds is cloned by the next foundation build,
  which stalls on it: on the run's pool, imported again after a run,
  a roll of box needs it taken out of shtetl.conf first. The next run
  writes shtetl.conf anew.
- A box run cut short by a shell error leaves its pool, jails and
  daemon up: the take-down by hand is the service stopped, the run's
  tmux server killed, each jail removed and its block in
  /etc/jail.conf.d deleted, the mounts under /var/tmp/s2box that are
  not ZFS unmounted, and zpool export s2box. build.sh --clean would
  also destroy the pool's file and the build cache in it.

## After t-said

t-said (f455fbe) sends the picker step's standard error to the house
log, so zfs_rebase leaves no lines on the normal screen, and the
stall says its last one. 4e033a6's entry of the alternate screen
before endwin, which kept the cursor below those lines, is undone
there; its raise of the signal after the take-back stays. TA15's and
HO4's checks of the shell's screen expect none of zfs_rebase's lines,
and the step Q-T9 allowed for has nothing left to step.

TV52, which this issue left unshown on a real terminal, is shown
after it (6e67909): the TUI stage fills a filesystem outside the
spaces with random blocks to 84 percent of the run's pool, which
leaves the run room, and reads page 3: FULL after the pool's percent,
the bar yellow and the badge black on yellow, and once the filesystem
is destroyed, the pool under 80 again with neither. The box run
passed on shtetl-dev at 6e67909, 247 ok and 0 failed
(tests/box/results/build-20261226T190901Z.log). Its first try failed
the fill's two checks: an awk expression broken after its division
sign, which awk refuses, so nothing was written; the size is now
reckoned on a line of its own. The checks' patterns were tried by
hand on the pool re-imported before the second run.

## After t-sys

TA9's system half, which this issue left deferred, is shown by t-sys
on shtetl-sys with a throwaway system beside s2sys: its activate and
restore from page 1, each through outer space, and the booted one's
activate refused (tests/vm/results/tui-20261226T205730Z.log). The
restore found a fault in outer space, fixed there (6c1b9db). The
acts on s2sys itself stay unasked.

## Commits

- 4e033a6 tui: the screen taken back below the picker's last lines
- 5f20fb8 tests: t-box, shtetl-tui driven on the box
- this worklog, the run's log, the tracker and Q-T9, in the commit
  after them
