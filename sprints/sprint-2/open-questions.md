# Sprint 2: open questions

Q-T1 to Q-T6, asked on sprints/tui-design.html, and Q-T7 and Q-T8
were ruled on 2026-12-25 (implementation-plan.md section 9). Q-T9 is
open.

## Q-T9: zfs_rebase's lines after Ctrl-C at the picker, in the TUI

What it is. When a house is updated from the TUI and its roll stops
at a conflict, the TUI hands the terminal to zfs_rebase's picker.
Ctrl-C there ends the picker; the roll goes on without the person
and stalls, and the TUI ends. As the picker ends, zfs_rebase prints
two lines on the shell's screen, and the second begins where the
first ended, far to the right, instead of at the left edge.

Why. The picker puts back the terminal settings it found when it
started. Inside the TUI those are the TUI's curses settings, in
which a newline moves down without going back to the left edge;
FreeBSD's ncurses sets that whenever curses starts. zfs_rebase's
lines after the picker are written for a shell's settings. From the
shtetl command in a shell the settings found are the shell's, so
there is no step there; after an answered picker zfs_rebase prints
one line, so none shows.

The choice.

- (a) Leave it in shtetl and settle it with zfs_rebase's own open
  question about the newline after its picker, which the picker's
  source already names (the third item of S7 in its review of
  2026-09-11).
- (b) The TUI puts the shell's settings back, the settings alone with
  nothing written to the screen, when the picker's turn begins, so
  that the picker finds those and puts them back. The picker reads
  them as it starts, in the daemon, at a moment the TUI does not
  know, so this is a race.
- (c) zfs_rebase ends each line it prints after the picker with a
  return as well as a newline, or turns the newline's return back on
  after its curses ends.

Recommendation: (a) now, and (c) when zfs_rebase's newline question
is taken up. The lines are zfs_rebase's, and only it knows when it
prints them; (b) trades a cosmetic step for a race. The box run checks
what the TUI owns: the picker's lines whole, and the shell's next line
below them.
