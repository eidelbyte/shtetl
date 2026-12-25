# t-frame: shtetl-tui, its frame and page 1's rows

## What was built

shtetl-tui (plan 1, 2 and 6) is a program of its own, built in both
flavors and installed beside shtetl in sbin. Like the shtetl command
it decides nothing. It asks the daemon for `shtetl facts` every two
seconds and draws them: the ruled header with the page tabs and the
machine's line, page 1's rows with their state badges, and the key
bar. Keys 1 to 3 switch the pages, the arrows move the band on page
1, and q ends it. Pages 2 and 3 are empty until their issues. It
refuses a window below 80 by 24, and it hands the terminal back as it
found it on every way out.

1. src/tui/read.c reads the facts' document into the TUI's own
   structures. It is the one file of the TUI that knows UCL.
2. src/tui/grid.c is the grid of cells a page is drawn into, and the
   grid's text, which the tests compare.
3. src/tui/page.c draws the pages and answers the keys. It also holds
   tv_reply, what a reply from the daemon does to the TUI's state, and
   tv_small, the floor. Nothing in it knows a terminal or UCL.
4. src/tui/screen.c is the curses layer, the one file that knows a
   terminal. It starts and ends curses as zfs_rebase's picker does,
   copies a grid to the screen, and reads keys.
5. src/tui/main.c asks for the facts through sh_command, with no
   descriptors, and loops: it draws, waits for a key up to the next
   ask, and asks when two seconds have passed.
6. The Makefile links shtetl-tui with the command's client side (the
   wire, the errors, the allocators, the tree's escaping), with
   -lncurses on the mac and -lncursesw on FreeBSD. The pages are
   linked into every test program, as the core is. tools/xcheck-
   freebsd.sh checks src/tui, and gives read.c libucl's headers.

## Decisions

