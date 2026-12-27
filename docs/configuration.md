# shtetl configuration

Every configuration option shtetl takes, how a file is read, and how
the files of a recipe stack. The language was built on shtetl's first
history and is carried as it was (sprints/sprint-1/implementation-plan.md
5, "plan" below). For UCL itself, the format, see ucl-primer.md.

Every example here is run. `tools/doccheck.py` (`make doc`, part of
`make check`) builds each example's configuration root from the
files shown, runs each command and compares what it prints with what
is shown, so the outputs below are shtetl's own. A command is written
as a person types it, `shtetl show RECIPE`, which asks the daemon;
the check runs the daemon's show itself over the example's root
(tests/docshow.c), since there is no daemon where the check runs.

Reading, checking and stacking, and `shtetl show`, are built. What a
key does when a foundation is built or a house made (the kernel
config and src.conf shtetl writes, the patches applied, the commands
run) comes with the milestones that do it (plan 13).

Contents:

1. Files
2. Reading a file
3. shtetl.conf: the settings
4. Recipe keys
5. How the files of a recipe stack
6. The default: shtetl.conf
7. Checks after the merge
8. Messages, warnings and exit status
9. Summary: when two files give the same thing

## 1. Files

The configuration root is zconfig, the filesystem the person marks
with `shtetl:space=config` (plan 4); shtetl reads it where it is
mounted:

    <config root>/
        shtetl.conf            the site's settings, and the default recipe
        foundations/F.conf     a foundation's recipe
        containers/X.conf      a container's recipe
        systems/S.conf         a system's recipe
        any/other.conf         files recipes import
        REPO/                  a recipe repository, laid out as the top

A recipe is named by its path without `.conf` (`.conf` may be given
too): `foundations/generic`, `containers/nginx`, `systems/router`.
Its directory says its kind; its name, the file's name without
`.conf`, takes letters, digits, `-` and `_`, and begins with a letter
or a digit, since it is a dataset's name, a jail's name and a file's
name at once; a name of digits only is refused, since jail(8) takes
it for a jail's id. A container and a system are both houses, named
by that name alone, so `shtetl create NAME` refuses a name that both
`containers/` and `systems/` give, `NAME: a container and a system`.
Files in other directories are not recipes; a
recipe names them in `import`, by their path in the root, `.conf`
included.

A system is its recipe's alone (plan 18, 2026-12-24): nothing of the
machine that runs it is copied into its versions. So a system's
recipe gives each version what the machine needs, both to boot as
itself and to run shtetl. To boot, a version needs the machine's
settings: its rc.conf, loader.conf, fstab and hostid, its users, and
its ssh host keys. A `commands-external` piece can copy them from the
root the machine runs into `$SHTETL_ROOT`, and the copied rc.conf
keeps `shtetl_enable="YES"`. To run shtetl, a version needs shtetl
itself; pkg, which shtetl runs for every recipe's packages; libucl,
which shtetl links; and zfs_rebase with zfs_rebase-picker, which a
roll's replay runs. Without pkg, pkg(7), the base system's stub,
installs pkg onto the running root at the first package step, and the
system's next roll meets that change to pkg's database as a conflict.
The packages may be the system's own or its foundation's, since a
version's packages are installed before its first snapshot. For
example, with shtetl installed from a checkout:

```ucl
pkg = [ "pkg", "libucl" ];
commands-external {
    machine = <<EOD
cd / || exit 1
for f in etc/rc.conf boot/loader.conf etc/fstab etc/hostid \
    etc/group etc/master.passwd etc/ssh/ssh_host_*; do
	cp -p "/$f" "$SHTETL_ROOT/$f" || exit 1
done
pwd_mkdb -p -d "$SHTETL_ROOT/etc" "$SHTETL_ROOT/etc/master.passwd"
EOD
    shtetl = <<EOD
make -C /root/shtetl install DESTDIR="$SHTETL_ROOT" &&
    cp -p /usr/local/sbin/zfs_rebase /usr/local/sbin/zfs_rebase-picker \
    "$SHTETL_ROOT/usr/local/sbin/"
EOD
}
```

The top holds the site's own recipes. Each recipe repository
`remotes.recipes` names (section 3) is a directory of zconfig named for
its remote, laid out as the top is; shtetl clones one that is missing,
with the foundations' builds, and never updates one, so a recipe changes
when the person changes it. `shtetl repo NAME REMOTE` adds one, or
changes the remote of one named already: it writes shtetl.conf again
with NAME under `remotes.recipes`, and the next foundation build clones
it. The file is written whole from the settings shtetl reads in it, so
its values and their order are kept and its comments and layout are not.
A recipe is looked for at the top and in each repository, and is found
in one: the same recipe in two places is refused, as a redefinition is
(section 5). Its imports, and the paths it gives (a kernel config, a
patches directory), are read in the place it is in; shtetl.conf's, at
the top.

`shtetl show RECIPE` prints a recipe with its files merged, each
value with the file it came from. `shtetl show`, with no recipe,
prints the site's settings.

<!-- example: repositories -->

```ucl
# shtetl.conf
remotes {
    recipes {
        web = "https://git.example.org/web-recipes.git";
    }
}
pkg = [ "sudo" ];
```

```ucl
# containers/base.conf
pkg = [ "tmux" ];
```

```ucl
# web/containers/nginx.conf
import = "common/tls.conf";
pkg = [ "nginx" ];
```

```ucl
# web/common/tls.conf
pkg = [ "py311-certbot" ];
```

```ucl
# web/containers/base.conf
pkg = [ "vim" ];
```

```console
$ shtetl show containers/nginx
# web/containers/nginx.conf: a container's recipe, its layers merged
# layers, nearest last: shtetl.conf, web/common/tls.conf, web/containers/nginx.conf
pkg {
    sudo = true;  # shtetl.conf
    py311-certbot = true;  # web/common/tls.conf
    nginx = true;  # web/containers/nginx.conf
}
$ shtetl show containers/base
shtetl: web/containers/base.conf: already defined in containers/base.conf
```

`containers/nginx` is the web repository's, and its import is read
there: `web/common/tls.conf`. `containers/base` is both the site's
and the repository's, which is refused.

A foundation rolls when the person runs `shtetl roll F`. To roll it
on a schedule, the person adds a line to the host's crontab; no
recipe holds a schedule. The line runs the roll with `--scheduled`,
which a stalled foundation refuses (`shtetl: generic: stalled`),
since only the person's own `shtetl roll F` lifts a stall. This line
rolls generic every Sunday at 03:00:

    # /etc/crontab
    0   3   *   *   0   root   /usr/local/sbin/shtetl roll generic --scheduled

A scheduled roll builds a new version even when nothing has changed,
and every container on the foundation then rolls onto it.

`shtetl facts`, which shtetl-tui shows, reads each foundation's
schedule from /etc/crontab as cron reads that file: a line whose
command is `shtetl`, or a path ending in `/shtetl`, then `roll`, the
foundation and `--scheduled`, as four words, after the user and any
of cron's `-n` and `-q`. Its schedule is shown as written, the five
fields or an `@` word such as `@daily`. A line in another form, or
in another crontab, rolls the foundation all the same, but shtetl
does not know it as the foundation's schedule.

## 2. Reading a file

Each file is read alone, by libucl, under rules stricter than UCL's
own:

