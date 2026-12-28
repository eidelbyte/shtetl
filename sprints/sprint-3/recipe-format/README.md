# The new recipe format

The format as it was designed, and built since; docs/configuration.md is
the guide to it. `examples/` is a whole configuration in the format;
read it first. How it was built is in ../implementation-plan.md, with
the author's rulings.

## A recipe is a directory

    containers/workspace/
        recipe          names and lists: packages, datasets, the quiz
        files/          files copied into the tree, at their own paths
        setup/          scripts run inside the new tree
        setup-host/     scripts run on the host, tree in $SHTETL_ROOT
        derive/         scripts that remake generated files
        jail.options    a container's own lines of its jail's config
        kernel.conf     a foundation's kernel config lines
        src.conf        a foundation's build options
        patches/        a foundation's patches to FreeBSD

A foundation is a FreeBSD build and takes only what says how to build
it: `kernel.conf`, `src.conf`, `patches/`, and the keys below that are
marked for it. Packages, files and scripts belong to the containers and
systems made from it, and are refused in a foundation.

Only `recipe` must exist. Anything else in the directory is refused,
but for names that begin with README or a dot. No script, config or
patch is ever written inside another file, so there are no heredocs.

shtetl writes a container's whole jail config itself, at each start.
`jail.options` only adds lines to it, and most recipes have none.

## The recipe file

Three kinds of line:

    name: words to the end of the line
    name {                  a block, closed by a } on its own line
    word                    in a block, a word alone

A list is written either way: `pkg: nginx git`, or a block with one
name to a line. There is no quoting and no include. A comment has a line
of its own, starting with `#`: everything after `name:` is the value.

| key | in | says |
|---|---|---|
| `import` | all | the recipes merged in before this one |
| `ver` | all | the FreeBSD versions it fits; all must hold |
| `pkg` | container, system | packages |
| `derive` | container, system | a source file, and the files made from it |
| `quiz` | container, system | what to ask when it is made |
| `datasets` | foundation, container | what it owns, and where |
| `requires` | container | what it borrows, and where |
| `branch` | foundation | the FreeBSD branch it is built from |
| `kernel` | foundation | the kernel config to start from |
| `patches` | foundation | patch repositories elsewhere |

Imported recipes are joined. Two that say the same thing are fine, and
two that say different things about one name are refused.

An import is found in the same repository as the recipe that names it.
Your own recipes, outside any repository, reach into one by its name:
`import: web/common/tls`.

## The quiz

    quiz {
        address {
            ask: Its address on the home network
        }
        password {
            ask: Your password
            nostore
        }
    }

Every question is asked before anything is built, and every one needs
an answer of one line. A question two imported recipes both have, by
its name, is asked once.

- In `recipe`, `jail.options` and `files/`, `@address@` is the answer.
  Only the quiz's own names are replaced; other text is left alone.
- In `setup/` and `setup-host/`, `$address` is, an environment
  variable.
- `shtetl create NAME --on FOUNDATION` asks the questions. An answer may
  also be given with the command, `address=192.168.1.60/24`, and is not
  asked then; a `nostore` one is better not, as other users of the
  machine can see a command's words.
- A `nostore` answer reaches the setup scripts and nothing else. It is
  not shown as it is typed, and shtetl does not keep it. A recipe that
  uses one anywhere else is refused.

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
        # its dataset www, seen here, read-only
        nginx {
            www: /www
        }
        # no data of its, only that it runs
        postgres
    }

A required container must exist and is started first. A dataset of
one's own whose mount point is inside a borrowed one is nested in it:
the owner and everyone else who borrows that dataset see it too,
read-only. This replaces `in = "nginx:www"`.

## Making a container or a system

1. The quiz.
2. `setup-host/`
3. Packages.
4. `files/`
5. `setup/`

Each step does the imported recipes' part first, and scripts run in
the order of their names. A script that fails ends the making, and
nothing is left of it. All of this happens once.

## shtetl.conf

It holds this machine's settings only: pools, repositories, the
network card. What it held as a default recipe is an ordinary recipe
in the repository, `common/base`, and those that want it import it.

## The flattened recipe

What was made holds its flattened recipe: every import merged, every
stored answer kept and filled in, scripts and files included. From
then on shtetl reads that and never the repository, which may change
at any time. So an update to a new foundation asks nothing, runs no
setup, and updates the packages the flattened recipe lists.

A foundation is the same: every build is from the flattened recipe it
was first made with. New FreeBSD commits on its branch arrive with
each build; a new patch, or another branch, does not.

Bringing a changed recipe to something already made is an act of its
own, the recipe update, which is not designed yet.
