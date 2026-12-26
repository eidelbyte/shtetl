# t-houses: page 1 whole, its details pane and its acts

## What was built

Page 1 as sprints/tui-design.html draws it, and every act of a house
but the update, which is t-handoff's.

- The rows. Each foundation is a row, and the houses on it follow
  below it on the tree's lines, the last on an elbow. A house's
  foundation is the fact `foundation`, the origin of its active
  version. Houses on no foundation the facts list come after the
  foundations, with no line.
- The columns are NAME, KIND, MADE, SCHEDULE, BEAM and STATE.
  - MADE is the age of the active version, or of a foundation's newest
    one, from the fact `made`.
  - SCHEDULE is a foundation's first schedule as written, with +n for
    the rest, or "by hand". A container on F says "with F", a system
    says "by hand", and a frozen house says "frozen".
  - BEAM is the share of the house's snapshots on the run that the
    lake has, in eighths of eight cells, then the count the lake lacks.
  - STATE holds the badges.
- The marks. A green diamond marks a container whose jail runs, and a
  magenta one the system the host runs.
- The badges. FROZEN is white and takes STALLED's place, with no
  stall's line. BOOTED is magenta and takes CURRENT's place, as the
  design orders it. The header says "runs S", and OUTER SPACE in
  magenta where the host is in outer space.
- A stall's line goes below a stalled foundation's or house's row, at
  column 18. The band moves over the rows, not over these lines, and
  the scroll counts them.
- The details pane. Enter opens it at the bottom, the list above it.
  - A house's pane says its active version, the foundation version it
    is on, what is queued, what the lake lacks, what its jail requires
    of other houses, its own data, its recipe's layers, the version
    the host runs, and its stall.
  - Its versions follow, with * before the active one. Up and down
    choose among them, and the active one is chosen first.
  - A foundation's pane says its newest version and its schedules.
  - Esc closes the pane.
- The acts. s, f and a ask "save H?", "freeze H?" and "activate H
  through outer space?" in the key bar. r, in the pane, asks "restore
  H to V?" for the version chosen.
  - y answers yes. main then sends the request the shtetl command
    sends, with the same words, through sh_command, and asks for the
    facts right after (plan 6).
  - Any other key answers no and does nothing else, so a q at a
    question does not quit.
  - The bar says "shtetl VERB H" while the request goes. Then it says
    the reply's first line, or "VERB H: done" or "VERB H: refused"
    where the reply said nothing. That stays until the next key.
- UTF-8. The grid draws the blocks, lines and marks as code points,
  written as escapes so that the source stays ASCII. Where the
  person's locale is not UTF-8, the grid draws them as # . | ` *
  instead (plan 2). screen.c sets LC_CTYPE from the environment,
  writes every cell as a wide character with setcchar and mvadd_wch,
  and answers a lone Esc after 60 milliseconds, as the picker does.

## Decisions on the way

These go beyond the plan or the design, or against them.

- Page 1's columns are laid out for the floor's 80 columns, and the
  design was drawn at 100. NAME has 12 columns, 10 under a tree's
  line. A schedule is shown as written, without the word "cron".
  STATE starts at column 60, which leaves room for STALLED with UPDATE
  n. A wider window widens STATE alone.
- BEAM has no words. A full bar means in step, and the count after it
  is what the lake lacks. The design's "in step", "N left" and "no
  version yet" don't fit at the floor. The count is drawn only where it
  fits whole, up to two digits; above that the details pane says it.
- A foundation has no beam bar, though the design draws one. No fact
  gives a foundation's count. A t-facts issue would have to add it if
  the bar is wanted.
- The bar's share is out of the snapshots of the house's versions the
  run holds. The fact `left` also counts snapshots of the house's own
  data root (Q-T6), counted once per transaction, so a data snapshot
  taken in a transaction of its own makes the bar read a little
  emptier than exact. The bar is full exactly when the lake lacks
  none. For the same reason, the pane says only "the lake lacks N of
  the snapshots the run holds", with no total.
- The badges at the width. The state badge is always drawn, and cut at
  the edge where it is longer than the room left, as HELD by a long
  name is. UPDATE n is drawn whole or not at all: after ROLLING replay
  at the floor there is no room, and the pane's queued line says it.
  The header's counts are drawn whole or not at all too, since with
  "runs S" the line passes the box at 80.
- Ages go in minutes, hours, days below 100, weeks below 100, then
  years, so that the count fits MADE's 8 columns.
- The versions live in the details pane, and there is no separate
  "v versions" view. r restores the version chosen there. "enter show
  recipe" is not built, because the merged recipe belongs to page 2
  (t-recipes). The bar has no "u update" (t-handoff) or "g graph"
  (t-graph) until those land.
- A version's line says where it is and its snapshots before its age.
  On shtetl-sys the version names are 39 characters long, which pushes
  the age past the edge at 80 columns.
- The acts are asked of whatever is on the band, a foundation too. The
  daemon refuses what it refuses ("shtetl: box: no such house"), and
  nothing is checked in advance. r asks nothing outside the pane, or
  in a foundation's pane, since there is no version to name there.