| rule | why |
|------|-----|
| a key written twice in one file is an error | UCL would make it a list, or merge two objects, without a word |
| no macros (`.include`, `.priority`, any `.name` where a key would stand) | an include with priorities makes the result depend on numbers scattered across files; `import` does it in the open |
| no variables: `$` is literal | nothing is expanded behind the reader's back |
| the file holds keys at its top, not a bare value | a recipe is an object |
| at most 4 MiB, nested at most 64 deep, no NUL byte | a configuration file is small |

A problem libucl finds is reported with the file's line; a problem
shtetl finds afterwards, with the file and the key's path
(`data.www.recordsize`), since libucl keeps no line on what it
builds and a key's path names one place in a file. Every file is
read and checked before anything merges, and every problem in every
file is reported, not only the first.

UCL reads an unquoted `15.1` as a number, `1M` as 1000000 and `30d`
as a number of seconds. Where shtetl wants a string, a number is
refused: "must be a quoted string".

<!-- example: reading -->

```ucl
# containers/twice.conf
pkg = [ "nginx" ];
pkg = [ "git" ];
```

```ucl
# containers/macro.conf
.include "common/web.conf"
pkg = [ "nginx" ];
```

```ucl
# containers/many.conf
ver = 15.1;
pkgs = [ "nginx" ];
src_branch = "releng/15.1";
requires = [ "web.1" ];
pkg { nginx = true; git = false; }
data { www { recordsize = 1M; } }
```

```console
$ shtetl show containers/twice
shtetl: containers/twice.conf:3: duplicate key
$ shtetl show containers/macro
shtetl: containers/macro.conf:2: macros are illegal
$ shtetl show containers/many
shtetl: containers/many.conf: ver: must be a quoted string
shtetl: containers/many.conf: pkgs: invalid key
shtetl: containers/many.conf: src_branch: valid only in foundation recipe
shtetl: containers/many.conf: requires[0]: invalid container name: only letters, digits, - and _ allowed
shtetl: containers/many.conf: pkg.git: dropping values is illegal
shtetl: containers/many.conf: data.www.recordsize: must be a quoted string
$ echo $?
1
```

The last file has six problems, and all six are reported: `ver` and
`recordsize` are numbers where strings belong; `pkgs` is no key;
`src_branch` is a foundation's key; `web.1` is no container's name;
and `false` would drop a value (section 5).

shtetl does not refuse bytes outside ASCII in a value; a package's,
a dataset's or a label's name takes only the characters given for it
in section 4.

## 3. shtetl.conf: the settings

shtetl.conf holds two things. Its sections, `properties`, `build`,
`roll`, `run`, `lake`, `remotes`, `notify` and `outer`, are the
site's settings: about this machine, never about a recipe. Every other key at
its top is the default recipe's (section 6). The settings have
built-in values; a setting shtetl.conf gives replaces the built-in
one, key by key.

| setting | value | built-in | meaning |
|---------|-------|----------|---------|
| `properties.default` | ZFS properties | `atime = "off"`, `compression = "zstd"`, `aclmode = "passthrough"` | set on the datasets shtetl makes, in every space (PROPOSAL) |
| `properties.lake`, `.run`, `.config`, `.build` | ZFS properties | none | one space's, each over `properties.default`'s of the same name |
| `build.make_jobs` | a count | `0` | make's `-j` for a foundation's build; 0 is `hw.ncpu` |
| `roll.depth` | 0, a count or an interval | `0` | the saves a house's roll replays (plan 8.2); 0 is every save its active version holds |
| `run.keep` | a count, 1 or more, less than `lake.keep` | `2` | the versions of each house zrun keeps, the active one counted (plan 8.2) |
| `lake.keep` | a count, 1 or more | `5` | the versions of each house zlake keeps (plan 8.2), each one `shtetl restore HOUSE VERSION` can make active again, VERSION as `shtetl status` names a version, the house's newer versions then destroyed in both spaces and the house frozen (plan 8.1) |
| `remotes.src` | a remote | `"https://git.freebsd.org/src.git"` | the FreeBSD src repository foundations are built from |
| `remotes.recipes` | names, each a remote | none | the recipe repositories, each cloned into the directory of zconfig of its name (section 1), a name other than foundations, containers and systems; `shtetl repo NAME REMOTE` adds one |
| `notify.program` | a program | none | run at each stall (plan 7.4) with one line on its standard input, the stalled foundation's or house's line as `shtetl status` shows it: `foundation F stalled WHY` or `house H stalled WHY` |
| `outer.wait` | a wait | `3600` | how long shtetl waits in outer space, where it cannot start there, before it reboots the machine onto the version it booted (plan 7.3) |

The forms:

- **ZFS properties**: an object, `{ compression = "zstd-9"; }`. A
  value is a string, or `true` or `false` for `on` and `off`; a
  number is refused (quote `"1M"`). `mountpoint`, `canmount`,
  `readonly` and `shtetl:*` are shtetl's own and refused. shtetl
  mounts every dataset, and it decides who writes to one: a
  container's own data is read-write in its own jail and read-only in
  every other jail that sees it, and shtetl on the host writes to all
  of it (ruled 2026-12-23). A name with a `:` is a
  user property (lowercase letters, digits, `_`, `.`, `:`, `-`); any
  other must be spelled as a ZFS property is. ZFS checks the name and
  the value when shtetl sets them.
- **A count**: an integer, 0 or more; a keep, 1 or more, since the
  active version is one of the versions kept.
- **An interval**: a quoted count above 0 and one of the units
  `date -v` takes, `y`, `m`, `w`, `d`, `H`, `M`, `S`: `"30d"`,
  `"6m"`, `"1y"`.
- **A remote**: a URL with a scheme, `https://...`, `ssh://...`, or a
  host and a path, `github.com/owner/repo`, as a patch's location is
  (section 4); a directory of zconfig is not one. The patch
  repositories are the locations recipes give in `patches`, and a lake
  on another host is out of scope (plan 8.1).
- **A name**: letters, digits, `-` and `_`, beginning with a letter
  or a digit.
- **A program**: an absolute path on the host, or a path in the
  configuration root as an import's is (section 4), so that the
  program can live in zconfig itself. It is run with no arguments,
  and what it writes goes to `/var/log/shtetl/notify.log`. Only a
  stall that a failure makes is told: a freeze, and the freeze a
  restore leaves, are the person's own. When the program exits with
  anything but 0, syslog hears `notify: exited N`, and the stall
  stands as it is. shtetl.conf is read at each stall, as it is then.
- **A wait**: an integer of seconds, -1 or more. Outer space is a
  copy in memory of the system the machine runs. The machine reroots
  into it when `shtetl roll`, `shtetl restore` or `shtetl activate`
  asks for that system, shtetl does the act there, and the machine
  then reboots onto the system's version (plan 7.3). When shtetl
  cannot start in outer space, it says why to syslog and reboots
  after the wait, so that a person can log in and look first. 0
  reboots at once, and -1 never does. `service shtetl stop` during
  the wait keeps the machine in outer space. A roll in outer space
  has no terminal, so a conflict in its replay stalls it. To answer
  the conflict, activate another system, roll the first from a
  terminal there, and activate the first again.

