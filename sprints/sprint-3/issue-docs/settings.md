# shtetl.conf in the new syntax, and the old format taken out

Step 4's second half. The commit is "site: shtetl.conf in the new
syntax, the old format gone".

## What was built

- shtetl.conf is read with the recipes' own reader (src/core/lines.c)
  and checked by one table in src/core/site.c: a key is a value, a
  block of keys, or a block of names. Every value is a line of text;
  the few that are numbers are read as numbers where they are used.
- The built-in settings are written in the same syntax and go through
  the same reader.
- `shtetl show` prints the settings with the file each came from, and
  `shtetl show RECIPE` the merged recipe, both by the one writer.
- `shtetl repo NAME REMOTE` writes shtetl.conf by that writer too.
- Taken out: parse.c, schema.c, cascade.c, show.c, sh_shaken_read,
  their four test programs, docshow.c and tools/doccheck.py, and the
  parts of tree.c only they used (lists, numbers, heredoc marks).

## Decisions

- shtetl.conf holds no recipe keys any more: `ver`, `pkg` or a
  `container` block there is an invalid key. What every recipe should
  have is a recipe to import.
- `properties` takes `default` and `lake`. The old check took `run`,
  `config` and `build` too, which nothing ever read; a setting that
  does nothing is now refused.
- Patches and remotes elsewhere are checked by one function,
  sh_syn_remote, in place of one that sorted three kinds of place.
- docs/configuration.md still describes the old format, and says so at
  its top. Its examples were run by make check through the old show;
  that is out until the guide is written again (step 12), which should
  have its examples run as these were (tools/doccheck.py, in git).

## How it was verified

make check on the mac, 24 programs; the gate; the FreeBSD cross-check.
leaks(1) on the site, daemon, recipe, src, roll, house, hroll and
notify tests finds nothing: libucl's 96 bytes went with parse.c. In
tests/MATRIX.md family CS is written again; CP, CK, CC and CW are
retired, and I5 - I8 and I15 are CR26 and CR27.

On FreeBSD: tests/box/build.sh at 47e6a2b, 249 ok, 0 failed
(issue-docs/box-runs.md). Systems are step 11's.
