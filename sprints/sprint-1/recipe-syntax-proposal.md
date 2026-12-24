# A simpler recipe syntax (RULED 2026-12-23)

Ruled the same day it was asked (plan 18, Q-S1): adopted, with sees
named requires, `requires { nginx = [ "www" ]; }`, and built with
Q-N2's (c1) and Q-N3's (b). Three of its points were found wrong as
it was built, and plan 18 settles them: the sections by kind it
proposes exist already as the default's blocks of one kind, `shtetl
show --on` is left to future work, and a container's root properties
had never been built. docs/configuration.md says the syntax as built.
The text below is the proposal as it was asked.

The author asked, once Q-N2 was ruled: "now that we have the most
tangled setup actually conceived properly, how would you rewrite the
config file syntax to more simply show these dependency layouts and
sub resource datasets? (along with foundation inheritence, etc)".
This is the answer, asked as Q-S1 in open-questions.md. Nothing in it
is built. It also settles the author's point of the same day about
the www layer in apache's dataset name.

## What is hard to read today

1. One key, `datasets`, holds three different things in a container.
   An entry can be a property for one of the foundation's datasets,
   which are part of every version and are carried through each
   roll. It can be the container's own data, which lives outside the
   versions, which a roll never touches, and which a restore rolls
   back. Or it can be the container's own data nested in another
   container's. Which one an entry is depends on facts that are not
   in the file: whether the picked foundation has that dataset, and
   whether the entry's path begins with a path the container
   borrows.
2. A shared layout is split across two keys and joined only by a
   path prefix. apache writes `requires { nginx { datasets = [ "www"
   ]; } }` and `datasets { "www/apache" {} }`. Nothing says "inside
   nginx's www". The reader has to notice that `www/apache` begins
   with `www`.
3. `requires` has two forms with different meanings. A list says
   that the containers must exist. An object says that, and also
   which of their data this container sees.
4. A dataset's name in ZFS is its path in the jail, so apache's
   `www/apache` needs an empty placeholder, `data/apache/www`, that
   holds nothing and is never mounted.

## One key for each kind of data

| key | what it holds | who writes it | at a roll | at a restore |
|-----|---------------|---------------|-----------|--------------|
| `root` | the system's own datasets: tmp, var, usr/local | the house | part of the version, carried into the new one | goes back with the version |
| `data` | the container's own data | this container only | never touched | rolled back to the restored version's snapshot |
| `sees` | another container's data | its owner only; read-only here | never touched | never touched |

The site of the author's example, written this way:

```ucl
# foundations/generic.conf
src_branch = "releng/15.1";
root {
    tmp {}
    var {}
    "usr/local" { compression = "zstd-9"; }
}
```

```ucl
# containers/nginx.conf
ver = "<16";
pkg = [ "nginx" ];
root {
    var { compression = "zstd"; }    # a property on the foundation's var
}
data {
    www { exec = false; }            # nginx's own, at /www
}
```

```ucl
# containers/apache.conf
pkg = [ "apache24" ];
sees {
    nginx = [ "www" ];               # nginx's www, read-only, at /www
}
data {
    apache { in = "nginx:www"; }     # apache's own, inside it: /www/apache
    "apache/cache" {}                # inside apache's own: /www/apache/cache
    logs {}                          # apache's own, at /logs
}
```

What each jail then sees follows from the files alone, and `shtetl
show` would print it:

```
apache's jail                     nginx's jail
/www               nginx:www  ro  /www               nginx:www  rw
/www/apache        apache     rw  /www/apache        apache     ro
/www/apache/cache  apache     rw  /www/apache/cache  apache     ro
/logs              apache     rw
```

The rules:

- `root` in a foundation names its datasets. In a container it only
  sets properties on the foundation's datasets, and a name the picked
  foundation does not have is refused, with a hint to put it in
  `data`. So nothing depends any longer on what the foundation
  happens to have.
- A `data` entry is placed at `/NAME` in the jail. With `in =
  "OWNER:DATASET"`, it is placed inside that dataset, at its path
  plus `/NAME`, and DATASET must be one the container `sees`. A name
  with a `/` is inside the container's own dataset that its first
  part names: `apache/cache` is inside `apache`, wherever `apache`
  is.
- `sees` names other containers' data. Seeing a container's data
  requires that container, so `requires = [ ... ]` remains only for a
  container that must exist and shares no data. A container that sees
  a dataset also sees every dataset nested in it, read-only, as now.
- Reading and writing follow ownership, as ruled for Q-N1: a
  container writes only its own `data`. Nothing about it is written in
  a recipe.
- In ZFS, apache's dataset is `data/apache/apache`, the author's
  suggestion, with no `www` placeholder. Its place is stored on it, as
  `shtetl:in nginx` is today, with a second property, `shtetl:at www`.
  So the run still says where every dataset goes, and a start never
  reads another container's recipe (the run is authoritative). On the
  host it is mounted at `<run>/data/apache/apache`, outside nginx's
  mount, because a dataset mounted inside nginx's mount on the host
  is stranded by a rollback of nginx even while apache is stopped
  (the test of 2026-12-23, plan 18).
- Two own datasets cannot land at one name, since `data`'s keys are
  unique. Two that would be seen at one path, for example an own
  `www` and a seen `www`, are refused as now.

## Foundations and inheritance

What stays: a container names no foundation (ruled 2026-11-04). Its
`ver` says which foundations fit, and the person picks one with
`shtetl create H --on F`. A house's recipe stacks on the shaken
recipe that its foundation version carries, then on the default,
shtetl.conf, and on the files it imports, nearest last. What
changes:

1. Sections by kind in shared files. Today a key in shtetl.conf or in
   an imported file reaches every recipe of every kind that takes the
   key, so `pkg = [ "sudo" ]` in shtetl.conf goes into every
   foundation and every container. With sections, one file can say
   which kind a line is for:

   ```ucl
   # shtetl.conf
   ver = ">=15.1";
   foundations {
       kernconf = "GENERIC";
   }
   containers {
       pkg = [ "sudo" ];
       jailconf = "allow.raw_sockets;";
   }
   ```

   A key outside a section reaches every kind, as now.

2. The foundation shown as a layer. Today `shtetl show
   containers/apache` shows the container's own files only, and what
   it inherits from its foundation is seen only once the house is
   made. `shtetl show containers/apache --on generic` would stack it
   on that foundation's newest version and name it first in the
   layers line: `layers, nearest last: foundations/generic
   (15.1-releng-3), shtetl.conf, common/web.conf,
   containers/apache.conf`.

## What it would take

- The schema: `root`, `data` with `in`, `sees`, the sections, and the
  refusals above. `datasets` and the object form of `requires` go.
  Only the box has houses made with the old keys, so no reading of
  the old form is kept, and the box's houses are made again.
- m5-own-line's and m5-nest's code: own datasets named
  `data/H/NAME` with `shtetl:at`, and the views placed by it rather
  than by the name.
- docs/configuration.md and docs/recipes.html, whose examples
  doccheck runs, and the tests.
- One box run of m5-nest's cells. It is best done together with Q-N2's
  (c1) and Q-N3's ruling, which change the same code, before M5
  closes.