A system's version carries its own boot loader, and a machine started
by UEFI runs the one on its EFI partition. So before that reboot,
shtetl copies the version's loader there, where it is not the one the
machine was started from, and has the firmware try it once. When the
system comes up from it, shtetl makes it the default. When it does
not, reset the machine: the firmware starts the loader before it, and
`shtetl status` says `loader not the running system's`. shtetl writes
only its own two files, `EFI/shtetl/a.efi` and `b.efi`, never the
machine's own loader. `shtetl activate` of the system the machine
already runs does the same for its next boot, and restarts nothing.

The settings are read and checked now, and used by the milestones
that need them: `make_jobs` by the foundations' builds (M3), the keeps
and `roll.depth` by the beam, the prune and the roll (M4, M5),
`notify.program` by every stall (M7), and `outer.wait` by outer
space (M6).

<!-- example: settings -->

```ucl
# shtetl.conf
properties {
    lake { compression = "zstd-9"; }
}
build {
    make_jobs = 8;
}
roll {
    depth = "90d";
}
run {
    keep = 3;
}
notify {
    program = "bin/notify";
}
```

```console
$ shtetl show
# the site's settings: shtetl.conf over the built-in ones
properties {
    default {
        atime = "off";  # (built-in)
        compression = "zstd";  # (built-in)
        aclmode = "passthrough";  # (built-in)
    }
    lake {
        compression = "zstd-9";  # shtetl.conf
    }
}
build {
    make_jobs = 8;  # shtetl.conf, over (built-in)
}
roll {
    depth = "90d";  # shtetl.conf, over (built-in)
}
run {
    keep = 3;  # shtetl.conf, over (built-in)
}
lake {
    keep = 5;  # (built-in)
}
remotes {
    src = "https://git.freebsd.org/src.git";  # (built-in)
}
outer {
    wait = 3600;  # (built-in)
}
notify {
    program = "bin/notify";  # shtetl.conf
}
```

Each value says where it came from: `(built-in)`; `shtetl.conf`;
or `shtetl.conf, over (built-in)` where shtetl.conf replaced a
built-in value. `properties.lake` gives the lake's datasets `zstd-9`
over `properties.default`'s `zstd`; the other spaces keep `zstd`.

<!-- example: settings-refused -->

```ucl
# shtetl.conf
properties {
    default { mountpoint = "/shtetl"; recordsize = 1M; }
}
build {
    make_jobs = -1;
}
roll {
    depth = 30d;
}
run {
    keep = 0;
}
retention {
    run = 10;
}
```

```console
$ shtetl show
shtetl: shtetl.conf: properties.default.mountpoint: invalid property: reserved
shtetl: shtetl.conf: properties.default.recordsize: must be a quoted string
shtetl: shtetl.conf: build.make_jobs: must be 0 or more
shtetl: shtetl.conf: roll.depth: must be an integer or a quoted interval
shtetl: shtetl.conf: run.keep: must be 1 or more
shtetl: shtetl.conf: retention: invalid key
```

shtetl.conf is checked whole wherever it is read, so a refused setting refuses every recipe too, each recipe reading
shtetl.conf as its default:

```ucl
# containers/x.conf
pkg = [ "nginx" ];
```

```console
$ shtetl show containers/x
shtetl: shtetl.conf: properties.default.mountpoint: invalid property: reserved
shtetl: shtetl.conf: properties.default.recordsize: must be a quoted string
shtetl: shtetl.conf: build.make_jobs: must be 0 or more
shtetl: shtetl.conf: roll.depth: must be an integer or a quoted interval
shtetl: shtetl.conf: run.keep: must be 1 or more
shtetl: shtetl.conf: retention: invalid key
```

## 4. Recipe keys

| key | kinds | value | stacks as (section 5) |
|-----|-------|-------|-----------------------|
| `import` | all | a file's path, or a list of them | files merged in before this one |
| `ver` | all | a version constraint, or a list of them | every one kept; all must hold |
| `src_branch` | foundation | a string | one value: files that give it agree |
| `kernconf` | foundation | a config's name or path; or text | the config: one file of the stack; text: a piece from each file |
| `buildopts` | foundation | text | a piece from each file |
| `patches` | foundation | keyed by location | the union; an entry's fields given once |
| `root` | all | keyed by path | the union; a property may be overridden, with a warning |
| `data` | container | keyed by path | the union; a property may be overridden, with a warning; `in` given once |
| `pkg` | all | keyed by name | the union |
| `commands` | all | keyed by label | the union; a label's text a piece from each file |
| `commands-external` | all | keyed by label | the union; a label's text a piece from each file |
| `derivations` | all | keyed by derived path | the union; each given once, whole |
| `requires` | container | keyed by name | the union; a container's lists of datasets, their union |
| `jailconf` | container | text | a piece from each file |

"All" is foundations, containers and systems. A file is checked as a
file of the recipe it is merged into: `common/web.conf`, imported by
a container, is a container's file and takes a container's keys. A
key of another kind is refused there. The default's files are the
exception (section 6).

A string is never empty. Text is a string, usually a heredoc:

    buildopts = <<EOD
    WITHOUT_LIB32=yes
    EOD

### import

`import = "common/web.conf";` or `import = [ "common/web.conf",
"common/backup.conf" ];`. Each is a file's path in the configuration
root, `.conf` included, never absolute and with no `.` or `..`
component. Section 5 says how imports are followed.

### ver

The FreeBSD versions the recipe fits: `">=15"`, `"<16"`, `"=15.1"`,
or a list, `[ ">=15", "<16" ]`. A constraint is one of `>=`, `<=`,
`>`, `<` and `=`, then `N` or `N.N`. `N.N` is that version; a bare
`N` is every `N.x`:

| constraint | versions |
|------------|----------|
| `"=15"` | every 15.x |
| `"=15.1"` | 15.1 |
| `">=15"` | 15.0 and later |
| `">15"` | 16.0 and later |
| `">15.1"` | 15.2 and later |
| `"<=15"` | up to the last 15.x |
| `"<=15.1"` | up to 15.1 |
| `"<15"` | before 15.0 |
| `"<15.1"` | before 15.1 |

Every `ver` of every file of the recipe must hold, a house's
together with those of the shaken recipe its foundation version
carries (plan 5). A foundation's version comes from its
`src_branch`.

### src_branch

The FreeBSD branch a foundation is built from: `"releng/N.M"`,
`"stable/N"` or `"main"`; anything else is refused. A foundation must
have one, from some file. The branch names the version
(`15.1-releng`, `15-stable`, `16-current`; plan 6) and is checked
against `ver` before the checkout; after it, the checkout's own
REVISION is.

### kernconf

shtetl writes a foundation's kernel config itself: an `include` of
the config to start from, its own `ident`, then the lines. `kernconf`
gives either, by how it is written:

- A string is the config to start from. A bare name (`"GENERIC"`,
  `"MINIMAL"`) is a config in the src tree's `conf` directory for the
  machine; a name with a `/` is a file in the configuration root,
  which must exist (section 7). One file of the stack gives it; the
  shipped shtetl.conf gives `"GENERIC"`, and a foundation may
  override that.
- A heredoc is lines, added after it, and stacks, a piece from each
  file:

      kernconf = <<EOD
      nooptions INVARIANTS
      device vmm
      EOD

A heredoc is lines even when it holds one line; a quoted string is
always the config. A file gives `kernconf` once, so a foundation that
starts from a config of its own and adds lines to it gives one of the
two in a file it imports.

