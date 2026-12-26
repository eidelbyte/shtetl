# t-graph: every page as a graph, g to toggle

## What was built

g turns the page into a graph of what depends on what, and g again
turns it back (plan 1). The toggle holds across the pages, so 1, 2
and 3 move between the three graphs. A graph shows only; up and down
scroll it, and it takes no other key but the pages' and q.

- Page 1, BUILT ON and OWNS AND REQUIRES: each foundation and the
  houses on it, as the list has them, with the same marks and tree
  lines. After each house comes an edge for each dataset of its own
  that another house's jail sees, one row each:
  "nginx -- owns --> nginx:www -- read-only at /usr/local/www -->
  apache", drawn with the line and arrow characters.
- Page 2, LAYERS, NEAREST LAST and STATE: the recipes' layers as a
  tree. Each layer hangs below the one before it, and the layers that
  recipes begin with alike are drawn once, so a layer several recipes
  import shows them all below it. At each recipe's own file is the
  state of what is made from it, as the list draws it.
- Page 3, POOL, SPACE, DATASET, OWNER and MOUNTED IN: each space after
  its pool, and below it the datasets of the space that a house's jail
  sees. Each has its owner and every house that mounts it, with
  "read-only" after those that do so read-only.

The facts gain each recipe's layers (FA39), which page 2's graph
needs: facts.c resolves every listed recipe as it already resolved a
house's. The layers a house's recipe imports were the tracker's note;
a recipe made into nothing needed them too, so they belong to the
recipe.

## Decisions on the way

- The graphs are in page.c, not a graph.c of their own. Page 1's graph
  draws the list's actors and their names, and page 3's draws the
  list's dataset names and its seers; a graph.c would have needed a
  header to share them. arow's name drawing became named(), which both
  page 1 views call.
- A graph is drawn into a grid of its own, a row added for each line
  (tv_grid_row), and the window copies the lines from the scroll's
  top. The graphs never think about the window.
- The tree on page 2 is the recipes sorted by their layers. In that
  order, a layer has a sibling after it when a later recipe shares
  exactly the layers before it, and the lines passing on the left
  follow from the same question.
- Page 1's list bar is " u update  s save  f freeze  a activate  enter
  details  g graph  q quit". With "1-3 pages" as well it is 82
  characters, two more than the floor; the tabs in the header show the
  pages' digits. Pages 2 and 3 keep "1-3 pages" beside "g graph". The
  graph's bar is " up/dn  g list  1-3 pages  q quit".
- Page 3's MOUNTED IN names every house that sees the dataset, its
  owner too, where the list's SEEN BY leaves the owner out. seers()
  takes the house to leave out, the owner for the list and none for
  the graph.

Left out of the design, as no issue needs them yet:

- enter on an edge, following it ("enter follow an edge").
- The note under page 1's graph on rolling back a dataset another
  house requires (Q-N2). It states a rule the TUI does not check, and
  a TUI line should not restate a rule.
- The badges after names in page 1's graph (BOOTED, STALLED); the
  marks are drawn, and the list has the badges.
- Page 1's "holds apache's own data at www/apache" line, for data
  placed inside another house's dataset (shtetl:in). The graph's
  edges are what another house's jail sees; placement is in the
  details pane.
- Page 2's MADE AS, as t-recipes left it out of the list; the state
  at the recipe's own file stands in for it.
- Page 3's grouping of the spaces with no seen dataset onto one row
  ("zroot -- build, config"); each space has its row.
- A recipe whose layers cannot be resolved has none, so it is not in
  page 2's graph; the list shows it.

## Verification

On the mac:

- `make check`: 25 programs and doccheck passed.
- `make gate`: cstyle and widths clean; xcheck-freebsd passed.
- The tests (check_tui, family TV58 to TV65, and check_daemon, FA39)
  draw each graph at the floor, page 3 at 120 columns too, toggle
  across the pages, scroll 31 lines in a window of 19, and draw
  without UTF-8. Their expected rows were laid out by a script of
  their own, column by column, not copied from the program's output.
- 35 breaks were tried, each a fault put into the code; every one was
  caught. Three breaks survived at first, and each taught something:
  - Cutting the last house out of the owners' loop changed nothing,
    because the last house owns nothing another sees. It was replaced
    by a break that draws an edge from a house that is not the owner.
  - The early exit in later() was only that: in the sorted order, once
    two recipes stop sharing a prefix, no later recipe shares it
    again. The exit was removed, which made later() plainer.
  - The break that replaced it, counting a recipe that runs deeper
    under the same layer as a sibling, went unseen, because no layer
    that was last among its siblings had more than one recipe below
    it. php now imports the shared TLS layer too, so four recipes run
    below a last sibling.

On shtetl-sys, at 9ac031b:

- `make freebsd` built clean, and `make check-freebsd` passed all 25
  programs.
- Live, the daemon and the TUI run from the checkout under tmux, the
  service stopped meanwhile and started again after: g drew page 1's
  graph (box, and s2sys below it), page 2's (shtetl.conf, then
  foundations/box.conf, CURRENT, and systems/s2sys.conf, STALLED and
  UPDATE 1) and page 3's (the four spaces, each after zroot), at 100
  by 30 and at 80 by 24. g again drew the lists, their bars naming g.
  With LC_ALL=C the tree's lines were |- and `-. q left with 0 both
  times, and the daemon said nothing on standard error.
- shtetl-sys has no container that sees another's data, so page 1
  drew no edge and page 3 no dataset there; the mac's tests draw
  both.

## Gotchas

- tv_put and tv_putc check columns but not rows. The graphs draw only
  into their own grid, whose rows tv_grid_row adds, so no row is out
  of range.
- qsort may compare an element with itself, so bylayers returns 0 for
  equal layers rather than an order.
- t-box should show page 1's edges and page 3's datasets on a real
  terminal, with a container that sees another's data; shtetl-sys has
  none yet.

## Commits

- 9ac031b: the graphs, the recipes' layers, TV58 to TV65 and FA39.