- A question is cut so that its "  y/n" is always seen.
- While a request goes, the TUI waits for the daemon's reply, since
  sh_command blocks. It does not redraw during a long act, but the bar
  has said what was sent.
- The plan's tracker named src/tui/acts.c and acts.h. The acts are
  three small pieces: tv_key's questions in page.c, tv_done's reply in
  page.c, and the send in main.c. A file of their own would only split
  them. page.c is the file the tracker calls pages.c.
- The scroll keeps the window full: where the facts shrink under a
  list scrolled to its end, the rows are shown from the first again
  (TV9). Before this, the band went to the top with the rows above it
  hidden.
- The ASCII fallback is in the grid, not in screen.c, so that the mac's
  tests check it (TV35). A partial cell of the bar is "." in ASCII, so
  that a full bar still means in step.

## Verification

On the mac:

- make check passes all 25 programs, and doccheck reads 40 commands
  and 17 examples.
- make gate is clean on 115 files.
- tools/xcheck-freebsd.sh passes every source, with screen.c skipped
  as before.
- check_tui covers TV1 to TV18, TV26 to TV36, and TA1 to TA8 and TA10.
  TV4, TV5, TV6 and TV9 were extended.

Each of these breaks fails its own cell:

| break | the check that fails |
|-------|----------------------|
| no elbow | TV27 and TV28's rows |
| the houses on no listed foundation dropped | TV5 |
| the two marks' colors swapped | TV29 |
| the bar rounded up | TV27's rows |
| a three-digit count drawn | TV30 |
| UPDATE n drawn cut | TV5's ROLLING replay row |
| a frozen house's stall line drawn | TV5 |
| no scroll for the stall's line | TV32 |
| no scroll at all | TV8 |
| the header's counts cut | TV33 |
| the pane's versions not scrolled | TV34 |
| the pane allowed to cover the band | TV34 |
| the active version not chosen first | TV34 |
| no filling of the window | TV9 |
| partial cells drawn # in ASCII | TV35 |
| the age's day limit at 1000 | TV36 |
| q quitting at a question | TA5 |
| the reply read from standard error alone | TA7 |
| the question not cut for its y/n | TA8 |
| r outside the pane | TA4 |
| frozen, left and outer misread in read.c | TV5, TV27 and TV33 |

No break was tried for TA10: the request's words are copied when the
question is asked, and no simple change undoes that.

On shtetl-sys on 2026-12-26 at 07af106:

- make check-freebsd passes all 25 programs, and make freebsd builds
  screen.c against FreeBSD's ncursesw with no warning.
- The service was stopped, and this build's daemon run in its place in
  a tmux session. shtetl-tui ran under sudo in a tmux window of 80 by
  24 (TV37, TA9).
- In C.UTF-8, page 1 showed box CURRENT, and s2sys on the elbow,
  STALLED with UPDATE 1 and its stall's line, its bar full in blue
  (38;5;4), the band on color 8, the badges black on their colors.
  s2sys has no mark, since the host runs zroot/ROOT/default.
- Enter opened s2sys's pane with the active version on the band. Up
  chose the older one, and Esc closed the pane within 300
  milliseconds.
- In the C locale the elbow was ` and the bar ########. With
  TERM=vt100 the bar was bold and the badges reversed and bold.
- s at s2sys asked "save s2sys?  y/n", and n let it go. s and y sent
  the save: the bar said "save s2sys: done", ZFS showed the new
  @2026-12-26T00_04_54Z-save snapshots on the run and then on the
  lake, and the facts counted 4 snapshots for the active version,
  where there had been 3.
- s and y on box drew "shtetl: box: no such house".
- q ended the TUI with 0 and the screen as it was.
- Afterwards my daemon was stopped, the tmux sessions killed, and the
  service started again.

Deferred to t-box:

- TV37 and TA9 scripted.
- A freeze, which only a roll lifts. A roll of s2sys passes through
  outer space and reboots the machine, so t-box needs a container of
  its own for it.
- activate and restore, which enter outer space.
- The bar seen partial on the box. The beam had copied the save to the
  lake before the first capture.

## Gotchas

- The beam's count can exceed the run's snapshots the facts list,
  since it counts the data root's too. Nothing divides by it without
  a guard.
- A test that reads cells must mind the band. A text cell on the band's
  row is drawn as the band, while a mark, the bar's blue cells and the
  badges keep their own colors.
- tv_draw must never be given a grid below the floor. The header
  places its tabs from the right edge, and at a width under about 45
  that column would be negative. main refuses the floor first.
- The facts leave `left` out where it is 0, and the TUI reads a
  missing number as 0.

## After t-sys

The restore's question no longer names the version: r in the pane
asks "restore H? its newer versions are destroyed, and it is frozen",
the version the pane's band, as the author ruled on 2026-12-26 (plan
9), since a real version's name pushed the warning off the bar
(t-sys). TA4 and TA8 are amended; TA8 is now shown by a house with a
long name.

## Commits

- 07af106 t-houses: page 1 whole, its details pane and its acts