### buildopts

Text: make(1) variables, the lines of the src.conf shtetl writes for
the build (`WITHOUT_LIB32=yes`).

### patches

Patch files applied to the src tree before a foundation's build
(plan 6, step 2), keyed by where they come from:

    patches {
        "github.com/eidelbyte/freebsd-patches" { ref = "releng-15.1"; }
        "https://git.example.org/patches.git" { dir = "15"; }
        "patches/local" {}
    }

A location is one of:

- a URL with a scheme, `https://...`, `ssh://...`;
- a host and a path, `github.com/owner/repo`: a first component with
  a `.` is a host, fetched over https;
- a directory in the configuration root, `patches/local`: a first
  component with no `.`; it must exist (section 7).

An scp-style address (`git@host:path`) is refused: write it as an
`ssh://` URL. An entry is `true` (or `{}`), or gives `ref`, the git
ref to fetch (a branch, a tag or a commit; the remote's HEAD when
not given), and `dir`, the directory in the source holding the
patches (its top when not given). A list of locations stands for
`location = true` each. Sources apply in the order the recipe gives
them, each one's `*.patch` files in natural order.

At a foundation's roll, after the checkout: a patch that applies is
applied, and one that merges three ways without a conflict; any other
fails the roll before anything is built, and the foundation stalls
(plan 6, 7.4). The version's shaken recipe, foundation.conf, records
the sources.

### root

The system's datasets, keyed by path below the recipe's own dataset:
`tmp`, `usr/local`, `var/db/pkg`. A path takes what ZFS names take.
An entry is `true` (or `{}`), or ZFS properties for the dataset, in
the forms of `properties` in section 3:

    root {
        tmp {}
        "usr/local" {}
        var { exec = false; recordsize = "1M"; }
    }

A list of paths stands for `path = true` each. A foundation's root
names its datasets, which are made when it is built, in path order,
so `usr` is made before `usr/local` whatever order the recipe gives
them in. They are part of every version: a house's version is a clone
of each of them, a roll carries what the house wrote into them to its
new version, and a restore takes them back with the version.

A container's root names only datasets its foundation has, to give
them properties, since a house adds no dataset to its versions; its
own datasets are its data. Each version a house makes takes the
properties of its merged root, its foundation's and its own: shtetl
sets them on the clones when the version is made (plan 7.2), since a
clone takes none of them from its origin. A name the version does not
have is refused when the house is made, `root.cache: no such
dataset`, and so is the roll onto a foundation version that has lost
it.

### data

A container's own data: the datasets it alone writes, keyed by path
as root is. An entry is `true` (or `{}`), or ZFS properties, and
`in`, which places it in another container's data (below):

    data {
        www { exec = false; }
        "var/db/postgres" { recordsize = "16k"; }
    }

The own data is the house's, and not part of any version (plan 4). It
lives below `<run>/data/<house>`, at its path there, and is mounted on
the host at `/data/<house>/<path>`. The jail sees each dataset at its
path through a nullfs mount that its block names, so a roll or a
restore never copies them. A path in the version's tree, such as
`var/db/postgres` below the foundation's `var`, is seen inside it; a
path that the version has as a dataset is refused when the house is
made, `data.var: in the version`. Datasets are made in path order, so
`www` is made before `www/x`, and a parent the recipe does not give
is an empty placeholder.

Every snapshot of the active version takes the own data in the same
instant, and a restore rolls it back to what it held when the
restored version was last saved. The next convergence trims the
lake's copy in the same way. If shtetl stops in the middle of that
trim, and the rollback that finishes it is then refused as well, the
lake's copy refuses the run's sends of that dataset from then on:
`shtetl status` shows the beam failing, and a person rolls the copy
back with `zfs rollback` to its newest snapshot (plan 8.2). The
create's commands see the own data read-write; the commands a roll
runs, and its derivations, see it read-only, so that a command that
writes to it fails rather than writing where no jail will look.

`in = "O:D"` places a dataset inside the dataset D of the container
O, which the container requires (see requires below):
`apache { in = "nginx:www"; }` is seen at `www/apache`, and every
dataset below it in data, `"apache/cache"`, is placed with it, at
`www/apache/cache`. An `in` on a dataset below another of the data is
refused, `below data.apache`.

### pkg

Packages installed when the recipe is made, keyed by name:
`pkg = [ "nginx", "git" ];` or `pkg { nginx = true; }`. A name takes
letters, digits and `-_.+@/`, and does not begin with `-`. The only
value of an entry is `true`.

### commands

sh(1) text run once when the recipe is made, after its packages,
keyed by a label of letters, digits, `-`, `_` and `.`. A piece added
to the recipe later runs once, at the house's next roll (plan 7.2);
none runs twice. A container's run in a chroot of its new version,
before its jail ever starts, so they set things up and start
nothing: the jail's rc starts what rc.conf enables.

    commands {
        nginx = <<EOD
    sysrc nginx_enable=YES
    EOD
    }

Labels run in the order they were first given. A label given in
several files stacks: each file's text is a piece of it, run in file
order (section 5).

### commands-external

sh(1) text run once when the recipe is made, like `commands`, but from
outside the object, on the host, before anything runs inside it: for
a foundation after its installs and before its packages, for a
container before its jail starts. The object's root, as mounted, is in
`$SHTETL_ROOT`, its name in `$SHTETL_NAME`, its kind in
`$SHTETL_KIND`. It stacks as `commands` does. This one is in
shtetl.conf's container block (section 6), so it is every
container's and no foundation's:

    container {
        commands-external {
            resolv = <<EOD
    [ -e "$SHTETL_ROOT/etc/resolv.conf" ] ||
        cp /etc/resolv.conf "$SHTETL_ROOT/etc/resolv.conf"
    EOD
        }
    }

### derivations

How to remake a file from its text source when a roll's replay
conflicts on it (plan 7.2 step 3), keyed by the derived file's path:

    derivations {
        "etc/pwd.db" {
            source = "etc/master.passwd";
            command = "pwd_mkdb -p -d /etc /etc/master.passwd";
        }
    }

`source` (a path) and `command` (a string) are both given, in one
file.

### requires

A container's containers that must exist before it, and what it sees
of their data. `requires = [ "db" ];` names containers, and none of
their data. An entry can also list the other container's datasets
that the jail sees, each one a dataset that the other container's
recipe gives in data (plan 7.5):

    requires {
        db = true;
        nginx = [ "www" ];
    }

Each name is a container recipe that exists, and not the container
itself (section 7). The jail sees each listed dataset read-only, at
the path it has in the other container's jail. Across files, the
lists for one container are their union.

