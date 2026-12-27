# Sprint 2: shtetl-tui

Sprint 1 built shtetl itself, and every one of its issues is tested
(sprints/sprint-1). Sprint 2 builds the TUI the author asked for on
2026-12-25, as sprints/tui-design.html draws it. That page is the
picture; this file is the plan of record, and section 9 holds the
author's words.

## 1. What the TUI is

shtetl-tui is a program of its own, installed beside shtetl, as
zfs_rebase-picker sits beside zfs_rebase (Q-T2). Like the shtetl
command, it decides nothing: it asks the daemon over the same socket,
and every act it offers is a request the shtetl command can send.

It has three pages, and a toggle that turns each into a graph.

1. Houses. Each foundation is a row, with the containers and systems
   built on it below it. Each row says when its active version was
   made, how it is updated, how far the lake is behind, and its state
   as badges. Enter opens a house's details. The acts are update,
   save, freeze, restore and activate.
2. Recipes. The recipe repositories, each with whether it is cloned,
   and a field to add one; then every recipe, with what is made from
   it. Enter shows the merged recipe; c creates a house from one; b
   opens the recipe builder, which is not plumbed.
3. Resources. The pools, with their health, how full they are and
   their disks; the four spaces and their pools; the datasets, with
   their sizes, their owner, and the houses that see them.

g turns the page into a graph of what depends on what, and holds
across pages.

## 2. The look

The TUI takes the ways of zfs_rebase's picker, so that an update
passing from one to the other feels like one tool: the terminal's own
colors and background, a ruled box at the top, the keys in a reversed
bar on the last line, yes-or-no questions asked in that bar, the
selected row a band of bright black, the alternate screen, and a
refusal below 80 columns by 24 lines.

Each house and foundation carries badges at the right end of its
row: black text on a colored block, always a word, so color is never
the only sign. CURRENT is green, UPDATE n blue, BUILDING and ROLLING
cyan with the step, SAVING yellow, WAITING and HELD slate, FROZEN
white, STALLED and FAILED red, BOOTED and OUTER SPACE magenta, and
AVAILABLE, on page 2, dark. The beam bar fills in blue in eighths of a
cell; a pool's or a dataset's bar turns yellow above 80 percent and
gains a FULL badge. The bars and trees use UTF-8 block and line
characters, and # and . with ASCII lines on a terminal without UTF-8.
The source stays ASCII: those characters are written as escapes.

CLAUDE.md's rule holds: a TUI hands the terminal back as it found it
on every way out.

## 3. The facts (Q-T1)

The TUI never reads printed text. One request, `shtetl facts`,
returns everything the pages show as one document, which libucl
writes as JSON and the TUI reads with libucl. A person may run it
too. The daemon holds most of these facts already; the rest are read
where they live, each from its binary source:

| fact | source |
|------|--------|
| spaces, foundations, houses, states, steps, stalls, queues, the beam | the daemon, as status says them |
| the system the host runs, outer space | sh_host_root and the record on / |
| whether a container's jail runs | the daemon, which started it |
| the foundation version a house's active version is on | its origin |
| when a version or a save was made | creation |
| a house's beam count (Q-T6) | the snapshots of the house the run holds and the lake lacks |
| a foundation's schedule (Q-T4) | its line in /etc/crontab |
| the repositories, and whether each is cloned | the site's settings, and zconfig |
| every recipe, and what is made from it | zconfig, and shtetl:house and the foundations |
| pools, their health, disks and sizes | the pools' config and properties |
| datasets, their sizes, owners and borrowers | properties, and each version's shaken recipe (requires, in) |

The schedule is the one new text that shtetl reads. CLAUDE.md names
the shaken recipe and zfs_rebase's resolution as the only texts
parsed; the author's Q-T4 adds the schedule's line, read as cron
reads it, in the place docs/configuration.md tells the person to
write it: /etc/crontab, a line whose command is `shtetl roll F
--scheduled`. Its schedule is shown as written, the five fields or an
@ word, and nothing is computed from it. Its issue amends CLAUDE.md.

A house's beam count is every snapshot of it the lake lacks,
versions and saves both, since each is a unit the beam resolves
(Q-T6). The status line's count stays the beam's versions left.

## 4. The acts

Save, freeze, restore, activate, create, pkg and roll are the
requests the shtetl command sends, with the same words, and their
replies are shown in the key bar. Adding a repository is a new verb,
`shtetl repo NAME REMOTE`, which writes the setting, and nothing
else (Q-T5; ruled again 2026-12-26): the next foundation build clones
it, as it clones every repository missing. It reads shtetl.conf, adds
the repository under `remotes.recipes`, and writes the whole file
again through shtetl's own writer, as a new file renamed over the old
one; the person's comments and layout in that file are not kept
(Q-T7). A repository may not be named foundations, containers or
systems, the directories of zconfig's own recipes.

## 5. The update and the hand-off (Q-T3)

u on a house with an UPDATE badge asks first in the key bar, then
sends `roll H` with the TUI's terminal, as the shtetl command does
from a terminal: an attended roll. Today its reply is held until the
roll ends. The daemon will also send, on that connection, a record as
each step of the roll begins, with the step's name, and a record when
the step just begun runs on the person's terminal: the picker. The
shtetl command ignores both.

