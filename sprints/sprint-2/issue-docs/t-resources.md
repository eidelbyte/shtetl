# t-resources: page 3, the pools, the spaces and the datasets

## What was built

Page 3 (plan 1 and 2) draws, from row 3:

- The pools the spaces are on, a row each: name, health, the share
  allocated as a bar of 12 cells in eighths, its percent, allocated
  of its size, and its vdevs' disks. Above 80 percent the bar turns
  yellow and a yellow FULL badge follows the percent.
- The spaces, a row each: name, root, and the pool that lists it.
- The datasets of the spaces, a row each: its name below its space,
  its used, referenced and available bytes, its owner, and the houses
  other than the owner that see it, "read-only" after one that sees
  it so. Up and down scroll the datasets below their heads.

read.c reads the spaces, the pools with their vdevs, the datasets, and
the dataset of each seen entry, all from t-facts-resources' facts. The
screen gains one color, yellow text on the terminal's background, for
the bar.

## Decisions on the way

- Laid out for the floor's 80 columns, where the design drew 100. The
  bar is 12 cells, not 16. The FULL badge sits after the percent
  rather than at the row's end, where the disks need the room. The
  disks follow the sizes and are cut at the edge.
- "Above 80 percent" is taken exactly: allocated times 100 more than
  size times 80, so 80 itself is not full and 80.5 is. The percent
  shown is rounded down (45 percent for 55G of 120G, where the design
  wrote 46).
- Sizes are in 1024s with one decimal below 10, as the design writes
  them ("1.2G", "65G"). zfs list keeps three digits, so its "11.9G"
  is "12G" here.
- A lone disk is shown by its path alone; any other vdev has its type
  before its disks ("mirror: /dev/ada0p3, /dev/ada1p3"), with "; "
  between vdevs. Paths are whole, as ZFS has them (t-facts-resources).
- The spaces' table has a POOL column: the plan says the spaces and
  their pools. The design's remarks beside two spaces are left out.
- A dataset is named by its space and then the rest of its name below
  the space's root, as the design shows "run/data/nginx/www". This is
  the one place the TUI uses the shape of a name. It only cuts the
  root's length off, where the same document gives the root, for
  display. A dataset of a space not listed keeps its whole name. A
  name too long for its column has its middle cut out with "...", as
  the design does, so that the space and the end both show. The name
  column takes whatever the window has beyond 80 columns.
- SEEN BY lists every house but the owner whose jail sees the
  dataset. The design's "in its www" and "booted at /" are left out,
  since the issue asks for the borrowers alone.
- Page 3 has no band: nothing on it is acted on yet. Up and down
  scroll the datasets, as page 2's text view scrolls. The design's
  "enter details" and "s sort" keys are left out, since no issue asks
  for them; g comes with t-graph.
- The header stays the frame's, as on page 2. The design's line for
  page 3 ("2 pools 4 spaces 61G used of 220G") is not drawn.
- A pool that says no size draws 0 percent and an empty bar, without
  dividing by zero. That guard can't be broken on the mac: arm64
  gives 0 for an integer divided by zero, where the box's amd64 traps.

## Verification

On the mac, at 8a9d906:

- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0. make gate: clean. xcheck-freebsd: every source passes. Every
  line within 80 columns, ASCII only.
- The cells are TV51 to TV57 and the amended TV10 (tests/MATRIX.md),
  in tests/check_tui.c's test_estate.
- 27 breaks, each caught: 80 percent taken as full, the bar not
  yellow, FULL not drawn, the eighths wrong, a lone disk given its
  type, the separator, the sizes swapped, the wrong pool for a space,
  the root not cut, the end cut instead of the middle, the owner
  listed as seeing its own, read-only unsaid, no dash for no owner, no
  decimal, 1000s for 1024s, the name column fixed at the floor's
  width, down doing nothing, up wrapping past the first, the window
  not held full, and eight in the reader (the seen dataset, the
  spaces, a pool's spaces, the vdevs, the owner, the spaces of any
  type, the health, the referenced bytes).

On shtetl-sys, at 8a9d906:

- make check-freebsd: 25 programs ok; make freebsd builds with no
  warning.
- Live, under tmux, against a daemon of this build, the service
  stopped: page 3 at 100 by 30 showed zroot ONLINE at 7 percent, 12G
  of 158G, its disk /dev/vtbd0p4; the four spaces on zroot; and the
  box's datasets with their sizes and s2sys as the owner of its
  versions and data. Down scrolled them. Resized to 80 by 24, the
  page redrew at the floor. q ended the TUI, rc 0. The service was
  started again. Nothing was written.

## Gotchas

- At 80 columns the name column is 24 wide. Two versions' children
  can then look the same ("lake/syste...Z-s2sys/usr" for both of
  s2sys's versions); a wider window tells them apart. Giving the name
  more room at the floor would mean dropping a column. AVAIL is the
  candidate, since it is the pool's free space for every dataset
  without a quota. This is the person's choice, not made here.
- The yellow bar and FULL badge have not been seen on a real terminal:
  no pool on shtetl-sys is above 80 percent. t-box should show them,
  on a small pool filled past 80.
- shtetl-sys's datasets have no borrower, so SEEN BY was empty there.
  It is held by TV54 on the mac.

## After the author's answer

The first gotcha above went to the author, who ruled on 2026-12-26 to
drop AVAIL at 80 columns (implementation-plan.md 9). The dataset
columns are now set from the right edge. AVAIL is drawn only where
the window has its six columns beyond the floor, from 86 on, and at
the floor the name is 30 wide instead of 24. s2sys's two versions'
usr datasets now differ at the floor ("lake/systems/..._23Z-s2sys/usr"
and "..._36Z-s2sys/usr"); their usr/local datasets still look alike
there ("lake/systems/...2sys/usr/local"), and a wider window tells
them apart. TV54 and TV55 are amended, with a check at 85 and 86
columns.
Three breaks were caught: AVAIL always drawn, never drawn, and drawn
a column early. make check passed, 25 programs and doccheck, and make
gate was clean.

## Commits

- 8a9d906: page 3, its reader, the yellow, TV51 to TV57.
- c4b253e: AVAIL left out at the floor (ruled 2026-12-26).