A container's own dataset placed in one it requires, with `in`, is
nested in it. In ZFS it is not nested: apache's `apache { in =
"nginx:www"; }` lives at `<run>/data/apache/apache`, beside nginx's
data, and carries `shtetl:in nginx` and `shtetl:at www`, which every
dataset below it inherits. In the jails it is nested: every jail that
sees nginx's `www` also sees `www/apache` inside it, read-write for
apache and read-only for every other container. Each start makes the
directory `apache` inside nginx's `www` on the host, since a view
inside another is mounted on a directory of the outer one. An own
dataset whose path lies below a required one without `in`, such as
`"www/apache"`, would sit in nginx's `www` where nginx cannot see it,
and is refused, `below a required dataset` (section 7).

When a container is made, a required dataset that the other house
does not have on the run, or that is only a placeholder there, is
refused before any dataset of its own is made, and so are two
datasets that would be seen at one path.
Once a nested container is made, every other container whose jail
sees its data is given the new views when it is next idle, without a
restart: each view is mounted into its running jail, read-only, and
its block is written again with it, so that the jail's stop takes it
away. A revert of a container to a version whose data lacks the
directory of a view nested in it, such as nginx going back to before
apache was made, is refused while the jails that see that view run:
`shtetl restore nginx VERSION` fails with `nested: apache sees
www/apache, which the version predates: restore with --stop-nested`.
With `--stop-nested`, those jails are stopped before nginx's and
started again after its start, and they show `held` in `shtetl
status` meanwhile. Every other revert stops only its own container's
jail. Only the container that owns a dataset writes to it, and every
other container that sees it reads it; a change to nginx's `www` is
made by nginx's recipe, in its commands. Inside a dataset, the files'
owners and modes decide, and the create's commands set them; nginx
and apache both run as `www`, uid 80 in the base system.

<!-- example: requires-data -->

```ucl
# containers/nginx.conf
data { www {} }
```

```ucl
# containers/apache.conf
requires { nginx = [ "www" ]; }
data {
    apache { in = "nginx:www"; }
    "apache/cache" {}
}
```

```ucl
# containers/stray.conf
requires { nginx = [ "www" ]; }
data { "www/stray" {} }
```

```console
$ shtetl show containers/apache
# containers/apache.conf: a container's recipe, its layers merged
# layers, nearest last: containers/apache.conf
requires {
    nginx = [
        "www"  # containers/apache.conf
    ]
}
data {
    apache {  # containers/apache.conf
        in = "nginx:www";  # containers/apache.conf
    }
    "apache/cache" {}  # containers/apache.conf
}
$ shtetl show containers/stray
shtetl: containers/stray.conf: data."www/stray": below a required dataset
```

### jailconf

Text: the jail's options. shtetl writes the jail's block itself,
`X { ... }`, whole to `/etc/jail.conf.d/X.conf` each time the
container starts: its path, its hostname X, rc's start and stop,
`exec.clean`, `mount.devfs` with `devfs_ruleset = 4` and the host's
network inherited, then these, each line a tab in:

    jailconf = <<EOD
    allow.raw_sockets;
    ip4.addr = "10.0.0.5";
    EOD

An option given twice, in two files, is jail(8)'s to settle, not
shtetl's. The block is written from the recipe as the container's
version was made, so a change to `jailconf` reaches a container at
its next roll.

### Every key at once

<!-- example: keys -->

```ucl
# shtetl.conf
ver = ">=15.1";
kernconf = "GENERIC";
```

```ucl
# foundations/generic.conf
src_branch = "releng/15.1";
kernconf = <<EOD
nooptions INVARIANTS
nooptions WITNESS
EOD
buildopts = <<EOD
WITHOUT_LIB32=yes
EOD
patches {
    "github.com/eidelbyte/freebsd-patches" { ref = "releng-15.1"; }
}
root {
    tmp {}
    var {}
    "usr/local" { compression = "zstd-9"; }
}
pkg = [ "sudo" ];
derivations {
    "etc/pwd.db" {
        source = "etc/master.passwd";
        command = "pwd_mkdb -p -d /etc /etc/master.passwd";
    }
}
```

```ucl
# containers/nginx.conf
ver = "<16";
requires = [ "db" ];
pkg = [ "nginx" ];
data {
    www { exec = false; }
}
commands {
    nginx = <<EOD
sysrc nginx_enable=YES
EOD
}
jailconf = <<EOD
allow.raw_sockets;
EOD
```

```ucl
# containers/db.conf
pkg = [ "postgresql16-server" ];
```

```console
$ shtetl show foundations/generic
# foundations/generic.conf: a foundation's recipe, its layers merged
# layers, nearest last: shtetl.conf, foundations/generic.conf
ver = [
    ">=15.1"  # shtetl.conf
]
kernconf {
    file = "GENERIC";  # shtetl.conf
    lines {
        "foundations/generic.conf" = <<EOD
nooptions INVARIANTS
nooptions WITNESS
EOD
    }
}
src_branch = "releng/15.1";  # foundations/generic.conf
buildopts {
    "foundations/generic.conf" = "WITHOUT_LIB32=yes";
}
patches {
    "github.com/eidelbyte/freebsd-patches" {  # foundations/generic.conf
        ref = "releng-15.1";  # foundations/generic.conf
    }
}
root {
    tmp {}  # foundations/generic.conf
    var {}  # foundations/generic.conf
    "usr/local" {  # foundations/generic.conf
        compression = "zstd-9";  # foundations/generic.conf
    }
}
pkg {
    sudo = true;  # foundations/generic.conf
}
derivations {
    "etc/pwd.db" {  # foundations/generic.conf
        source = "etc/master.passwd";  # foundations/generic.conf
        command = "pwd_mkdb -p -d /etc /etc/master.passwd";  # foundations/generic.conf
    }
}
$ shtetl show containers/nginx
# containers/nginx.conf: a container's recipe, its layers merged
# layers, nearest last: shtetl.conf, containers/nginx.conf
ver = [
    ">=15.1",  # shtetl.conf
    "<16"  # containers/nginx.conf
]
requires {
    db = true;  # containers/nginx.conf
}
pkg {
    nginx = true;  # containers/nginx.conf
}
data {
    www {  # containers/nginx.conf
        exec = false;  # containers/nginx.conf
    }
}
commands {
    nginx {  # containers/nginx.conf
        "containers/nginx.conf" = "sysrc nginx_enable=YES";
    }
}
jailconf {
    "containers/nginx.conf" = "allow.raw_sockets;";
}
```

The container shows only its own files and the default's. Its
foundation is chosen when it is created (`shtetl create nginx --on
generic`), and then its files stack on the foundation's.

## 5. How the files of a recipe stack

### The layers

A recipe's files merge in this order, nearest last:

1. the default: shtetl.conf, after the files it imports (section 6);
2. each file the recipe names in `import`, in order, each after the
   files it imports in turn;
3. the recipe's own file.

A file is merged once, at the first place it is reached; a file
reached again adds nothing. A cycle of imports is refused, naming its
files, and so is an import that does not exist. Imports nest at most
16 deep.

A foundation and a house are two layers of this kind: a house's
recipe stacks on the shaken recipe its foundation version carries
(plan 5), by the same rules, so a house keeps everything its
foundation has.

<!-- example: imports -->

```ucl
# shtetl.conf
pkg = [ "sudo" ];
```

```ucl
# common/base.conf
pkg = [ "tmux" ];
```

```ucl
# common/web.conf
import = "common/base.conf";
pkg = [ "apache24" ];
```

```ucl
# common/tls.conf
import = [ "common/base.conf" ];
pkg = [ "py311-certbot" ];
```

```ucl
# containers/www.conf
import = [ "common/web.conf", "common/tls.conf" ];
pkg = [ "nginx" ];
```

```ucl
# common/a.conf
import = "common/b.conf";
```

```ucl
# common/b.conf
import = "common/a.conf";
```

```ucl
# containers/loop.conf
import = [ "common/a.conf", "common/nope.conf" ];
```

```console
$ shtetl show containers/www
# containers/www.conf: a container's recipe, its layers merged
# layers, nearest last: shtetl.conf, common/base.conf, common/web.conf, common/tls.conf, containers/www.conf
pkg {
    sudo = true;  # shtetl.conf
    tmux = true;  # common/base.conf
    apache24 = true;  # common/web.conf
    py311-certbot = true;  # common/tls.conf
    nginx = true;  # containers/www.conf
}
$ shtetl show containers/loop
shtetl: common/b.conf: import: import cycle: common/a.conf, common/b.conf, common/a.conf
shtetl: containers/loop.conf: import[1]: common/nope.conf: no such file
```

`common/base.conf` is imported twice and merged once, before
`common/web.conf`, where it was first reached.

### Everything stacks

Each file adds to what the files below it gave. No file takes
anything away, and none takes another's place: `false` as an entry
is refused, since dropping values is illegal. How each key stacks:

| key | two files giving it |
|-----|---------------------|
| `pkg`, `requires` | the union; an entry listed again adds nothing; a required container's lists of datasets, their union |
| `root`, `data`, `patches` | the union by key; an entry's fields compose, each field given once; a dataset's property may be given again, with a warning |
| `derivations` | the union by path; each derivation given once, whole |
| `commands`, `commands-external` | the union by label; a label's text stacks, a piece from each file |
| `ver` | every constraint kept; all must hold |
| `buildopts`, `jailconf`, `kernconf`'s lines | a piece from each file, in file order |
| `src_branch` | one value: the files that give it give the same |
| `kernconf`'s config | one file of the stack gives it |

What one file gives, another does not give again: two files that need
the same thing defined two ways are not a composition of the two.
So a second value for a one-value key, a
derivation given in two files, or a field of an entry given twice
(even alike) is refused, naming both files. Listing an entry again
with nothing new is no redefinition. Two things may be given again:
a dataset's property, which the nearer file overrides with a
warning, and a commands label, whose texts stack. The default may be
overridden (section 6).

Within one file, a list may not name an entry twice.

### Collections: the union

<!-- example: union -->

```ucl
# common/tools.conf
pkg = [ "git", "tmux" ];
```

```ucl
# containers/dev.conf
import = "common/tools.conf";
pkg { git = true; go = true; }
```

```ucl
# containers/twice.conf
pkg = [ "go", "git", "go" ];
```

```ucl
# containers/drop.conf
import = "common/tools.conf";
pkg { tmux = false; }
```

```console
$ shtetl show containers/dev
# containers/dev.conf: a container's recipe, its layers merged
# layers, nearest last: common/tools.conf, containers/dev.conf
pkg {
    git = true;  # common/tools.conf
    tmux = true;  # common/tools.conf
    go = true;  # containers/dev.conf
}
$ shtetl show containers/twice
shtetl: containers/twice.conf: pkg[2]: duplicate entry "go"
$ shtetl show containers/drop
shtetl: containers/drop.conf: pkg.tmux: dropping values is illegal
```

`git` comes from `common/tools.conf`, the file that first gave it;
`containers/dev.conf` naming it again adds nothing. A list is
shorthand for an object of `name = true` entries, and the two mix
across files. To be rid of `tmux`, take it out of
`common/tools.conf`, or do not import it.

### Entries: fields compose, each given once

<!-- example: entries -->

```ucl
# common/data.conf
data {
    www { exec = false; }
    db { recordsize = "16k"; }
}
derivations {
    "etc/pwd.db" {
        source = "etc/master.passwd";
        command = "pwd_mkdb -p -d /etc /etc/master.passwd";
    }
}
```

```ucl
# containers/app.conf
import = "common/data.conf";
data {
    www { compression = "lz4"; }
    db { recordsize = "8k"; }
    cache {}
}
```

```ucl
# containers/redo.conf
import = "common/data.conf";
derivations {
    "etc/pwd.db" {
        source = "etc/master.passwd";
        command = "pwd_mkdb -p /etc/master.passwd";
    }
}
```

```ucl
# foundations/f.conf
import = "common/src.conf";
src_branch = "releng/15.1";
patches {
    "github.com/eidelbyte/freebsd-patches" { ref = "main"; }
}
```

```ucl
# common/src.conf
patches {
    "github.com/eidelbyte/freebsd-patches" { ref = "releng-15.1"; }
}
```

```console
$ shtetl show containers/app
shtetl: warning: containers/app.conf: data.db.recordsize: 8k overrides 16k from common/data.conf
# containers/app.conf: a container's recipe, its layers merged
# layers, nearest last: common/data.conf, containers/app.conf
data {
    www {  # common/data.conf
        exec = false;  # common/data.conf
        compression = "lz4";  # containers/app.conf
    }
    db {  # common/data.conf
        recordsize = "8k";  # containers/app.conf, over common/data.conf
    }
    cache {}  # containers/app.conf
}
derivations {
    "etc/pwd.db" {  # common/data.conf
        source = "etc/master.passwd";  # common/data.conf
        command = "pwd_mkdb -p -d /etc /etc/master.passwd";  # common/data.conf
    }
}
$ echo $?
0
$ shtetl show containers/redo
shtetl: containers/redo.conf: derivations."etc/pwd.db": already defined in common/data.conf
$ shtetl show foundations/f
shtetl: foundations/f.conf: patches."github.com/eidelbyte/freebsd-patches".ref: already defined in common/src.conf
```

`www` gets `exec` from one file and `compression` from another:
they compose. `db`'s `recordsize` is given twice, and the nearer
file's stands, with a warning; the recipe still resolves (exit 0).
The comment `# containers/app.conf, over common/data.conf` says which
file set the value and which first gave the key. A derivation, or a
patch source's `ref`, given again is refused.

