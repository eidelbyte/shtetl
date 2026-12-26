# t-recipes: page 2, the repositories and the recipes

## What was built

Page 2 of shtetl-tui (plan 1 and 2), as sprints/tui-design.html draws
it, from the facts t-facts-recipes gives, with the acts the tracker
names: enter shows a recipe, a adds a repository, c creates a house.

- read.c: the facts' repositories (name, remote, cloned) and recipes
  (name, kind, recipe as shtetl show takes it, in) read into the
  TUI's own structures, a list missing read as none, as t-facts did.
- page.c, recipes(): from row 3, the repositories, each its name cut
  at 12, whether it is cloned, the count of its recipes and its
  remote, which goes last and is cut at the window's edge, so a wider
  window shows more of it; a blank line; then every recipe in the
  facts' order, as shtetl show names it, top or the repository it is
  in, and in STATE the badges page 1 draws of the foundation or house
  made from it, or AVAILABLE. The band is on the recipes alone; they
  scroll below their heads, which stay, the band kept in sight.
- page.c, made(): what is made from a recipe is the foundation or the
  house of its kind and its name, the rule the facts' own made uses.
  The TUI finds it to draw its badges, so it does not read made: the
  badges and AVAILABLE come from one lookup.
- enter sends `show RECIPE` at once, with no question, since it
  changes nothing; the reply's text is kept and drawn from row 3 to
  the key bar instead of the list, a line to a row, its tabs taken to
  the next eighth column (a recipe's heredocs keep the person's tabs),
  scrolled by up and down; esc lets it go. A refusal is said in the
  bar, as any act's.
- a opens the add box: the remote's field, then the name's, typed
  into, tab moving between them, backspace taking the last character;
  enter sends `repo NAME REMOTE` as typed, esc lets it go. A field
  longer than its room shows its end, where the typing is.
- c on a container's or a system's recipe opens the create box: the
  foundations listed, the band on the first; enter sends `create H
  --on F`. c on a foundation's recipe does nothing: a foundation is
  made by its first roll, `shtetl roll F`, which the TUI does not
  send, as on page 1 (TA14).
- tv_key: a box takes every key, q and the digits too, so a remote can
  be typed or pasted whole; esc closes it with nothing sent.
- screen.c: the backspace key's code, C-h and DEL are all backspace.
- The request is now up to four words (`create H --on F`); send()
  joins them for the bar, and words() keeps them.
- page 1's scrolling rule and its ruled box are now functions, sight()
  and ruled(), which page 2's list, its text, its boxes and page 1's
  pane share. page 1's tests pass unchanged.

## Decisions on the way

- The design's MADE AS column is left out. What is made from a
  recipe has the recipe's name, so the column only said the name
  again.
- The design's (top) row and "cloned 3d ago" are left out. The top is
  zconfig itself, which is not a repository, and FROM says "top" for
  its recipes. No fact says when a repository was cloned, only whether
  it is.
- The design's "+ add" row in the list is the add box alone, opened
  by a, as the design's second frame draws it. Its words are new:
  "shtetl writes it to remotes.recipes in shtetl.conf; the next
  foundation build clones it", since t-repo no longer clones.
- AVAILABLE is drawn in slate, as WAITING and HELD are. The plan says
  dark; the terminal's palette has nothing darker that reads on both a
  dark and a light background. The word says it, as every badge's
  does.
- Page 2's header line is the frame's, the same on every page. The
  design drew zconfig's dataset and counts of the repositories and
  recipes there; nothing needs them yet.
- A recipe in two places, as a repository giving a recipe the top
  has, is listed once per place, as the facts give it, both rows with
  the badges of the one house. Only the first resolves (the top
  before the repositories, they in their order): enter and c on the
  later row act on the first. Marking the later row would be a branch
  for a state the facts could make disappear instead; it is not built,
  and is a finding to raise if a site meets it.
- Empty fields are sent as typed; the daemon refuses them, and its
  refusal is said. Nothing is checked in advance.
- The tracker named src/tui/pages.c and acts.c. The code is in
  page.c, beside page 1, since page 2 draws page 1's badges.

## Verification

On the mac, at 10d34bc:

- make check: 25 programs ok, doccheck 40 commands and 17 examples,
  rc=0. make gate: cstyle ok, clean. xcheck-freebsd: every source
  passes. Every line within 80 columns, the docs within 72, ASCII only.
- The cells are TV38 - TV48 and TA16 - TA21 (tests/MATRIX.md), in
  tests/check_tui.c's test_recipes and test_shelf; TV10 is amended,
  page 2 being drawn now.
- 38 breaks, each put in alone and the test run, each caught: the
  lists not read, a repository's place unread, cloned flipped, the
  count of every recipe, a name not cut, top unsaid, the name for the
  path, AVAILABLE's color, the kind ignored for foundations and for
  houses, the band not drawn, page 1's band moved with page 2's, no
  scroll, no clamp, the repositories not cut, tabs as they are, the
  text not kept in the window, esc not letting it go, a field's start
  shown, the field the keys go to not shown, the create box's band on
  its whole row, the create box not scrolled, show asked, the text not
  kept, a refusal shown as text, the bar left saying show, tab and
  backspace ignored, the box left open, the fields swapped, q quitting
  in a box, a field past its room, esc sending, keys with no text
  typed, c on a foundation's recipe, the foundation chosen kept from
  the last box, enter with no foundation, and page 2's key bar.

On shtetl-sys, at 10d34bc:

- make check-freebsd: 25 programs ok, rc=0; make freebsd builds with
  no warning.
- Live, zconfig (zroot/s2vm/config) snapshotted first, the service
  stopped and the new daemon run by hand, shtetl-tui at 100 by 30
  under tmux, keys sent and the pane read: page 2 listed no repository
  and the recipes foundations/box, CURRENT, and systems/s2sys, STALLED
  and UPDATE 1, as page 1 badges them. enter showed foundations/box's
  merged recipe, tabs and heredocs drawn; down did not scroll a text
  shorter than the window; esc brought the list back. c on
  systems/s2sys opened the create box with box in it; esc closed it,
  nothing sent. a, a remote pasted (tmux paste-buffer), DEL, tab, a
  name typed, C-h: the fields as meant (TV49); enter: "repo t2: done",
  shtetl.conf written with t2 under remotes.recipes, and t2 listed not
  cloned at once. a, a repository named containers: "shtetl:
  shtetl.conf: remotes.recipes.containers: invalid name: reserved" in
  the bar. q: rc 0, the pane's screen as it was. Then the daemon
  stopped, zconfig rolled back and the snapshot destroyed, the service
  started again: zconfig, its files and shtetl status as before.
- Deferred to t-box: a house created through the create box (TA22),
  which builds one; TV49 scripted.

## Gotchas

- The mac's make judges by whole seconds. The break script now waits
  a second before it writes a break, as well as after it restores: a
  break written in the second the last test binary was made was not
  built, and passed.
- tv_put cuts at the right edge only. A page keeps every row it draws
  above the key bar itself; page 2 cuts the repositories at three rows
  from the bottom so that the recipes' heads stay.
- A box is page 2's state, v_box, and tv_key gives it every key before
  the pages see any. t-builder's box goes there too.

## Commits

- 10d34bc: page 2, its boxes and its text; tests, matrix.
