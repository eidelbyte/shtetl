# recipes: a recipe read as a directory, and merged

## What was built

src/core/recipe.c: `sh_rec_resolve` reads a recipe's directory with
every recipe it imports, checks each, and merges them; `sh_rec_show`
prints the result with the file each run of values comes from. It
stands beside cascade.c and schema.c, which everything still uses, so
that each commit works; the steps that read the flattened recipe and
make things from it change over, and those two go then, with
parse.c's recipe side. shtetl.conf moves to the new syntax at the same
time, since cascade.c reads it too.

lines.c gained the reading of a file, which parse.c now uses as well.

## Decisions on the way

- One rule merges everything: what two layers say alike is said once,
  blocks are joined, what differs is refused. There are no overrides
  and so no warnings. The one exception is a question two layers ask,
  which keeps the first one's words; if either says nostore, it is.
- A file that two layers put at one path in files/ or derive/ is
  refused, by the same rule. Setup scripts of one name in two layers
  are two scripts, and both run. jail.options, kernel.conf and src.conf
  are pieces, one from each layer.
- Anything in the directory that is no part of a recipe is refused, so
  that a misspelt setpu/ is not passed over in silence. Names that
  begin with README or a dot are for people and editors, and are.
  Links are refused.
- From the top, `import: web/common/tls` reaches into the repository
  web, and what that recipe imports is found in web. The old format
  could not do this, and yours-imports-the-shared-one needs it.
- `kernel` is a config of FreeBSD's own, GENERIC or MINIMAL; a recipe's
  own lines are its kernel.conf. A foundation must say it, there being
  no default recipe to.
- A remote patch source keeps `ref` and `dir`, in a block.

## How it was verified

tests/check_recipe.c, family CR of tests/MATRIX.md, each refusal held
to its whole text; every recipe of recipe-format/examples resolved;
make check, the gate, the FreeBSD cross-check; leaks.

## For the next issues

- Where a nostore answer is used (jail.options, files/) is the quiz
  step's to refuse.
- Setup scripts of one name in two layers need names of their own in
  the flattened recipe.