### Commands: pieces

<!-- example: commands -->

```ucl
# common/web.conf
commands {
    setup = <<EOD
sysrc apache24_enable=YES
EOD
}
```

```ucl
# containers/web.conf
import = "common/web.conf";
commands {
    setup = <<EOD
sysrc apache24_flags="-DSSL"
EOD
    motd = "echo web > /etc/motd";
}
```

```console
$ shtetl show containers/web
# containers/web.conf: a container's recipe, its layers merged
# layers, nearest last: common/web.conf, containers/web.conf
commands {
    setup {  # common/web.conf
        "common/web.conf" = "sysrc apache24_enable=YES";
        "containers/web.conf" = "sysrc apache24_flags=\"-DSSL\"";
    }
    motd {  # containers/web.conf
        "containers/web.conf" = "echo web > /etc/motd";
    }
}
```

`setup` is one label with two pieces, keyed by the files that gave
them, run in that order. It runs where it was first given, before
`motd`. A house does not run a piece its foundation already ran
(the same label, file and text): the default's pieces, which are in
both, run once, when the foundation is built (plan 5).

### Text: pieces

<!-- example: text -->

```ucl
# common/build.conf
buildopts = "WITHOUT_LIB32=yes";
kernconf = <<EOD
nooptions INVARIANTS
EOD
```

```ucl
# foundations/lean.conf
import = "common/build.conf";
src_branch = "releng/15.1";
buildopts = <<EOD
WITHOUT_TESTS=yes
WITH_META_MODE=yes
EOD
kernconf = <<EOD
nooptions WITNESS
EOD
```

