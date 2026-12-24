# m5-syntax: root, data and requires

## What was built

This is Q-S1, which the author adopted on 2026-12-23 with `requires`
in place of the proposal's `sees` (plan 18,
recipe-syntax-proposal.md). The cells CK26 to CK28, CC54 to CC56 and
NS17 to NS21 of tests/MATRIX.md were written first (d784590). It was
built on the mac. The box run is owed together with m5-nest's Q-N2
(c1) and Q-N3 (b), as the ruling asked for one run of all three.

1. The keys (schema.c, schema.h). `datasets` is gone, and a recipe
   that gives it is refused with "datasets: invalid key". `root`
   takes its place for every kind, with the same entries: `true`,
   `{}` or ZFS properties. `data` is new, for containers only. Its
   entries take the same properties and also `in`, which is checked
   by the new sh_syn_in (syntax.c) as a container name, a colon and a
   dataset path. An entry of `requires` is now `true` or a list of
   dataset paths, `requires { nginx = [ "www" ]; }`, and each path is
   checked as a dataset path. An element given twice in one list is
   refused as "duplicate entry". The object form `nginx { datasets =
   [...] }` is refused, since it has no field any more.
2. The merge (cascade.c mg_entry). Two lists for one required
   container are now merged as their union, each element keeping the
   file it came from, so that `shtetl show` names it. `true` over a
   list keeps the list, and a list over `true` replaces it. A data
   entry's property may be given again in a nearer file, with a
   warning, as a root entry's may, but `in` given in two files is
   refused as "already defined" (CC54, CC55).
3. The checks on the merged recipe (cascade.c ck_data). The `in` of
   a data entry must name a container and a dataset that the recipe
   requires of it, or it is refused as "O:D: not required". An `in`
   on an entry that lies below another data entry is refused as
   "below data.P", since the entry above already places it. A data
   entry that is not placed, by its own `in` or by one above it, and
   whose path lies below a dataset the recipe requires, is refused as
   "below a required dataset", because it would sit inside the other
   house's dataset in this jail alone (CC56).
4. The names in ZFS (house.c make_datasets, make_props). An own
   dataset K is now always data/H/K, whatever its place in the jail.
   A placed one carries shtetl:in O and shtetl:at P, where P is the
   path that O's dataset D has in a jail, read from the run's
   datasets when the house is made. The datasets below it inherit
   both. So apache's `apache { in = "nginx:www"; }` is
   data/apache/apache, with shtetl:at www, and `apache/cache` below it
   is data/apache/apache/cache (NS17, NS18). nested_in(), which found
   the house from the path, is gone.
5. The views (house.c cands, house_views). struct cand gained
   c_path, the dataset's path in a jail: shtetl:at followed by its
   path below data/H when shtetl:at is set, or that path alone. The
   two properties are read each on its own, so a dataset with neither
   is simply not placed. The views use c_path for nesting, sorting,
   the collision message and the path in the jail's block. cand_of()
   finds a house's dataset by its data key, for the required list and
   for `in`.
6. The create (house.c make_datasets). The run's datasets are read
   once, and every required dataset must be among them, as before
   (required() is gone; cands and cands_want are called directly). A
   data entry that the version has as a dataset is then refused as
   "data.K: in the version" (NS20). After that, the merged recipe's
   root properties are set on the version's clones (root_props), and
   a root entry that the version lacks is refused as "root.K: no such
   dataset" (NS21). All three refusals come before data/H is made, so
   nothing is left to undo.
7. The roll (house.c roll_root, roll.c). A roll sets the merged
   recipe's root properties on the new version's clones, in a step
   "root" just before the derivations, since a clone takes none of
   its origin's own properties (NS21). A foundation's roll reads
   `root` where it read `datasets`.

zvalue() now turns a recipe's bool into on or off for both
make_props and root_props, which had each written the conversion.

## Decisions beyond the ruling

- An empty list in requires is taken as `true`, which means a
  container and none of its data, as wants() already treated it.
- The path P that shtetl:at holds is read from the run, not from the
  other recipe, for the reason that plan 7.5 gives for the required
  datasets: the run is authoritative, and the other house may have
  been made from an older recipe. When O's D is itself placed, P is
  its own path in a jail, so a chain of placements is followed.
- A data path inside the version's tree that is not a dataset of the
  version, such as `var/db/postgres` below the foundation's `var`, is
  allowed, as it was (NS19, Y4).

## Findings, not built

1. The shaken foundation.conf in a foundation version made before
   this change holds `datasets`. A house made on such a version
   stacks its recipe on that file, and the file is now refused as
   "datasets: invalid key". Nothing is released, so nothing is kept
   for it, but any foundation version on the box or on a person's
   machine that predates this change must be rolled anew before a
   house is made on it.
2. `shtetl show --on F`, which would show a container's recipe
   stacked on a foundation's, is deferred (sprints/future-work.md,
   "A recipe shown on a foundation").
3. The guide used to say that a container's dataset properties were
   set on its version's clones. That was never built until now, and
   root_props is the first code that does it.

## Tests

- check_schema: test_paths (root, as datasets was) and test_data
  (CK26 to CK28), with "datasets: invalid key" and the old requires
  object refused.
- check_cascade: test_data, containers a to i (CC54 to CC56).
- check_show, check_roll, check_parse and tests/src-fixture.sh: root
  in place of datasets.
- check_house: the create sets the foundation's and the house's root
  properties (NS21); test_nest has the new names, shtetl:at, the
  inherited placement of apache/cache and its view in every jail
  that sees www (NS17, NS18), "data.var: in the version" (NS20) and
  "root.nope: no such dataset" (NS21).
- check_hroll: a roll sets the new foundation's and the house's root
  properties on the new version and not on the old (NS21); the
  nesting tests use the new syntax and names.

## Verification

On the mac, `make check` passed: 21 unit suites, and doccheck ran 40
commands in 17 examples of the guide. `make gate` was clean.

The box ran once for this issue and m5-nest's (c1) and (b), on
shtetl-dev on 2026-12-23. tests/box/results/20261224T021206Z.log, the
unit tests on FreeBSD and families Z and A at 215b4f2, ends "== 146
ok, 0 failed". tests/box/results/build-20261224T021341Z.log, at the
same commit, ends "== 166 ok, 0 failed". Every recipe in that run is
written in the new syntax, and every foundation and container is made
anew from it. s2app's www is `data`, and s2php gives `requires` as a
list and places its php with `in`. NS17 passes there: s2php's php
carries shtetl:in s2app and shtetl:at www. Finding 1 does not arise
on the box, since each run destroys the foundation it made before.

## Commits

- d784590 matrix: the recipe syntax, Q-N2 (c1) and Q-N3 (b), before
  their code
- 0cad762 m5-syntax: root, data and requires
- 215b4f2 m5-box: NS26 and NS34, the live view and the stranding
  revert, whose run covers this issue too
- the commit of the box logs, the worklogs and the tracker
