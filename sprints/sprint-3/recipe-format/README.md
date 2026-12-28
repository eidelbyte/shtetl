# A new recipe format: a draft to mark up

Nothing here is built, and nothing in shtetl reads it. The directory
`examples/` is a whole configuration in the proposed format. Read the
examples first; this page explains them. What needs a decision is in
open-questions.md.

## A recipe is a directory

    containers/nginx/
        recipe          names and lists: packages, datasets, needs
        files/          files copied into the tree, at their own paths
        setup/          scripts run inside the new tree
        setup-host/     scripts run on the host, tree in $SHTETL_ROOT
        ask/            scripts run inside, with a terminal: the quiz
        derive/         scripts that remake generated files
        jail.conf       a container's jail options
        kernel.conf     a foundation's kernel config lines
        src.conf        a foundation's build options
        patches/        a foundation's patches to FreeBSD

Only `recipe` must exist. No shell, config or patch is ever written
inside another file, so there are no heredocs.

## The recipe file

Three kinds of line, and `#` comments:

    name: word word         a name and its words
    name {                  a block, closed by a } on its own line
    word                    in a block, a word alone

A list is written either way: `pkg: nginx git`, or a block with one
name to a line. There is no quoting, no variable and no include.

| key | in | says |
|---|---|---|
| `import` | all | the recipes merged in before this one |
| `ver` | all | the FreeBSD versions it fits; all must hold |
| `pkg` | all | packages |
| `datasets` | foundation, container | what it owns, and where it is seen |
| `requires` | container | what it borrows, and where it is seen |
| `derive` | all | a source file, and the files made from it |
| `branch` | foundation | the FreeBSD branch it is built from |
| `kernel` | foundation | the kernel config to start from |
| `patches` | foundation | patch repositories elsewhere |

## Datasets

    datasets {
        NAME: /MOUNT/POINT
    }

A foundation's datasets are parts of the operating system: every
version has its own, and changes in them are carried over. Such a
dataset is seen at its own path, so it gives no mount point.

A container's are its data: updates leave them where they are.

There are no properties. shtetl.conf's still hold for the machine.

## What a container requires

    requires {
        nginx {
            www: /www       # its dataset www, seen here, read-only
        }
        postgres            # no data of its, only that it runs
    }

A required container must exist and is started first. A dataset of
one's own whose mount point is inside a borrowed one is nested in it:
the owner and everyone else who borrows that dataset see it too,
read-only. This replaces `in = "nginx:www"`.

## Making a new version

In this order, each step doing the imported recipes' part first:

1. `setup-host/`
2. packages
3. `files/`
4. `setup/`
5. `ask/`

Scripts of one directory run in the order of their names. An answer
to `ask/` is written into the tree by the script itself. shtetl
neither sees it nor keeps it.

All of this happens once, when the container or system is made. An
update is a roll onto a new foundation: it asks nothing, and it
carries what is in the tree, the recipe's files and yours alike.
Bringing a changed recipe to something already made is an act of its
own, for later (see Rulings). Whether a roll ignores a changed recipe
altogether, which it does not today, is in open-questions.md.

## What is shared and what is yours

A recipe others can use holds no address, host name, key or
password. It goes in `common/`. Yours imports it and adds what is
true of your machine alone. In the examples, `common/host` and
`common/workspace` could be anyone's; `systems/golem` and
`containers/workspace` are one person's.

## What this changes in shtetl

- The parser and the merging of files are written again; libucl is
  no longer needed.
- The merged recipe that each version carries is one UCL file today.
  It has to hold the scripts and files too.
- The code that places datasets in jails takes mount points, and
  finds nesting by them instead of by `in`.
- `requires` starts containers in order. It does not today.
- `ask/` needs a terminal while a version is made.
- shtetl.conf holds the machine's settings in UCL, and has to move to
  the same syntax or libucl stays.

## Rulings

The author, 2026-12-27:

- Whole files in a recipe: "yes. This was even in a plan ages ago".
- The quiz and updates: "update to house doesn't rerun quiz, as
  that's just a foundation roll. If the user gets an update to the
  repo, well I suppose we should build that in, like [recipe update]
  in the UI, but I don't think it's work to be done now. future for
  sure."
- The syntax: "our own syntax is fine. We could write a neovim plugin
  at some point."

For the recipe update, when it is built: a version carries the recipe
it was made from, files included. A file in the tree that is the same
as that recipe's was never edited; one that differs was.