```console
$ shtetl show foundations/lean
# foundations/lean.conf: a foundation's recipe, its layers merged
# layers, nearest last: common/build.conf, foundations/lean.conf
buildopts {
    "common/build.conf" = "WITHOUT_LIB32=yes";
    "foundations/lean.conf" = <<EOD
WITHOUT_TESTS=yes
WITH_META_MODE=yes
EOD
}
kernconf {
    lines {
        "common/build.conf" = "nooptions INVARIANTS";
        "foundations/lean.conf" = "nooptions WITNESS";
    }
}
src_branch = "releng/15.1";  # foundations/lean.conf
```

`buildopts`, `jailconf` and `kernconf`'s lines keep a piece from
each file that gives them, lower files first; shtetl writes the
pieces into the src.conf, the jail's block and the kernel config in
that order. A one-line heredoc prints as a quoted string under
`lines`.

### ver: all must hold

<!-- example: ver -->

```ucl
# common/new.conf
ver = ">=15";
```

```ucl
# containers/fits.conf
import = "common/new.conf";
ver = [ "<16", ">=15.1" ];
```

```ucl
# containers/never.conf
import = "common/new.conf";
ver = "<14";
```

```ucl
# containers/any15.conf
ver = [ "=15", ">=15.3" ];
```

```ucl
# containers/past15.conf
ver = [ ">15", "<=15.3" ];
```

```console
$ shtetl show containers/fits
# containers/fits.conf: a container's recipe, its layers merged
# layers, nearest last: common/new.conf, containers/fits.conf
ver = [
    ">=15",  # common/new.conf
    "<16",  # containers/fits.conf
    ">=15.1"  # containers/fits.conf
]
$ shtetl show containers/never
shtetl: containers/never.conf: ver: >=15 in common/new.conf conflicts with <14 in containers/never.conf
$ shtetl show containers/any15
# containers/any15.conf: a container's recipe, its layers merged
# layers, nearest last: containers/any15.conf
ver = [
    "=15",  # containers/any15.conf
    ">=15.3"  # containers/any15.conf
]
$ shtetl show containers/past15
shtetl: containers/past15.conf: ver: >15 in containers/past15.conf conflicts with <=15.3 in containers/past15.conf
```

A `ver` no version can satisfy is refused when the recipe is read,
naming the two constraints that cannot meet and their files. `"=15"`
takes 15.3, being every 15.x; `">15"` begins at 16.0, past every
15.x, and so meets no version `"<=15.3"` allows.

### One value

<!-- example: one-value -->

```ucl
# common/branch.conf
src_branch = "releng/15.1";
```

```ucl
# foundations/same.conf
import = "common/branch.conf";
src_branch = "releng/15.1";
```

```ucl
# foundations/other.conf
import = "common/branch.conf";
src_branch = "stable/15";
```

```ucl
# common/kern.conf
kernconf = "MINIMAL";
```

```ucl
# foundations/kern2.conf
import = [ "common/branch.conf", "common/kern.conf" ];
kernconf = "MINIMAL";
```

```console
$ shtetl show foundations/same
# foundations/same.conf: a foundation's recipe, its layers merged
# layers, nearest last: common/branch.conf, foundations/same.conf
src_branch = "releng/15.1";  # common/branch.conf
$ shtetl show foundations/other
shtetl: foundations/other.conf: src_branch: stable/15 conflicts with releng/15.1 in common/branch.conf
$ shtetl show foundations/kern2
shtetl: foundations/kern2.conf: kernconf: already defined in common/kern.conf
```

`src_branch` may be given in several files when they give the same
value; two values are refused. `kernconf`'s config is given by one
file of the stack, alike or not. The default's value is the
exception: a recipe overrides it, with a warning (section 6).

## 6. The default: shtetl.conf

The default every recipe starts from is shtetl.conf, beside its
settings, after the files it imports. The recipes repository ships it
with:

    ver = ">=15.1";
    kernconf = "GENERIC";

The default is the one file a recipe may override:

- It takes every kind's keys, and each recipe takes those of its
  kind: a container takes no `kernconf` from it, a foundation no
  `jailconf`. Its settings are no recipe's.
- What would be a redefinition of the default's value overrides it,
  with a warning naming the value replaced and its file: a recipe's
  `src_branch` or `kernconf` config, a derivation for the same path, an
  entry's field, a dataset's property. Giving the default's value
  again, alike, is no override and says nothing.
- What stacks, stacks with the default: its `ver`, `pkg`, datasets,
  texts and commands reach every recipe of the kinds that take them.
  A recipe cannot take them away; to be rid of one, take it out of
  shtetl.conf.
- The files shtetl.conf imports are the default's too. They hold
  recipe keys only: the settings are shtetl.conf's own.

<!-- example: default -->

```ucl
# shtetl.conf
run { keep = 3; }
import = "common/site.conf";
ver = ">=15.1";
kernconf = "GENERIC";
jailconf = "allow.raw_sockets;";
pkg = [ "sudo" ];
root {
    var { compression = "zstd"; }
}
derivations {
    "etc/pwd.db" {
        source = "etc/master.passwd";
        command = "pwd_mkdb -p -d /etc /etc/master.passwd";
    }
}
```

```ucl
# common/site.conf
pkg = [ "tmux" ];
```

```ucl
# foundations/small.conf
src_branch = "releng/15.1";
kernconf = "MINIMAL";
```

```ucl
# containers/app.conf
pkg = [ "nginx" ];
root {
    var { compression = "lz4"; }
}
derivations {
    "etc/pwd.db" {
        source = "etc/master.passwd";
        command = "pwd_mkdb -p /etc/master.passwd";
    }
}
```

```ucl
# containers/old.conf
ver = "<15";
```

```console
$ shtetl show foundations/small
shtetl: warning: foundations/small.conf: kernconf: MINIMAL overrides GENERIC from shtetl.conf
# foundations/small.conf: a foundation's recipe, its layers merged
# layers, nearest last: common/site.conf, shtetl.conf, foundations/small.conf
pkg {
    tmux = true;  # common/site.conf
    sudo = true;  # shtetl.conf
}
ver = [
    ">=15.1"  # shtetl.conf
]
kernconf {
    file = "MINIMAL";  # foundations/small.conf, over shtetl.conf
}
root {
    var {  # shtetl.conf
        compression = "zstd";  # shtetl.conf
    }
}
derivations {
    "etc/pwd.db" {  # shtetl.conf
        source = "etc/master.passwd";  # shtetl.conf
        command = "pwd_mkdb -p -d /etc /etc/master.passwd";  # shtetl.conf
    }
}
src_branch = "releng/15.1";  # foundations/small.conf
$ shtetl show containers/app
shtetl: warning: containers/app.conf: root.var.compression: lz4 overrides zstd from shtetl.conf
shtetl: warning: containers/app.conf: derivations."etc/pwd.db": overrides shtetl.conf
# containers/app.conf: a container's recipe, its layers merged
# layers, nearest last: common/site.conf, shtetl.conf, containers/app.conf
pkg {
    tmux = true;  # common/site.conf
    sudo = true;  # shtetl.conf
    nginx = true;  # containers/app.conf
}
ver = [
    ">=15.1"  # shtetl.conf
]
jailconf {
    "shtetl.conf" = "allow.raw_sockets;";
}
root {
    var {  # shtetl.conf
        compression = "lz4";  # containers/app.conf, over shtetl.conf
    }
}
derivations {
    "etc/pwd.db" {  # containers/app.conf, over shtetl.conf
        source = "etc/master.passwd";  # containers/app.conf
        command = "pwd_mkdb -p /etc/master.passwd";  # containers/app.conf
    }
}
$ shtetl show containers/old
shtetl: containers/old.conf: ver: >=15.1 in shtetl.conf conflicts with <15 in containers/old.conf
```