The TUI draws the roll's steps live from those records. When the
terminal's record comes, it stops touching the terminal at once: it
reads only the socket, draws nothing, and reads no key, so the picker
has the terminal alone. The picker saves the modes it finds and puts
them back as it ends, so the TUI need not let go of curses first,
which no record could make safe: a record sent as the picker starts
races it. At the next record, a step or the reply, the TUI takes the
screen back and repaints it whole.

The picker's step has the person's terminal for its standard input
and output only; its standard error is the job's, as every step's
is (t-said, ruled 2026-12-26). zfs_rebase's words at the picker, its
account and its refusals and the picker's, go to the house log, and
the step's failure is the last line it wrote: the stall's reason, in
the command's reply and the TUI's bar. Only the picker draws on the
terminal, and shtetl says the rest.

A roll of the system the host runs goes through outer space, and the
machine reboots twice. The TUI warns first: the session ends at the
reroot, and nobody is there to answer a conflict, so a conflict
stalls that roll. A host that runs an older version of the system,
booted by hand, has its roll refused (SY16).

## 6. How it is built

shtetl-tui is C, in kernel style, against the ncurses of FreeBSD's
base system, which the mac's SDK also has. Every two seconds, and
right after each act, it asks for the facts and redraws.

Its pages are drawn in two layers. A page is a pure function from the
facts to a grid of cells, each a character and an attribute; the
curses layer copies a grid to the screen and reads keys. The mac
tests the pages through their grids, from facts documents, with no
terminal; the box tests the program in a terminal under tmux, by keys
sent and panes read.

## 7. Testing

Matrix-first, as in sprint 1, in tests/MATRIX.md, with new families:

- FA: `shtetl facts`, each fact against the state that makes it.
- TV: the TUI's views, each page's grid against the facts that make
  it.
- TA: the TUI's acts, each key's request and what the bar says of
  the reply.
- HO: the hand-off, the records of an attended roll and the TUI's
  turns at the picker.
- RP: `shtetl repo`.

The box run, t-box, runs the TUI on shtetl-dev and shtetl-sys under
tmux, and an attended roll with a conflict through the picker. t-sys
asks a system's activate and restore from the TUI on shtetl-sys, of a
throwaway system beside s2sys, through outer space.

## 8. Issues and milestones

The page proposed one large t-facts. It is split by page instead, so
that each page's issue brings the facts it shows, and nothing is
built before a page reads it:

| milestone | issues |
|-----------|--------|
| T1, the facts and the frame | t-facts, t-frame |
| T2, page 1 whole | t-facts-houses, t-houses, t-handoff |
| T3, page 2 | t-facts-recipes, t-repo, t-recipes, t-builder |
| T4, page 3 and the graph | t-facts-resources, t-resources, t-graph |
| T5, the box | t-box, t-said, t-sys |
| T6, a real machine | t-loader |

## 9. The author's words

### 2026-12-25 (Q-T1 to Q-T6)

Asked six questions on the design page, each with a recommendation,
the author answered:

    Q-T1: a is correct
    Q-T2: a again
    Q-T3: I don't fully understand the ramifications of this, so I'm
    ok deferring to you, with b
    Q-T4: a is correct. simple is good
    Q-T5: a, yes. TUI can edit the config.
    Q-T6: a, yes. each resolvable unit. thus, a snapshot.

So the TUI reads one structured reply from the daemon, written and
read by libucl (Q-T1); it is a program of its own, shtetl-tui (Q-T2);
the daemon tells it when the picker has the terminal, and it shows the
roll's steps live (Q-T3, section 5); a schedule is shown as its cron
fields are written (Q-T4); the TUI adds a repository through a new
verb that writes the setting and clones it at once (Q-T5); and a
house's beam bar counts every snapshot the lake lacks (Q-T6).

### 2026-12-25 (Q-T8)

Asked what `shtetl facts` says of a house's versions when the daemon
finds a run and no lake, as when the lake's pool was not imported,
with (a) recommended, the author answered:

    ok Q-T8 is fine

taken as the recommendation: with no lake, a house's versions are
the run's alone, and the count of what the lake lacks is left out, as
the beam is (t-facts-houses, FA29).

### 2026-12-25 (Q-T7)

