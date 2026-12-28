# shtetl configuration

How to write a recipe, and every setting of a machine. A whole
configuration to read beside this is
sprints/sprint-3/recipe-format/examples.

1. The configuration directory
2. A recipe
3. The recipe file
4. What each key says
5. Files and scripts
6. The quiz
7. Imports
8. What was made keeps its recipe
9. A system
10. shtetl.conf
11. Rolling on a schedule

## 1. The configuration directory

It is the filesystem marked `shtetl:space=config`:

    shtetl.conf            this machine's settings; may be missing
    foundations/NAME/      a foundation's recipe
    containers/NAME/       a container's recipe
    systems/NAME/          a system's recipe
    REPOSITORY/            a recipe repository, laid out the same way
    anything/else/         recipes to import

A **foundation** is FreeBSD built from source. A **container** is a jail
on a foundation. A **system** is a bootable FreeBSD on a foundation.

A name is made of letters, digits, `-` and `_`, begins with a letter or
a digit, and is not digits only. A container and a system cannot share a
name.

    shtetl show containers/web     the recipe, its imports merged in,
                                   each thing with where it came from
    shtetl show                    the machine's settings
    shtetl repo NAME REMOTE        a repository, added or changed; the
                                   next foundation build clones it

shtetl clones a repository once and never updates it. A recipe found in
two places, at the top and in a repository or in two repositories, is
refused.

## 2. A recipe

A recipe is a directory. Only the file `recipe` must be there.

| in it | foundation | container | system | what it is |
|---|---|---|---|---|
| `recipe` | yes | yes | yes | names and lists, section 3 |
| `files/` | | yes | yes | files copied in, at their own paths |
| `setup/` | | yes | yes | scripts run inside the new tree |
| `setup-host/` | | yes | yes | scripts run on the host |
| `derive/` | | yes | yes | scripts that remake generated files |
| `jail.options` | | yes | | lines added to its jail's config |
| `kernel.conf` | yes | | | lines added to the kernel config |
| `src.conf` | yes | | | the build's options, src.conf(5) |
| `patches/` | yes | | | patches to FreeBSD, applied by name |

Names that begin with `README` or a dot are passed over. Anything else
is refused.

A foundation takes only what says how FreeBSD is built. Packages, files
and scripts belong to what is made from it.

## 3. The recipe file

There are three kinds of line:

    name: words to the end of the line
    name {
        ...
    }
    word

A block's `}` has a line of its own, and so has a comment, which begins
with `#`. There is no quoting: all that follows `name:` is the value.

A list is written in either way:

    pkg: nginx git

    pkg {
        nginx
        git
    }

## 4. What each key says

| key | in | what it says |
|---|---|---|
| `import` | all | the recipes merged in before this one, section 7 |
| `ver` | all | the FreeBSD versions it fits |
| `branch` | foundation | the branch of FreeBSD's source; needed |
| `kernel` | foundation | the kernel config to start from; needed |
| `patches` | foundation | patch repositories elsewhere |
| `datasets` | foundation, container | the datasets it has |
| `pkg` | container, system | its packages |
| `derive` | container, system | generated files, and their source |
| `quiz` | container, system | what to ask when it is made, section 6 |
| `requires` | container | the containers it needs |

**`ver`** is one version or more, each after `>=`, `<=`, `>`, `<` or
`=`: `ver: >=15.1 <16`. All must hold. A create on a foundation that
does not fit is refused, and an update waits for one that does.

**`patches`** names repositories of patches. The recipe's own go in its
`patches/`.

    patches {
        github.com/someone/patches {
            ref: main
            dir: releng-15.2
        }
    }

**`datasets`** differs by kind. A foundation's are parts of the
operating system, each seen at its own path. Every version has its own,
and changes made in them are carried from one version to the next:

    datasets {
        usr/local
    }

A container's are its data, a name and where it is seen. They are
outside every version, so an update leaves them where they are:

    datasets {
        www: /usr/local/www
    }

**`requires`** names other containers, which must exist, and what is
seen of their data:

    requires {
        nginx {
            www: /www
        }
        postgres
    }

Here nginx's dataset `www` is seen at `/www`, read-only, and postgres
only has to run. When the machine starts, both are started first. A
dataset of one's own can be mounted inside a borrowed one, at `/www/app`
here; its owner and everyone who borrows it see it there too.

**`derive`** says which files a program makes from another, and
`derive/` holds the script that makes them, at the path of the source:

    derive {
        etc/master.passwd: etc/passwd etc/pwd.db etc/spwd.db
    }

When an update changes such a file and the container has changed it too,
shtetl merges the source and runs `derive/etc/master.passwd`, where it
would otherwise stop with a conflict in a file nobody can merge.

## 5. Files and scripts

When something is made, in this order:

1. The quiz is asked.
2. `setup-host/` runs on the host, with the new tree's path in
   `$SHTETL_ROOT`, its name in `$SHTETL_NAME` and its kind in
   `$SHTETL_KIND`.
3. The packages are installed.
4. `files/` is copied in, over what the packages put there.
5. `setup/` runs inside the new tree.

Each step does the imported recipes' part first, and runs scripts in the
order of their names. A script is run by `sh -e`, so the first command
that fails ends it. When a script fails, nothing is made.

None of this happens again. An update brings a new FreeBSD and newer
packages, and keeps every change made since.

shtetl writes a jail's config itself, each time it starts it:
`jail.options` only adds lines, and most containers have none. A
container uses the machine's own network until it says otherwise:

    ip4 = new;
    ip4.addr = "192.168.1.60/24";

