# Sprint 3: the new recipe format (plan for review)

Recipes are UCL files today. This sprint replaces them with the format
of recipe-format/README.md: a directory for each recipe, real files
for scripts and config, one `datasets` key, and a quiz. Nothing is
released, so the old format is removed and not converted.

## What the code is like now

- One module, src/core/parse.c, knows that recipes are UCL. It hands
  the rest a plain tree, so a new syntax replaces that module alone.
- The merging of files is src/core/cascade.c, and the keys are
  src/core/schema.c. Both change with the keys.
- The daemon's facts, which the TUI shows, are written and read with
  libucl as well. They are not recipes and stay as they are, so shtetl
  still links libucl.
- A container's merged recipe is already read from a snapshot taken
  before the container first ran, never from its live tree. A jail's
  config can run commands on the host as root, so this must stay.

## Steps

Each is one commit or a few, tested on the mac first. The last column
is what also needs a FreeBSD machine.

| | step | what it does | box |
|---|---|---|---|
| 1 | pkg save | `shtetl pkg NAME` takes its one snapshot before it updates, not after (tested) | shtetl-dev |
| 2 | syntax | the three kinds of line, read and written (built) | |
| 3 | recipes | a recipe read as a directory; imports merged; the keys of the table; the result shown (built) | |
| 4 | flattened | the flattened recipe is a directory in what was made; rolls read it and not the repository; shtetl.conf in the new syntax; `shtetl show` (tested) | shtetl-dev |
| 5 | making | `files/`, `setup/`, `setup-host/` and `derive/`, once, when it is made (tested) | shtetl-dev |
| 6 | datasets | own mount points; borrowed datasets at a path of the borrower's; nesting found by path; `in` removed (tested) | shtetl-dev |
| 6a | foundations | a foundation takes build configuration and nothing else; `shtetl pkg` is for containers alone (tested) | shtetl-dev |
| 7 | order | a required container is started first (tested) | shtetl-dev |
| 8 | quiz | the questions, the answers filled in, `nostore`; asked by the command (tested) | shtetl-dev |
| 9 | the form | the quiz in the TUI, when something is made there (tested) | shtetl-dev |
| 10 | network card | `jail.interface` in shtetl.conf, written into each jail's config (tested) | shtetl-dev |
| 11 | a system | common/host and a system made from it, booted (tested) | shtetl-sys |
| 12 | the guide | docs/configuration.md written again and recipes.html; shtetl-recipes in the new format (done) | |
| 13 | restore a save | `shtetl restore NAME SAVE`: the container stopped, its active version and its data taken back to that snapshot, on the lake too, and started; not frozen (tested) | shtetl-dev |
| 14 | the obj caches | a foundation's obj cache in the build space, not the lake (tested) | KIDON |
| 15 | what a dataset hides | a warning at a create whose recipe mounts a dataset where the version has files; next, once golem is up | |
| 16 | no empty data | data/H made only for what has datasets of its own; later | |

After step 6a the order is 8, 11, then shtetl-recipes in the new format
(of 12), then golem itself; 10, 7, 9, 13 and the rest of 12 come after
golem (the author, 2026-12-28).

Steps 2 to 6 replace the old format, and shtetl makes nothing new
between them, so they reach v2 together, from branch recipe-format.

## What gets simpler

- A roll no longer compares old and new scripts to find those that
  have not run.
- A foundation has no packages, files or scripts: no foundation pkg
  roll, no comparing of a container's packages with its foundation's,
  and nothing of a foundation's to lose when FreeBSD is installed again.
- The default recipe goes, with its rules: it is a recipe to import.
- `root`, `data`, `in`, and properties on datasets go.

## Not in this sprint

- The recipe update. Until it is there, a change to a recipe reaches
  nothing already made, and an address given in the quiz is changed
  only by making the container again. A foundation takes no new patch
  and no new branch either. For a foundation the recipe update is the
  simple half, since nobody edits one by hand: read the repository
  again, then build.
- Uninstalling a package that left the recipe.
- An editor plugin for the syntax.
- A system's own datasets.

## Risks

- Step 6 changes how datasets are placed in jails, code that is
  delicate and well tested. Its tests are planned in tests/MATRIX.md
  before it is written.
- `nostore` answers pass from the command to the daemon and on to a
  script's environment, which root on the host can see while it runs.
  They must never reach a log.

## Rulings

The author, 2026-12-27:

- Whole files in a recipe: "yes. This was even in a plan ages ago".
- Updates and the quiz: "update to house doesn't rerun quiz, as
  that's just a foundation roll."
- The syntax: "our own syntax is fine. We could write a neovim plugin
  at some point."
- Packages: "removing a package from the recipe doesn't uninstall it.
  recipe pkg is read during updates only to auto-update those
  packages."
- shtetl pkg: "we should just take the snapshot before pkg update
  happens."
- The quiz: "quiz: question, answer variable, nostore ... Then, the
  rest of the config can use the populated answer variable. The
  written quiz result is a part of the flattened recipe in the final
  house. Then, on update, the recipe quiz answers are pre-populated
  into the next quiz form, if storing them is valid."
- The repository: "let's use the flattened recipe for all non-update
  needs. The main recipe repo is considered mutable, and we shouldn't
  rely on it post-creation, except to get back to the newest version
  during a recipe update reconciliation (which we haven't mapped out
  and won't be worrying about yet)."
- Empty answers: "let's just not allow empty answers."
- Foundations: "a foundation should not read the repo every build. it
  should use the stored recipe. This way everything behaves the same
  way."
- The default recipe: "let's just put shtetl.conf in the recipe repo
  as a base recipe to import."
- Going back to a save or to a package update's snapshot: "shtetl
  restore NAME SAVE seems fine, sure".
- What a foundation is: "I think we shouldn't accept really any
  scripts, or pkgs, or really anything except build configuration.
  Really, this is because this is the best way to keep foundations
  working in a way that works as the base for the system." It replaces
  the ruling before it, of a rebase layer in each foundation. And,
  2026-12-28: "Datasets in foundations makes sense".
- The obj caches, 2027-01-01, told that compiling writes to the lake:
  "we have a build space right? let's move this and the build
  artifaces into it so we can put all this on the ssd, yes".
- What a dataset hides, 2027-01-01: "we should write that warning, but
  we will get golem up on the known good code first. but that's a do
  next level priority, yes. Let's also remove /usr/local from the
  foundation dataset set". A dataset where the version has a dataset
  is refused at the create already (NS20); where it has only a
  directory, with files in it or not, nothing is said, and with
  /usr/local a directory again that is so for it too.
  The refusal is narrow, as the author pointed out the same day: it
  compares a path with the version's datasets, for the same path only,
  and at the create only. So /usr/local/www inside a dataset
  /usr/local is not seen, nor files that a later version of the
  foundation brings to a path that is mounted over. The warning looks
  at what the version has at the path instead, and both at the create
  and at each roll.
- No empty data, 2027-01-01, of golem's data/golem: "let's make a
  future issue to not make this if it'll go empty and unused. and make
  it when needed". It is made for every house on purpose now (Y3), so
  that no stage asks whether it is there: a save, a pkg upgrade, a
  restore, the trim, the saves offered (RS1) and the beam all take it
  as given. To settle first: how those stages take its absence without
  a branch in each. Only a create makes own datasets, so "when needed"
  is at the create, until a roll can add one.
