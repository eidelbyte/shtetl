# t-sys: a system's activate and restore from the TUI, on shtetl-sys

## What was built and why

t-box left TA9's system half unshown: a system's activate and restore
from the TUI both enter outer space, the box has no system, and
shtetl-sys's one, s2sys, is held stalled and must not be rolled or
frozen there. The author agreed on 2026-12-26 to a throwaway system on
shtetl-sys for it ("great, you can take that work, yes").

Nothing in the TUI changed. The work is the run on shtetl-sys, by
hand, and a fix to outer space found by it.

The run (tests/vm/results/tui-20261226T205730Z.log):

- On the image's root, zroot/ROOT/default, shtetl-sys's checkout was
  brought to bb872e9 and `make install` put shtetl, shtetl-tui and the
  rc script in place. The installed shtetl had been from before t-facts,
  and shtetl-tui was not installed at all.
- s2tv's recipe is s2sys.conf's commands-external alone, the pieces
  that copy the machine's own files and install shtetl into the
  version, without s2sys's failing command. `shtetl create s2tv --on
  box` made its first version; `shtetl pkg box` made a box version
  for s2tv to take.
- The TUI ran as root under tmux, 100 by 30, in the C locale, and each
  screen was read with capture-pane. On page 1: u and y on s2tv, not
  booted, rolled it to its second version; a and y activated it
  through outer space, and the machine came back on that version. On
  it: a and y on the booted s2tv were refused, "shtetl: s2tv: booted";
  in s2tv's details, up chose the first version, and r and y restored
  it through outer space. The machine came back on the first version,
  the second destroyed in the run and the lake, and s2tv frozen, with
  box's new version waiting behind the freeze.
- bootfs was set back to zroot/ROOT/default by hand and the machine
  rebooted, as m6-vm's last stage does. s2tv was taken down by hand,
  as shtetl has no command for it: with the service stopped, its
  version and its data destroyed in both spaces, 30 datasets and
  snapshots, every one whose shtetl:house was s2tv (checked by a dry
  run first), and its recipe and logs removed.

## The fix found on the way

The first restore was refused inside outer space, "outer space: no
lake space" in syslog, and the machine came back on the version it
ran, s2tv not frozen. The activate had worked.

The daemon asks outer space's act when no house is busy, from the
houses' idle hook and once at the end of its start. A house's start
that forks nothing ends inside sh_houses_start, and every start in
outer space forks nothing: a system's start is its trim and unmount,
and a container's there is its trim, no jail. So the last house's
start ended inside the daemon's start, and its idle hook asked the
act there, before the beam was started. A roll needs no beam to begin
and an activate's save none at all; a restore asks the beam and was
refused. m6-vm never asked a restore through outer space, and the
daemon tests' outer-space family asked only an activate and a refused
roll, though OS7's row names the restore.

The fix is in src/core/daemon.c (6c1b9db, its area m6-outer-space's,
as that issue's later fixes are): outer space found is OUT_FOUND
until the start is over, and outer_next does nothing then, by the
checks it had. The start makes it OUT_READY, after the beam's start,
and asks the act itself. No branch is added; the state the hook
reached is named. A test in tests/check_daemon.c asks a restore in
outer space of a version the lake does not hold: refused by the
house, "tank/lake/systems/nope: no such filesystem", sys2's version
bootfs. On the old code it fails, the refusal "no lake space".

The pipeline question behind it is that a start's hooks can run
inside the daemon's start. Outside outer space the hook asks each
house to take its next version, and none can then: a system never
rolls by itself (Q-Y1), and a container's start forks its jail, so
none is active yet. Making starts begin from the loop would close it
for every hook; that is a larger change than this needed.

## Decisions on the way

- tmux and git were installed with pkg into s2tv's second version,
  which the restore then destroyed: box carries only its recipe's
  packages, and the fix had to be built and installed on the version
  the machine ran, the one outer space copies.
- The fix was first committed as 1845cfa, installed and run on
  shtetl-sys at that commit, and reworded to 6c1b9db before the push,
  its tree the same.
- s2sys was not rolled or frozen. Box's new version is queued for it
  too, beside the one it already waited for; it takes none while
  stalled.

## The restore's question

The restore's question at 100 columns read "restore s2tv to
15.1-releng-2026-12-25T06_22_07Z-s2tv? its newer versions are
destroyed, and i  y/n": TA8 cuts a long question so that its y/n is
seen, and a real version name pushed the warning's end off the bar,
"and it is frozen" here; at 80 columns more of it went. Asked whether
to drop the version's name, which the details pane shows chosen just
above the bar, the author answered "yes go ahead and shorten" (plan
9). r in the pane now asks "restore H? its newer versions are
destroyed, and it is frozen", 60 characters and the name, whole at 80
columns for a name of up to 14; the request still names the version
(src/tui/page.c). ask() gives the question the house's name alone, as
no question names a second word now.

TA4's check is the new question at 80 columns. TA8's had been this
question cut at 80; no question is cut there now for the town's
names, so TA8 starts the TUI on a house whose name is 80 characters
and asks its save, cut so that its y/n is seen. With the cut taken
out of the bar's drawing, TA8's check fails. tests/box/tui.sh asks no
restore, so nothing there changes.

## Verification

- On shtetl-sys: the run above, the transcript in
  tests/vm/results/tui-20261226T205730Z.log, its last line the result.
  Each reboot was checked by the booted root (df /), bootfs and the
  boot time; the restore by status and facts (stalled frozen, frozen
  true, booted the first version), and the versions in both spaces.
- On the mac: make check (25 programs), make gate and xcheck pass at
  6c1b9db. The new daemon check fails on bb872e9's daemon.c. The
  question's change passes the same, in the commit after the records.

## Gotchas

- A version of box has no tmux or git. A run on a system's version
  that needs either installs it there, and it goes with the version.
- The restore's question names the house alone; the version chosen
  is the details pane's band, just above the bar, and the request
  sent after the y names it, "shtetl restore H V".
- shtetl-sys's rc hook writes /var/log/s2vm-outer.log on every outer
  space; it was absent before this run and is removed after it.

## Commits

- 6c1b9db m6-outer-space: outer space's act asked once the daemon is
  up
- 1acaad4 tracker, worklog: t-sys, a system's acts from the TUI
  shown
- the restore's question shortened, with this section, in the commit
  after it