The address goes on the card that shtetl.conf names, section 10.

## 6. The quiz

    quiz {
        address {
            ask: Its address on the home network
        }
        password {
            ask: Your password
            nostore
        }
    }

`shtetl create NAME --on FOUNDATION` asks every question before it makes
anything, and each needs an answer of one line. An answer can be given
with the command, and is not asked then:

    shtetl create web --on base address=192.168.1.60/24

- In `recipe`, `jail.options` and `files/`, write `@address@`.
- In `setup/` and `setup-host/`, write `$address`.

Only the names of the quiz are replaced, so other text with an `@` in it
is safe.

A `nostore` answer is for passwords and keys. It is hidden as it is
typed, reaches the setup scripts, and is not kept. A recipe that uses
one anywhere else is refused. Do not give one with the command: other
users of the machine can see a command's words.

From a file or a pipe, each line is an answer. shtetl-tui cannot ask
yet, and refuses to make what has a quiz.

## 7. Imports

    import: common/base common/web

An imported recipe is a directory like any other, merged in before the
one that names it. It is looked for in the same repository. A recipe of
your own reaches into a repository by its name:
`import: web/common/tls`.

What two recipes both say may be the same, never different:

- Lists are joined.
- `ver` must hold for all of them.
- Two that give one name different things are refused: a branch, a
  dataset's mount point, a file in `files/`.
- Scripts, `jail.options`, `kernel.conf`, `src.conf` and patches are all
  kept, the imported ones first.
- A question that several ask is asked once, in the first one's words.

For example, with these two:

    # common/web/recipe
    pkg: nginx
    datasets {
        www: /usr/local/www
    }

    # containers/site/recipe
    import: common/web
    pkg: git

`shtetl show containers/site` prints:

    # site: a container's recipe, its imports merged
    pkg {
        # common/web/recipe
        nginx
        # containers/site/recipe
        git
    }
    datasets {
        # common/web/recipe
        www: /usr/local/www
    }

## 8. What was made keeps its recipe

What is made keeps its merged recipe, with the answers that may be
stored, and shtetl reads only that from then on. So a change to a recipe
reaches what is made next, not what is there. A foundation is the same:
each build takes the newest FreeBSD of its branch, but a new patch or
another branch needs a new foundation.

A package added to a container by hand stays, and is updated by
`shtetl pkg NAME` with the rest.

## 9. A system

Nothing of the machine that builds a system is copied into it. Its
recipe has to give it all it needs to start and to run shtetl:

- its settings: `rc.conf`, `loader.conf`, users, ssh;
- the packages `pkg`, `libucl`, which shtetl is linked with, and `git`,
  which fetches FreeBSD's source;
- shtetl itself, zfs_rebase and zfs_rebase-picker.

`common/host` and `systems/golem` of the examples do this. A system's
packages are updated while the machine is in outer space, a copy of the
system in memory, so the network has to come up there as well.

A machine started by UEFI runs the boot loader on its EFI partition.
Before it restarts into a system, shtetl copies that system's loader
there, as `EFI/shtetl/a.efi` or `b.efi`, and has the firmware try it
once. When the system comes up, it becomes the default. When it does
not, reset the machine, and the loader before it is used. The machine's
own loader is never written.

## 10. shtetl.conf

This machine's settings, in the syntax of a recipe file. The file may be
missing, and each setting it does not give has its built-in value.

| setting | built-in | what it is |
|---|---|---|
| `properties.default` | `atime: off`, `compression: zstd`, `aclmode: passthrough` | ZFS properties of every dataset shtetl makes |
| `properties.lake` | none | the lake's, over those |
| `build.make_jobs` | `0` | make's `-j`; 0 is one for each processor |
| `roll.depth` | `0` | the saves an update replays: a count, or an age such as `30d`; 0 is all |
| `run.keep` | `2` | the versions of each container kept where it runs, less than `lake.keep` |
| `lake.keep` | `5` | the versions kept on the lake |
| `remotes.src` | `https://git.freebsd.org/src.git` | FreeBSD's source |
| `remotes.recipes` | none | recipe repositories, `NAME: REMOTE` each |
| `notify.program` | none | run when something stalls, the line `shtetl status` shows on its standard input |
| `outer.wait` | `3600` | the seconds shtetl waits in outer space, where it cannot start there, before it restarts the machine; 0 is none, -1 for ever |
| `jail.interface` | none | the network card containers' own addresses go on |

For example:

    run {
        keep: 3
    }
    remotes {
        recipes {
            web: https://example.org/web-recipes.git
        }
    }
    jail {
        interface: rge0
    }

`mountpoint`, `canmount`, `readonly` and `shtetl:` properties are
shtetl's own and refused. A program is an absolute path, or a path in
the configuration directory; it gets no arguments, and what it writes
goes to `/var/log/shtetl/notify.log`.

The file is read each time it is needed, so a change holds from then on.
While it has a mistake in it, what needs it is refused with the reason,
the start of a container too. `shtetl show` finds the mistake first.

## 11. Rolling on a schedule

`shtetl roll FOUNDATION` builds the newest FreeBSD of its branch, and
the containers on it follow by themselves. A system waits until it is
rolled by name, since the machine restarts. To roll a foundation every
Sunday at 03:00, add a line to /etc/crontab:

    0  3  *  *  0  root  /usr/local/sbin/shtetl roll base --scheduled

With `--scheduled`, a foundation that has stalled is left alone, since
only a roll by hand lifts a stall. shtetl-tui shows the schedule where
the line has this form and is in /etc/crontab.