- A freeze is a stall whose reason is the word frozen (house.c's
  sh_house_freeze, and a restore's switch). The daemon never compares
  that word, and the TUI may not either, since nothing reads a
  stall's text. So a frozen house shows STALLED here, which is true,
  since a freeze is a stall. FROZEN waits for t-facts-houses to add a
  fact that says it, decided in house.c where the word is written.
  This is recorded as a finding and is not a branch.
- The header says the beam's state alone, as the design's figures
  do. The step and the versions left belong to each house's BEAM
  column (t-houses), so the reader keeps no beam step, count or time
  yet.
- UPDATE n follows the badge of any state where versions wait: during
  a roll the queue is what comes after the version being rolled to.
  CURRENT is only for an active house with nothing waiting.
- Every field the reader gives is a string, "" where the document has
  none, and an array is read by index over its own length, so a
  document of another version or shape leaves blanks and cannot
  overrun anything. The beam's state is a small array, so zeroed
  facts are valid: they are what the TUI draws before the daemon
  first answers, with no case for it.
- tv_key does not bound the band: page 1's draw keeps it on a row
  there is, which it has to do anyway when the facts shrink. The
  draw is the band's one owner.
- tv_put draws each byte that is not printable ASCII as `?`, so that
  no byte of the daemon's reaches the terminal as a control.
- The badges the frame does not draw yet, FROZEN white and BOOTED
  magenta, have no attribute until their issues.
- The key bar is the design's: ` 1-3 pages  q quit`. The arrows move
  the band and are not listed, as in the design.
- SIGWINCH is left to ncurses, whose handler only sets a flag and
  makes getch answer KEY_RESIZE. The picker keeps its own because its
  getch blocks with no clock; here the clock wakes the loop anyway.
- With a clock, getch's ERR means either that the clock ran out or
  that the input went away (ncurses' read returned 0). A poll with no
  wait tells them apart: FreeBSD's tty answers POLLHUP for a terminal
  that is gone (sys/kern/tty.c, ttydev_poll), and a hang-up is
  answered as q. The mac's poll does not support devices, so there
  the ERR is always the clock.
- A terminal that does not say its size, as a serial console, passes
  the first floor check and is judged by the loop at curses' size, as
  the picker does.
- A newline goes to standard error after the end only where there was
  no alternate screen at all, neither terminfo's nor one switched to
  by hand. That is the case the picker's comment describes. The
  picker also writes it where terminfo's own alternate screen has put
  the shell's screen back, which leaves a blank line.
- The refusal and the start are one call, tv_screen_start, since
  nothing needs them apart.
- A name longer than its column, 13 characters, is cut there. The
  details (t-houses) will show it whole.
- tools/xcheck-freebsd.sh skips screen.c and says so: FreeBSD's
  curses.h is made by its build and is not in the source tree. The
  mac compiles screen.c against its own ncurses, and the box against
  FreeBSD's.
- Writing t-frame showed that facts.c, from t-facts, printed the
  emitter's result without meeting its failure, where the parser
  meets libucl's failed allocations with sh_nomem. t-facts is pushed,
  so the fix is a commit of its own on t-facts.

## Tests

tests/check_tui.c, family TV in tests/MATRIX.md:

- TV1 to TV4: the reader. The window before any reply; FA1's document;
  a reply that is no document or no object, refused; a document of
  another version, a blank for each missing key.
- TV5 to TV11: page 1 at the floor, every foundation and house state
  with its badge and queue, compared as whole rows; each badge's
  cells and colors; the band, its moves and its scrolling over more
  rows than the window holds, and facts that shrink under it; the
  pages by their keys; a key with no use.
- TV12 to TV14: replies, with an error, with none, and unreadable.
- TV15 to TV18: the beam's words and the singular counts; a wider
  window and a host name longer than the box; q; the floor.
- TV26: a control byte in a message and in a name, drawn as `?`.

Nineteen breaks were tried, each failing its cell. Three of them at
first went uncaught, and what they showed changed the code:

- CURRENT drawn for an active house with a queue was overwritten
  exactly by UPDATE n, so the screens were the same. Every state's
  badge now advances the column.
- A band moved past the last row was put back by the draw, so the
  bound in tv_key was a second copy of the draw's rule, and is gone.
- The whole error in the key bar went unseen, because the tests split
  rows at its newline. That showed that tv_put sent control bytes to
  the terminal, which it now draws as `?` (TV26).

## Verification

On the mac: make check passes all 24 programs, check_tui among them,
and doccheck. The gate is clean, and tools/xcheck-freebsd.sh passes
every source, with screen.c skipped.

On shtetl-sys on 2026-12-25, with this work copied onto c9cf9be,
before the last three changes the breaks led to: make freebsd builds
shtetl-tui against -lncursesw. The service was
stopped and the new build's daemon run in its place, in a tmux 3.7c
session, whose default terminal tmux-256color FreeBSD's termcap
knows. The TUI was run under sudo, whose own pty (use_pty, sudo
1.9.17's default) sits between it and tmux's, as for anyone who runs
`sudo shtetl-tui`. TV19 to TV25 were tried by hand, keys sent and
panes captured with their attributes:

- TV19: page 1 of m6-vm's leftover state, box CURRENT and s2sys
  STALLED with UPDATE 1, the beam converged, on the alternate screen.
  The band is on color 8 under the terminal's own text; CURRENT is
  black on green, STALLED on red, UPDATE on blue; the bar is
  reversed. Down, 2, 3 and 1 did what TV7 and TV10 say. After q: 0,
  `stty -g` the same as before, the alternate screen off, the cursor
  shown, the shell's screen as it was.
- TV20: input not a terminal, no TERM, TERM=nosuch, and a window of
  79 by 24: each its line and 1, the modes the same, nothing else on
  the screen.
- TV21: resized to 120 by 40, the header 120 wide; to 70 by 24, the
  floor's line and 1, the modes the same.
- TV22: SIGTERM, "Terminated" and 143; C-c, 130; each with the modes
  the same, the alternate screen off and the cursor shown.
- TV23: the daemon stopped, then within two seconds "daemon down",
  the socket's error in the key bar, and the last facts kept; started
  again, then within two seconds up.
- TV24: the TUI's window killed, and the TUI gone. Then, in a tmux
  run as root with the TUI on tmux's pty directly and ktrace on it:
  ncurses' poll gave POLLIN|POLLHUP and its read 0, the TUI's own
  poll saw POLLHUP, and the kernel's SIGHUP came in the same moment.
  It was caught, the terminal put back, and SIGHUP raised again.
- TV25: TERM=xterm, eight colors and the alternate screen switched by
  hand: the band reversed, the badges black on green, red and blue,
  the alternate screen on and then off. TERM=vt100, no colors and no
  alternate screen: the badges reversed and bold, and the newline
  after the end put the shell's next line under the key bar.

Then shtetl-sys was brought to ac5d28b, the commit itself. make
check-freebsd passes all 24 programs, check_tui among them, against
FreeBSD's libucl package (the doc check is the mac's, since the box
has no python3). TV19 and TV22's SIGTERM were tried again with the
final code, under the same swap of the daemon, with the same results.
Each time the daemon was stopped and the service started again
afterwards.

Deferred: TV19 to TV25 scripted, in t-box.

## Gotchas

- t-facts-houses owes the fact that a house is frozen, and the
  system the host runs (the header's "runs NAME"). FROZEN white and
  BOOTED magenta get their attributes then.
- With a short host name the header's line is 73 columns at the
  floor. "runs NAME" will push it past the box for a long host name,
  and the cut then takes the counts first.
- The mac's make judges by whole seconds: a source rewritten within
  the second of its last build is not rebuilt. A break script must
  remove the objects before each build.
- sudo puts a pty of its own between the TUI and the terminal, so a
  test of the terminal itself runs the TUI from a root shell or a
  root tmux.

## Commits

- 545ef61 t-facts: an emit libucl cannot allocate meets sh_nomem
- ac5d28b t-frame: shtetl-tui, its frame and page 1's rows
