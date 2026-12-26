# t-builder: the recipe builder's box, not plumbed

## What was built

b on page 2 opens the recipe builder's box (plan 1), as
sprints/tui-design.html draws it: a ruled box titled "recipe builder"
that says the builder is not plumbed and what it is to be, a recipe
put together by asking its kind, its foundation, its packages, its
data and what it requires. Any key closes it and does nothing else,
as the tracker says; its key bar says "any key back". Page 2's key bar
names b.

It is a third box of page 2 (TV_B_BUILD), beside t-recipes' add and
create boxes: tv_key gives it the key first, as it does theirs, and
it is drawn with ruled(). Nothing is sent.

## Decisions on the way

- The design's text is rewrapped to fit the box at the floor's 80
  columns, where the design drew it at 100.
- The design's key bar said "esc back"; the tracker says any key goes
  back, so the bar says "any key back". q in the box closes it and
  does not end the TUI, as in the other boxes.

## Verification

On the mac, at d40d6f9:

- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0. make gate: clean. xcheck-freebsd: every source passes. Every
  line within 80 columns, ASCII only.
- The cell is TV50 (tests/MATRIX.md), in tests/check_tui.c's
  test_shelf: the box drawn, and closed by x, q, a page's digit, esc
  and enter, each doing nothing else.
- Four breaks, each caught: b opening nothing, esc alone closing it, a
  line of its text left out, and its key bar's words.

On shtetl-sys, at d40d6f9:

- make check-freebsd: 25 programs ok, rc=0; make freebsd builds with
  no warning.
- Live, shtetl-tui at 80 by 24 under tmux against the running service:
  2, b: the box as drawn here; q: the box closed, page 2 back; q: the
  TUI ended, rc 0. Nothing written.

## Gotchas

- The service on shtetl-sys runs the shtetl installed for the m6-vm
  run, which has no facts command: it answers "facts: unknown
  command", and the TUI says "daemon down", since t-frame counts a
  reply with no document as no reply (TV13). A daemon installed from
  this history answers facts; t-box should run the TUI against one.

## Commits

- d40d6f9: the box, its key, TV50.
