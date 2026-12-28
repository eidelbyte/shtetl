# flattened: what was made holds its recipe

## What was built

- `sh_rec_write` puts a merged recipe into a tree as a directory, and
  `sh_rec_stored` reads one back, from a snapshot or a tree. A stored
  recipe is a recipe with no imports, so the reader of step 3 reads it
  and there is no second form to keep in step.
- Nothing calls them yet. What is left of this step: the rolls, the
  daemon and `shtetl show` changed over to them, and shtetl.conf in
  the new syntax.

## Decisions on the way

- jail.options, kernel.conf and src.conf are pieces, one from each
  layer; stored, each is one file, the layers' in turn.
- Two layers may have setup scripts or patches of the same name, and
  their order is the layers' and then the names'. Stored, each is
  numbered by its layer, 001-a.sh. A recipe of one layer keeps its
  names, so a stored one written again is byte for byte the same.
- A script that can be run stays so; everything is read-only, and
  schg on a FreeBSD machine, as the old house.conf was.
- The checks that look at other recipes (does the required container
  have one) are not made again when a stored recipe is read: it need
  not depend on a repository that has changed since.
- Links are refused on the way to a stored recipe, among its files and
  as its recipe file. What is read is a snapshot taken before the
  container first ran, as before.
- One file of a recipe may be 4 MiB at most, the limit the parser had.

## How it was verified

tests/check_recipe.c, CR23 to CR27 of tests/MATRIX.md; make check, the
gate, the FreeBSD cross-check. On FreeBSD: owed, with the change over.