The foundation overrides `kernconf`'s config, with a warning, and
takes no `jailconf`; the container takes `jailconf` and no
`kernconf`, overrides the property and the derivation, a warning for
each, and keeps `sudo` and `tmux`. `ver` stacks, so
`containers/old` cannot be read with this shtetl.conf.

### Blocks of one kind

A file of the default may hold a block of each kind's keys:
`foundation`, `container` and `system`. A recipe of that kind takes
the block, and only it; the keys outside every block reach every kind
that takes them, as above. A block is a layer of its own, just after
the file that holds it, and says so: what it gives comes from
`container in shtetl.conf`. So what it gives stacks with the file's
like a nearer file's would: a package more, a commands label a piece
of its own, and a one-value key given again overrides the file's with
a warning. A block holds its kind's keys only, and no `import`.

A container's commands run in a chroot of it when it is made, but
not a piece its foundation ran (plan 5): shtetl.conf's own commands reach
the foundation, which runs them, so the container leaves them out;
its block's reach no foundation, and run in every container.

<!-- example: blocks -->

```ucl
# shtetl.conf
pkg = [ "sudo" ];
commands { motd = "echo shtetl > /etc/motd.template"; }
foundation { kernconf = "GENERIC"; }
container {
    pkg = [ "ca_root_nss" ];
    commands { hosts = "echo 127.0.0.1 localhost > /etc/hosts"; }
}
system {
    commands {
        jails = <<EOD
grep -qxF '.include "/etc/jail.conf.d/*.conf";' /etc/jail.conf 2>/dev/null ||
    echo '.include "/etc/jail.conf.d/*.conf";' >> /etc/jail.conf
EOD
    }
}
```

```ucl
# containers/web.conf
pkg = [ "nginx" ];
```

```ucl
# systems/host.conf
pkg = [ "tmux" ];
```

```console
$ shtetl show containers/web
# containers/web.conf: a container's recipe, its layers merged
# layers, nearest last: shtetl.conf, container in shtetl.conf, containers/web.conf
pkg {
    sudo = true;  # shtetl.conf
    ca_root_nss = true;  # container in shtetl.conf
    nginx = true;  # containers/web.conf
}
commands {
    motd {  # shtetl.conf
        "shtetl.conf" = "echo shtetl > /etc/motd.template";
    }
    hosts {  # container in shtetl.conf
        "container in shtetl.conf" = "echo 127.0.0.1 localhost > /etc/hosts";
    }
}
$ shtetl show systems/host
# systems/host.conf: a system's recipe, its layers merged
# layers, nearest last: shtetl.conf, system in shtetl.conf, systems/host.conf
pkg {
    sudo = true;  # shtetl.conf
    tmux = true;  # systems/host.conf
}
commands {
    motd {  # shtetl.conf
        "shtetl.conf" = "echo shtetl > /etc/motd.template";
    }
    jails {  # system in shtetl.conf
        "system in shtetl.conf" = <<EOD
grep -qxF '.include "/etc/jail.conf.d/*.conf";' /etc/jail.conf 2>/dev/null ||
    echo '.include "/etc/jail.conf.d/*.conf";' >> /etc/jail.conf
EOD
    }
}
```

The container takes `ca_root_nss` and its `hosts` piece from the
container block, `sudo` and `motd` from shtetl.conf itself; the
system takes the `jails` piece, which puts the jails' directory in
the system's `/etc/jail.conf`, and nothing of the container's.

## 7. Checks after the merge

Some things only the merged recipe can answer:

| check | refused with |
|-------|--------------|
| a foundation has a `src_branch` | missing src_branch |
| every `ver` holds together | A in FILE conflicts with B in FILE |
| a `kernconf` config with a `/` exists in the configuration root | PATH: no such file |
| a `patches` directory exists in the configuration root | PATH: no such directory |
| each `requires` is a container recipe, not the container itself | no such container; requires itself |
| a data `in` names a container and a dataset of it that the recipe requires | O:D: not required |
| a data `in` is on no dataset below another of the data | below data.P |
| a dataset of the data with no `in`, its own or above it, lies below no required dataset | below a required dataset |

<!-- example: after-merge -->

```ucl
# foundations/nobranch.conf
kernconf = "conf/MYKERNEL";
patches { "patches/mine" {} }
```

```ucl
# containers/lonely.conf
requires = [ "lonely", "ghost" ];
```

```console
$ shtetl show foundations/nobranch
shtetl: foundations/nobranch.conf: missing src_branch
shtetl: foundations/nobranch.conf: kernconf: conf/MYKERNEL: no such file
shtetl: foundations/nobranch.conf: patches."patches/mine": patches/mine: no such directory
$ shtetl show containers/lonely
shtetl: containers/lonely.conf: requires.lonely: requires itself
shtetl: containers/lonely.conf: requires.ghost: no such container
```

## 8. Messages, warnings and exit status

A refusal is a line on standard error, one for each problem, and the
exit status is 1: nothing is printed and nothing is done. A problem
in a value reads `shtetl: FILE: KEY.PATH: what is wrong`; a problem
in the text itself, `shtetl: FILE:LINE: what is wrong` (a duplicate
key, a macro, a syntax error). A warning, `shtetl: warning: FILE:
KEY.PATH: ...`, is printed and the command goes on, exit 0. A usage
error prints the usage and exits 2.

<!-- example: refusal -->

```console
$ shtetl show nginx
shtetl: nginx: invalid recipe: use foundations/NAME, containers/NAME or systems/NAME
$ echo $?
1
```

`nginx` is no recipe's path. A usage error, two recipes for one show,
prints the usage and exits 2.

`shtetl show` prints UCL that reads back as the merged recipe, with
the file each value came from as a comment:

- `# common/data.conf`: the file that gave the value;
- `# containers/app.conf, over common/data.conf`: the file that set
  the value, then the file that first gave the key;
- `ver` and `pkg` and the other collections: each entry with its own
  comment;
- text and commands: an object of pieces keyed by the file that gave
  each.

## 9. Summary: when two files give the same thing

| two files give | result |
|----------------|--------|
| the same package, container or patch source | one entry, from the first file |
| one dataset, different properties | the dataset with both |
| one dataset property, two values | the nearer value, with a warning |
| one entry's field (a patch's `ref`), alike or not | refused |
| one derivation | refused |
| one commands label | both pieces, in file order |
| text (`buildopts`, `jailconf`, `kernconf`'s lines) | both pieces, in file order |
| `ver` | both kept; refused if no version satisfies both |
| `src_branch`, alike | one value |
| `src_branch`, different | refused |
| `kernconf`'s config, alike or not | refused |
| anything, one of the two being the default | the recipe's overrides the default's, with a warning, or stacks with it, as section 6 says |
| `false` | refused: dropping values is illegal |