Asked how `shtetl repo` records a new repository, and told that a
rewrite of shtetl.conf through shtetl's own reader and writer keeps
every value but not the person's comments and layout, the author
asked first:

    So we have the ability to read and write UCL (though we don't use
    ucl, I don't know why). If we can do this why can't we just
    ingest and rewrite the repo list in the recipe conf?

and then, told that it can:

    great let's continue with this resolution for T7

taken as (b) as the question then stood: `shtetl repo` reads
shtetl.conf, adds the repository under `remotes.recipes`, and writes
the whole file again through show's writer, in a variant that prints
one file's own settings without the layers' comments, as a new file
renamed over the old one (t-repo).

### 2026-12-26 (t-repo)

Told that `shtetl repo` had been built to clone the repository first
and switch the new shtetl.conf in only after, its reply held until
then, one at a time, a Ctrl-C stopping it; and that a repository
named foundations, containers or systems would sit where zconfig
keeps its own recipes, the author answered:

    I think you've gone overboard anyway. Why are we cloning and
    stuff. Just edit the file, or edit a temp file and atomic
    rename... KEEP IT SIMPLE STUPID. yeah just fail those three
    names. Let's continue

So `shtetl repo` writes the setting alone, a new file renamed over
shtetl.conf, and replies at once; the clone is the next foundation
build's (plan 4 of sprint 1). shtetl.conf's check refuses a
repository named foundations, containers or systems.

### 2026-12-26 (page 3 at 80 columns)

Told that at 80 columns page 3's dataset names were too narrow to tell
two versions of a house apart, and asked whether to drop the AVAIL
column there, which is the pool's free space for every dataset
without a quota, the author answered:

    This all looks fine. Let's drop the column at 80 sure. Keep
    working :) you're doing great

So page 3 draws AVAIL only where the window has its six columns
beyond the floor, and at the floor the dataset's name has them.

### 2026-12-26 (Q-T9: zfs_rebase's lines on the terminal)

Told that after Ctrl-C at the picker inside the TUI zfs_rebase's last
lines stepped right across the shell's screen (Q-T9), and that -qq,
as ruled on 2026-11-14, leaves out only the final check's report and
the hints, the author answered:

    I was also thinking that we could enrich zfs rebases return codes
    so that in -qq mode we could know and report the failures
    ourselves. This means only one app needs to own rendering at a
    time

and then:

    we could trap both the string in a separate pipe stream if zfs
    rebase reports these strings to an error pipe instead of an output
    pipe, though, right? and then render those strings ourselves? the
    problem we're tryign to avoid is render-smashing

Told that zfs_rebase already writes every line of a run to standard
error, and the picker draws only on standard input and output, so
that the change is shtetl's alone, the author answered:

    great!

So the picker's step keeps the person's terminal for its standard
input and output, and its standard error is the job's pipe, as every
step's is: zfs_rebase's words go to the house log, and the step's
failure is the last line it wrote (t-said). A request from a terminal
sends two descriptors. zfs_rebase is not changed, and -qq stays as
ruled. Q-T9 has no lines left to step.

### 2026-12-26 (the restore's question)

Told that on shtetl-sys, at 100 columns, the restore's question was
cut before "and it is frozen", a real version's name pushing the
warning's end off the bar, and asked whether to shorten the question
by dropping the version's name, which the details pane shows chosen
just above it, the author answered:

    yes go ahead and shorten

So r in the pane asks "restore H? its newer versions are destroyed,
and it is frozen", whole at 80 columns for a name of up to 14
characters, and the request still names the version chosen (t-sys).

Of the original request, the same day as Q-T1:

    I'm thinking the aesthetic is like inverted color badges eg like
    blue background black text badge for updateable, green for
    updated, red for stalled, etc to the right of all houses. Blue
    filling int block drawing chars for beam coherence, yellow badge
    for saving... you can dream up a good idea. Maybe make a design
    webpage to go through first before you code up a TUI frontend to
    shtetl

### 2026-12-26 (the loader)

Told that nothing puts a system's new loader on the EFI partition, in
FreeBSD or in shtetl, the author asked for it before the recipe of
the machine's first system:

    let's finish tackling the problem of the bootloader not getting
    updated by shtetl

Offered two slots, the new loader either made the default at once or
tried once and made the default when the machine comes up:

    I like the try once option. it's the more mature version, and it
    still doesn't require human intervention

And told that a loader which hangs still needs the machine reset:

    I have a kvm with apci extensions, so that's already fine

## 10. The loader (t-loader)

Outer space's end sets bootfs to the system's new version. On UEFI the
firmware starts loader.efi from the EFI system partition, and that
file is nobody's: a system's new one stays in its /boot. So:

1. The loader the machine was started from is a fact: loader.efi puts
   its device and path in the firmware's variables LoaderDev and
   LoaderPath, and libefivar gives the partition and the file.
2. The switch. After bootfs is set and before the reboot, the
   version's /boot/loader.efi is compared with that file. The same
   bytes, and nothing is done. Else it is written to the one of
   EFI/shtetl/a.efi and b.efi the machine was not started from, given
   a boot entry, last in BootOrder, and named in BootNext, which the
   firmware takes once.
3. The daemon's start on a system: started from a slot, that slot's
   entry becomes the first of BootOrder. Coming up is the proof.
4. A trial that hangs changes nothing: the next reset starts the
   loader before it, on the new version, and status says the loader is
   not the running system's.

The machine's own loader and its entry are never written. Nothing is
kept: the slot in use and the default are read from the firmware. A
machine without UEFI is left as it was.

`shtetl activate S` of the system the host runs was refused ("S:
booted"). It now makes S's active version what the next boot takes,
bootfs and loader, without outer space. A machine's first system needs
it: tried once with zfsbootcfg(8), it is running when it is to be made
the default. It also stages again a loader whose trial failed.
