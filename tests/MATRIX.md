# The test matrix

Each phase's problem space is plotted before its tests (CLAUDE.md,
Testing): its dimensions named and crossed into cells, and every cell
given a disposition -- the test that covers it, an existing test it
maps to, or a deferral with its reason and the work that unblocks it.
A cell with no row here is a hole.

A family is a letter and a phase; a cell is the family's letter and a
number, which never changes once given. With every letter taken, a
family is two letters (NS, m5-nest). A retired cell keeps its row,
marked retired with the reason. Each test's comment names the cells
it covers.

## Family M: the allocators (m1-tree)

Dimensions: the allocator (calloc, realloc, strdup) by what the
system does (gives the memory, refuses it). A refusal is logged to
syslog and ends the process with 1 (plan 10).

| cell | allocator | system | expected | disposition |
|------|-----------|--------|----------|-------------|
| M1 | sh_calloc | gives | zeroed memory | tests/check_mem.c |
| M2 | sh_calloc | refuses | "out of memory" logged, exit 1 | tests/check_mem.c (n times size overflows) |
| M3 | sh_realloc | gives | grown, contents kept | tests/check_mem.c |
| M4 | sh_realloc | refuses | "out of memory" logged, exit 1 | tests/check_mem.c (SIZE_MAX) |
| M5 | sh_strdup | gives | the copy | tests/check_mem.c |
| M6 | sh_strdup | refuses | as M2 | deferred: no string can be made long enough to fail it; the path is M2's, through the same function |
| M7 | sh_memstream | gives | a stream into the buffer | tests/check_daemon.c (every reply) |
| M8 | sh_memstream | refuses | as M2 | deferred as M6: the path is M2's |

## Family Z: the ZFS layer (m1-zfs)

Dimensions: each call of src/core/zfs.h by what it meets: the dataset
there or not, a snapshot or a filesystem, set or inherited, mounted
or not, with snapshots, children or a mount inside it. The cells are
written once, in tests/zcells.c, and run twice: over the fake in make
check (tests/check_zfs.c) and over libzfs on the box
(tests/box/zcheck.c, from tests/box/run.sh). A refusal is read by its
words. The fake's data is words; the box's are files.

| cell | call | what it meets | expected |
|------|------|---------------|----------|
| Z1 | create | a new name, with properties | made, the properties set locally from its birth, nothing mounted |
| Z1 | create | the name taken | "exists" |
| Z1 | create | the parent missing | "no parent" |
| Z2 | user | set on it | its value, 0 |
| Z2 | user | set above it | the ancestor's value, 0 |
| Z2 | user | set nowhere | 1 |
| Z2 | user | a native property | 1: none of the user properties |
| Z2 | user | no such filesystem | "no such filesystem" |
| Z3 | local | set locally on two, inherited below one | the two, each with its value |
| Z3 | local | FN stops | FN's value returned |
| Z4 | children | children and a grandchild | the children only |
| Z4 | children | FN stops | FN's value returned |
| Z4 | children | no such filesystem | "no such filesystem" |
| Z5 | snapshot | three at once, a property | all taken, the property on each |
| Z5 | snapshot | three at once | one createtxg for the three: one transaction, as lzc_snapshot takes them, which the fake gives too (t-facts-houses: a save counted once) |
| Z5 | user | a snapshot | its own, else its filesystem's |
| Z5 | snapshot | one name taken | "taken", none taken |
| Z5 | snapshot | a filesystem missing | "no such filesystem", none taken |
| Z5 | snapshot | a name twice | "named twice", none taken |
| Z5 | snapshot | a filesystem's name | "not a snapshot's name", none taken |
| Z5 | user | no such snapshot | "no such snapshot" |
| Z6 | snapshots | two | oldest first |
| Z6 | snapshots | a child's | its own only |
| Z6 | snapshots | FN stops | FN's value returned |
| Z6 | snapshots | no such filesystem | "no such filesystem" |
| Z7 | rollback | an older snapshot | "not the newest snapshot" |
| Z7 | rollback | a snapshot not there | "not the newest snapshot" |
| Z7 | rollback | a filesystem with none | "not the newest snapshot" |
| Z7 | rollback | the newest, mounted | what came after it gone, still mounted |
| Z7 | rollback | no such filesystem | "no such filesystem" |
| Z8 | mount | mounted there already | nothing done |
| Z8 | mount, mounted | a child inheriting the mountpoint | mounted below its parent's |
| Z8 | unmount | another mounted inside | "busy" |
| Z8 | unmount | mounted, then not | unmounted; then nothing done |
| Z8 | mount | canmount off | "canmount is off" |
| Z8 | mount | mountpoint none | "no mountpoint" |
| Z8 | mounted | no such filesystem | "no such filesystem" |
| Z9 | destroy | mounted, with snapshots and a child | "mounted" |
| Z9 | destroy | with snapshots and a child | "has snapshots" |
| Z9 | destroy | snapshots | destroyed |
| Z9 | destroy | a child only | "has children" |
| Z9 | destroy | nothing in the way | destroyed |
| Z9 | destroy | a filesystem or a snapshot not there | "no such dataset" |
| Z10 | set | a user property on a filesystem | its value; below it inherited (m3-roll) |
| Z10 | set | set there already | replaced |
| Z10 | inherit | set there, set above | the ancestor's value |
| Z10 | inherit | not set there | nothing done |
| Z10 | inherit | set there, nothing above | unset: 1 |
| Z10 | set, inherit | no such filesystem | "no such filesystem" |
| Z11 | snapinfo | two snapshots | guids apart, createtxg in order (m4-zfs) |
| Z11 | snapinfo | no such snapshot | "no such snapshot" |
| Z12 | clone | a snapshot, a property | a clone, the property from its birth, its origin read back |
| Z12 | origin | no clone | 0 |
| Z12 | clone | no such snapshot; the name taken; no parent | "no such snapshot"; "exists"; "no parent" |
| Z9 | destroy | a snapshot with a clone | "has clones" (m4-zfs) |
| Z13 | promote | a clone | the origin's snapshots up to the clone's now its, the origin a clone of it |
| Z13 | promote | no clone | "not a clone" |
| Z14 | send | whole | the target made, its snapshot the source's guid |
| Z14 | send | whole onto a filesystem there | "exists" |
| Z14 | send | incremental | the next snapshot, the source's guid |
| Z14 | send | incremental onto a newest snapshot that is no counterpart; onto no filesystem; from no snapshot | "newest snapshot is not FROM's counterpart"; "no such filesystem"; "no such snapshot" |
| Z14 | send | a clone stream | the target a clone of ORIGIN, its snapshot the source's |
| Z14 | send | a clone stream onto an origin no counterpart | "not FROM's counterpart" |
| Z14 | send | whole onto no parent, the stream longer than a pipe holds | the receiver's "TO: No such file or directory", not the sender's broken write, which dmu_send.c gives as EINTR (m6-vm: outer space's refusal said as "Interrupted system call") |
| Z15 | send cut | an incremental | a receive to resume; the target's newest as before |
| Z15 | send | while a receive to resume stands | "a receive to resume" |
| Z15 | resume | an incremental; a whole | the snapshot the source's; nothing left to resume |
| Z15 | resume | nothing to resume; the source destroyed | "no receive to resume"; "SNAP: no such snapshot" |
| Z15 | abort | an incremental; a whole | nothing to resume, the target as before; what the whole made gone |
| Z15 | abort | nothing to resume | "no receive to resume" |
| Z15 | send | after an abort | it lands |
| Z16 | set | a user property on a snapshot | its value there, not its filesystem's (m4-beam) |
| Z16 | set | set there already | replaced |
| Z16 | inherit | set on a snapshot | its filesystem's again |
| Z16 | set, inherit | no such snapshot | "no such snapshot" |
| Z17 | props | a filesystem: one set there, one inherited, a native one set there | the one set there, with its value (m4-beam) |
| Z17 | props | a snapshot with one set there | that one, not its filesystem's |
| Z17 | props | nothing set there | nothing |
| Z17 | props | FN stops | FN's value returned |
| Z17 | props | no such filesystem; no such snapshot | "no such filesystem"; "no such snapshot" |
| Z18 | create, children | made in a forked child, the layer opened before the fork | seen by the parent: the state is the kernel's, the fake's shared as it is (m4-beam) |
| Z20 | set | a mountpoint on a mounted filesystem with a mounted child | both mounted again below the new place (libzfs's changelist; P2.5) (m5-create) |
| Z20 | set | a mountpoint on one not mounted, canmount noauto; canmount on | left unmounted; mounted |
| Z21 | native | canmount set, canmount not set, a mountpoint inherited; no such filesystem | its value, "on", the parent's below it, exactly, no altroot before it; "no such filesystem" (m5-create) |
| Z22 | native, set | a mountpoint read and set back, on a pool with an altroot (the box's) | the same read again, mounted where it was: the altroot not set into the property (build run 9 placed s2web at the altroot twice) |
| Z23 | created | two snapshots; no such snapshot | the creation of each, within the hour, the second not before the first; "no such snapshot" (m5-roll, roll.depth's interval) |
| Z19 | send | whole; a clone stream | the filesystem made canmount=noauto, set there, so nothing mounts it at import (ruled 2026-11-03) |
| Z19 | send, resume | a whole cut, resumed | canmount=noauto, set there: on the box the cut's own receive did not set it |
| Z19 | send | incremental onto a filesystem with a user property of its own | the property kept: canmount is set locally, not received, as a first received set clears the local properties (dsl_prop_get_received) |
| Z24 | send | whole, and a clone stream, with properties given | each set on TO's filesystem as canmount=noauto is, there before the data lands (m5-restore) |
| Z25 | sizes | a filesystem; no such filesystem | its referenced bytes, more than 0 (m6-outer-space), its used no less, some available (t-facts-resources); "no such filesystem" |
| Z26 | zpool create, zpool destroy | a new pool on a device, its root given canmount=off; made again; destroyed; destroyed again | made, its root canmount off, set locally, not mounted; "exists"; nothing of it left; "no such pool" (m6-outer-space) |
| Z26 | zpool create, send | a whole stream into the new pool from a pool whose features are active, as the box's are | it lands: each feature the kernel supports is enabled, as zpool(8)'s create enables them, where libzfs's enables none and the receive is refused (m6-vm: shtetl-sys's root refused, 2026-12-25) |
| Z27 | bootfs | a filesystem of a pool; no such filesystem | taken; "no such filesystem" (m6-outer-space) |
| Z28 | pool of | a filesystem of the top's pool; a filesystem of a pool made on one device; no such filesystem | its pool's name, its health, its size with allocated and free no more, a disk; ONLINE, its one disk the device, at top-level vdev 0, a disk; "no such filesystem" (t-facts-resources) |

The streams' cells cut a stream through the driver (zc_cut): on the
box as probe P1 cuts it, zfs send into head -c into zfs receive -s;
in the fake, zfake_cut. A fake whose abort leaves what a whole made
fails Z15 "a cut whole taken away".

Disposition of every row above: tests/zcells.c, over the fake (make
check) and over libzfs (tests/box/run.sh). Deferred, with what
unblocks them:

- mount "mounted at PATH, not its mountpoint": the cell needs a
  mountpoint changed under a mounted filesystem. shtetl sets only
  user properties (Z10, m3-roll), and libzfs remounts a filesystem
  whose mountpoint it sets, so the cell waits for an issue that
  mounts something itself.
- destroy of a snapshot "has holds": shtetl takes no holds. ("has
  clones" is Z9's, from m4-zfs.)
- a walk refused by libzfs part way, and open refused: nothing a cell
  can do makes libzfs fail them; the fake fails them on request
  (zfake_fail) for the tests of their callers.

## Family S: the spaces and their skeleton (m1-spaces)

Dimensions: how many filesystems set shtetl:space locally to each
value (none, one, two), the values (a space's, another), where the
roots sit (apart, one inside another), whether the walk is refused;
then for the skeleton, each row's space found or not, its dataset
there or not, its making refused or not.

| cell | what is there | expected | disposition |
|------|---------------|----------|-------------|
| S1 | nothing marked | every space absent, nothing said | tests/check_spaces.c |
| S2 | one root of each, in two pools | each found | tests/check_spaces.c |
| S3 | a root with a filesystem below it, inheriting the value | the root only | tests/check_spaces.c |
| S4 | two roots of one space | "two lake roots: A and B", sorted; none taken | tests/check_spaces.c |
| S5 | a value no space has | "DS: invalid shtetl:space \"V\""; none taken | tests/check_spaces.c |
| S6 | a root inside another's | "DS: run root inside lake root R" | tests/check_spaces.c |
| S7 | the walk refused | its words; none taken | tests/check_spaces.c |
| S8 | a row's dataset missing | made, its properties from birth | tests/check_spaces.c |
| S9 | there already | left, nothing said | tests/check_spaces.c |
| S10 | the row's space absent | nothing made | tests/check_spaces.c |
| S11 | making it refused | its words | tests/check_spaces.c |
| S12 | the beam's rows (m4-beam), lake and run found | lake/containers and lake/systems, mountpoint none and readonly; run/foundations canmount off and readonly; run/containers mountpoint /containers; run/systems canmount off | tests/check_spaces.c |
| S13 | the own data's rows (m5-own-line), lake and run found | lake/data mountpoint none and readonly on; run/data mountpoint /data and canmount off (Y1) | tests/check_spaces.c |

On the box, discovery and the skeleton run inside the daemon's start,
which m1-foundation-start's box cells exercise; the ZFS calls under
them are family Z's.

## Family D: the daemon and the command (m1-daemon)

Dimensions: the daemon's start (the lock free or held, the socket's
path empty or holding something, the spaces found or refused); a
request (a verb, none, an unknown one, too many words, whole or in
pieces, larger than a socket takes, something that is no request);
the client (reads its reply, leaves before it, says nothing, reads
slowly); the end (SIGTERM, no daemon at all). A daemon is forked
over the fake on a socket listened on before the fork.

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| D1 | status | the spaces on standard output, nothing on standard error, 0 | tests/check_daemon.c |
| D2 | no verb | the usage on standard error, 2 | tests/check_daemon.c |
| D3 | an unknown verb | "shtetl: V: unknown command" and the usage, 2 | tests/check_daemon.c |
| D4 | retired 2026-12-23 (status takes a NAME, m7-status; ST3 to ST5) | | retired |
| D5 | a second daemon while one runs | "already running", 1, apart from a path's refusal, -1, so that it waits for nothing in outer space (OS21) | tests/check_daemon.c |
| D6 | a request in two writes, the header cut | answered whole: out, err, exit, nothing after | tests/check_daemon.c |
| D7 | a client that asks and leaves | the next answered | tests/check_daemon.c |
| D8 | a client that says nothing and leaves | the next answered | tests/check_daemon.c |
| D9 | a record that is no request | hung up on, nothing sent; the next answered | tests/check_daemon.c |
| D10 | SIGTERM | exit 0, the socket removed | tests/check_daemon.c |
| D11 | no daemon | "shtetl: SOCK: " and connect's words, 1, nothing on standard output | tests/check_daemon.c |
| D12 | the socket's path holding a file a dead daemon left | replaced, answered | tests/check_daemon.c |
| D13 | the spaces refused | -1 before the loop, their words, the socket removed | tests/check_daemon.c |
| D14 | the pidfile | the daemon's pid in it | tests/check_daemon.c |
| D15 | the socket | mode 0600 | tests/check_daemon.c |
| D16 | a request and a reply of 256 KiB | both whole, through partial writes | tests/check_daemon.c |
| D17 | a client that does not read a large reply | another answered meanwhile; the reply whole when read | tests/check_daemon.c |
| D18 | the rc script | started under daemon(8), stopped by its pidfile | by hand on the box (tests/box/README.md): passed on the box, 2026-10-20 |
| D19 | show | the site's settings, from zconfig where it is mounted, each with its layer | tests/check_daemon.c |
| D20 | show RECIPE | the recipe, its layers merged | tests/check_daemon.c |
| D21 | show a refused recipe | its words, nothing shown, 1 | tests/check_daemon.c |
| D22 | show with two recipes | the usage, 2 | tests/check_daemon.c |
| D23 | show, zconfig not mounted | "shtetl: ROOT: not mounted", 1 | tests/check_daemon.c |
| D24 | show, no config space | "shtetl: no config space", 1 | tests/check_daemon.c |
| D25 | the lake and the run found; the run not | the beam begun at the start, beam.log made in the log directory, the lake's foundation not beamed (no house on the run), "beam converged" in status after the foundations; no beam and no line (m4-beam) | tests/check_daemon.c |
| D26 | a request with descriptors (SCM_RIGHTS) | received with the request's first bytes, kept with the connection, closed with it unless an act takes them | tests/check_daemon.c |
| D27 | a reply held back (an attended roll) | the connection kept, read for a half-close; the reply framed and written when the act's end sends it; a half-close told to the act once | tests/check_daemon.c |
| D28 | a request from a terminal: its TERM, the terminal's type, sent before the arguments with the descriptors, or none | taken with the descriptors, an attended roll's: the picker's TERM that type; none sent, the picker has no TERM, the daemon's not handed on, and refuses, its refusal the stall's why (amended by t-said); a type sent twice, hung up on, nothing sent (D9) | tests/check_daemon.c |
| D29 | a child the daemon forked, alive after the daemon's exit (a send's, its parent killed mid-stream: O19) | holds no lock: the next daemon starts while it runs; the lock is the daemon's process's own, which a fork does not hand on (m6-lock) | tests/check_daemon.c |

Also run by hand on the mac (not in make check, since leaks(1) hangs
on a forked child that exits): a live daemon over the fake after 600
commands, no leaks.

## Family A: an actor's start (m1-foundation-start)

Dimensions, for a foundation as a crash left it: its head's
versions (some, none), what was written since the newest (nothing,
something), its children (none, one with versions, one with none),
what is mounted (nothing, the head, the head and a child inside it),
shtetl:stall (unset, set), a step refused or not; and across
foundations, how many and in what order ZFS walks them, and the walk
of <lake>/foundations refused. Expected throughout: every dataset
rolled back to its newest snapshot or destroyed where it has none,
children first, unmounted; no stall but shtetl:stall's or a refused
step's.

| cell | what the crash left | expected | disposition |
|------|---------------------|----------|-------------|
| A1 | versions, nothing written | idle at the newest; "foundation F idle V"; nothing said | tests/check_foundation.c; box: tests/box/run.sh |
| A2 | written since the newest, mounted | the writes undone, unmounted | tests/check_foundation.c; box: tests/box/run.sh |
| A3 | no version at all, mounted, a child | destroyed, children first; no actor; nothing said, no stall (m3-logs) | tests/check_foundation.c; box: tests/box/run.sh |
| A4 | a version on the head, a child with none | the child destroyed, the head idle | tests/check_foundation.c |
| A5 | the head mounted, a child mounted inside it, written | the child unmounted first (busy otherwise), the writes undone | tests/check_foundation.c |
| A6 | shtetl:stall set | stalled with its text, its newest kept; "foundation F stalled TEXT" | tests/check_foundation.c; box: tests/box/run.sh |
| A7 | a step refused | that one stalled with the refusal, said; the others started | tests/check_foundation.c |
| A8 | several | by name in status, whatever the walk's order | tests/check_foundation.c |
| A9 | the walk of <lake>/foundations refused | no start: the daemon does not start | tests/check_foundation.c |
| A10 | no foundations | none | tests/check_foundation.c |

Mutations of src/core/foundation.c, each caught: the parent unmounted
before its children (A3), nothing unmounted (A2), the stall never read
(A1), a head with no version kept (A3). On the box the daemon also
gives D10 (SIGTERM, its socket removed) on real pools.

## Family C: the configuration language (m2-language)

Carried from the first history with the language, every cell kept
but those the new model retires (marked so, with the reason). A
cell is closed by a return value, the tree a function built, or the
text an error sink caught; all of it runs on the mac in make check,
and its parse cells hold for whichever libucl is linked (the
contrib/libucl the portable build compiles, the textproc/libucl port
make check-freebsd links).

### CP: one file parsed (docs/configuration.md 2; src/core/parse.c)

Dimensions: input shape {empty, an object, a top-level array or
scalar}; UCL value kind {bool, int, float, time, string, heredoc,
null}; nesting {object in object, array, array of objects}; the
duplicate rule {scalar, object, nested, keys differing in case};
macros {top level, nested, each built-in name, an unknown name, the
same text where no macro can be}; variables {$NAME, ${NAME}, the
file variables}; failures {syntax, NUL byte, missing, not a regular
file, too large, nested too deep}; the library itself {the start-up
check}.

| cell | scenario | disposition |
|------|----------|-------------|
| CP1 | an empty file is an empty object | covered: check_parse.c |
| CP2 | a top-level array or scalar is refused | covered: check_parse.c |
| CP3 | every scalar kind arrives typed: bool (true, false, yes, off), int (10, 0x10, 1k), float (15.10), string, null | covered: check_parse.c |
| CP4 | an unquoted time (30d, 10min) arrives as a number, never a string | covered: check_parse.c |
| CP5 | a heredoc is verbatim: no escapes, no expansion, a `.include` line inside is text | covered: check_parse.c |
| CP6 | nesting: objects, arrays, arrays of objects; keys in the order written | covered: check_parse.c |
| CP7 | a scalar key written twice is refused, with its line | covered: check_parse.c |
| CP8 | an object key written twice is refused (libucl's default would merge them) | covered: check_parse.c |
| CP9 | a duplicate inside a nested object is refused | covered: check_parse.c |
| CP10 | keys differing only in case are two keys | covered: check_parse.c |
| CP11 | `.include` at the top is refused as a macro, with its line, and no file is read | covered: check_parse.c |
| CP12 | `.priority` inside an object is refused as a macro, with its line | covered: check_parse.c |
| CP13 | `.try_include`, `.includes`, `.load` and `.inherit` are each refused | covered: check_parse.c |
| CP14 | an unknown `.foo` is refused as a macro | covered: check_parse.c |
| CP15 | `.include` as an array element or as a value is plain text | covered: check_parse.c |
| CP16 | `$FOO`, `${CURDIR}` and `$FILENAME` stay literal, in strings and heredocs | covered: check_parse.c |
| CP17 | a syntax error is refused, naming the file | covered: check_parse.c |
| CP18 | a NUL byte in the input is refused | covered: check_parse.c |
| CP19 | a missing file is refused, naming it | covered: check_parse.c |
| CP20 | a directory is refused: not a regular file | covered: check_parse.c |
| CP21 | a file over the size limit is refused | covered: check_parse.c |
| CP22 | every node of a parsed tree names its file as its layer | covered: check_parse.c |
| CP23 | the start-up check passes on the linked libucl: a macro refused at line 1, `$` literal, a duplicate refused, a heredoc marked and a string not | covered: check_parse.c |
| CP24 | every refusal names the file | covered: check_parse.c |
| CP25 | a value nested more than 64 deep is refused, naming its key path | covered: check_parse.c |
| CP26 | a heredoc is marked as lines, one line or many; a quoted string is not, though its text be the same; a copy keeps the mark | covered: check_parse.c |

### CL: one file of the new syntax (sprint 3; src/core/lines.c)

Dimensions: the line {empty, a comment, name: value, name {, a word, },
none of them}; the value {one word, many, with the syntax's own
characters, none}; the key {plain, a colon inside, a brace, empty,
twice}; blocks {empty, nested, not closed, closed twice, too deep};
bytes {text, a control character, NUL}; the end {a newline, none}. What
is taken is also written, and read back as the same tree.

| cell | scenario | disposition |
|------|----------|-------------|
| CL1 | an empty file, blank lines and comments are no keys | covered: check_lines.c |
| CL2 | name: words is a string, the blanks around it dropped | covered: check_lines.c |
| CL3 | name { ... } is an object, nested, indented or not | covered: check_lines.c |
| CL4 | a word alone is true; every node names its file as its layer | covered: check_lines.c |
| CL5 | a value holds # " $ \ : { and } as written | covered: check_lines.c |
| CL6 | a key with a colon inside, with a value and alone; no newline at the end | covered: check_lines.c |
| CL7 | an empty block; the keys' order; one name in two blocks | covered: check_lines.c |
| CL8 | a name with no value is refused | covered: check_lines.c |
| CL9 | two words, a block on one line, a brace in a key, no key, words after } refused | covered: check_lines.c |
| CL10 | a name given twice in one block, in any two forms, is refused | covered: check_lines.c |
| CL11 | a } with no block is refused | covered: check_lines.c |
| CL12 | a block not closed is refused at the line that opened it | covered: check_lines.c |
| CL13 | a carriage return, DEL or NUL is refused, in a comment too | covered: check_lines.c |
| CL14 | blocks 8 deep are taken, 9 refused | covered: check_lines.c |

### CR: a recipe of the new format (sprint 3; src/core/recipe.c)

Dimensions: the kind {foundation, container, system}; the place {the
top, a repository, both, neither}; imports {none, one, a chain, one
reached twice, from the top into a repository, a cycle, missing, too
deep}; each key's value {right, wrong form, wrong word}; what two layers
give {alike, joined, different}; each part of the directory {there,
wrong form, another kind's, no part of a recipe, given by two layers};
the merged recipe {whole, lacking, at odds with itself}. Each refusal is
held to its whole text, and one run reports every layer's.

| cell | scenario | disposition |
|------|----------|-------------|
| CR1 | a foundation with every key and part it takes; patches in name order, README left out | covered: check_recipe.c |
| CR2 | a container, a list as words and as a block; files walked, dot files among them; dot files and README beside the parts passed over | covered: check_recipe.c |
| CR3 | an empty system | covered: check_recipe.c |
| CR4 | an import merges before what imports it, once, though reached twice | covered: check_recipe.c |
| CR5 | ver from three layers kept, all; pkg joined; a name alone joined by a block | covered: check_recipe.c |
| CR6 | a question two layers ask: the first's words, nostore if either says it | covered: check_recipe.c |
| CR7 | a repository's recipe imports in its repository; the top's reaches in by REPO/, and what that imports is the repository's | covered: check_recipe.c |
| CR8 | a cycle, named; a missing import; a directory with no recipe file | covered: check_recipe.c |
| CR9 | one recipe at the top and in a repository | covered: check_recipe.c |
| CR10 | no such recipe | covered: check_recipe.c |
| CR11 | a target of no kind, or of no name | covered: check_recipe.c |
| CR12 | imports 16 deep taken, more refused | covered: check_recipe.c |
| CR13 | a key of none, or of another kind | covered: check_recipe.c |
| CR14 | each word key's bad word; a list's name given twice; a block for words and the reverse | covered: check_recipe.c |
| CR15 | datasets, requires and quiz: each wrong value | covered: check_recipe.c |
| CR16 | a foundation's branch, kernel, datasets and patches: each wrong value | covered: check_recipe.c |
| CR17 | in the directory: a misspelt part, another kind's, a directory for a file and the reverse, a link | covered: check_recipe.c |
| CR18 | one path in files/ from two layers | covered: check_recipe.c |
| CR19 | one entry given differently by two layers | covered: check_recipe.c |
| CR20 | ver that cannot all hold, across layers; a foundation with no branch or kernel | covered: check_recipe.c |
| CR21 | two datasets at one mount point, own and borrowed; a container that requires itself, or one that is not there | covered: check_recipe.c |
| CR22 | a derive entry with no script, a script with no entry | covered: check_recipe.c |
| CR23 | flattened from two layers: jail.options joined, a missing last newline made; the scripts numbered by layer | covered: check_recipe.c |
| CR24 | flattened files read-only, a script that runs still runs, an empty file | covered: check_recipe.c |
| CR25 | the flattened recipe read back with no repository, and written again: byte for byte the same | covered: check_recipe.c |
| CR26 | read from a snapshot | covered: check_recipe.c |
| CR27 | a link on the way to it, among its files, or as its recipe file: refused; no recipe there | covered: check_recipe.c |

### CK: a recipe layer against its kind (docs/configuration.md 4; src/core/schema.c)

Dimensions: key {each key of docs/configuration.md 4}; kind
{foundation, container, system}; value {the right type, each wrong
type}; collection form {object, array shorthand, entry true, false,
object, string}; entry key syntax per collection; error reporting
{one, several, the path's spelling}.

| cell | scenario | disposition |
|------|----------|-------------|
| CK1 | every key of docs/configuration.md 4 is accepted in each kind that has it | covered: check_schema.c |
| CK2 | an unknown key is refused with the file and its key path | covered: check_schema.c |
| CK3 | a foundation-only key (src_branch, kernconf, buildopts, patches) in a container and in a system is refused: valid only in foundation recipe | covered: check_schema.c |
| CK4 | a container-only key (requires, jailconf) in a foundation and in a system is refused | covered: check_schema.c |
| CK5 | a string key given a number or a bool is refused: must be a quoted string | covered: check_schema.c |
| CK6 | ver, one constraint or a list of them: `>=15`, `=15.1`, `<16`, `<=15.1`, `>14` accepted; ``, `15.1`, `>=`, `=>15`, `>=15.x`, `>=15.` refused | covered: check_schema.c, check_cascade.c test_ver |
| CK7 | kernconf: a string is the config (a name, or a path in zconfig), a heredoc lines, even one line; a quoted string with a newline is a path and refused | covered: check_schema.c |
| CK8 | a path (kernconf's config): relative paths accepted; absolute, `.` or `..`, empty components, a trailing `/`, a control character refused | covered: check_schema.c |
| CK9 | import: an array of strings, or one string; a non-string element or a bad path refused | covered: check_schema.c |
| CK11 | pkg: array shorthand; entries true; false refused (dropping values is illegal); an entry with fields refused; bad names (empty, leading `-`, a space) refused | covered: check_schema.c |
| CK12 | datasets: paths by ZFS's characters; leading or trailing `/`, `//`, `.`, `..`, `@` refused | covered: check_schema.c |
| CK13 | dataset entries: true, or properties with string or bool values; false refused; a number refused (must be a quoted string); mountpoint, canmount and shtetl:* refused, and readonly too (ruled 2026-12-23); a bad property name refused | covered: check_schema.c |
| CK14 | commands and commands-external: a string; true, false, an object or an array of names refused; an empty string refused; label syntax | covered: check_schema.c |
| CK15 | derivations: {source, command}, both, in one file; false, an unknown field, a non-string field, half an entry refused; key path syntax | covered: check_schema.c |
| CK16 | requires: container names, array shorthand; false and a bad name refused | covered: check_schema.c |
| CK17 | patches: array shorthand; {ref, dir}; the three location forms (a URL, host/path, a zconfig directory); false, an absolute path, `..`, an scp-style address and an unknown field refused | covered: check_schema.c |
| CK18 | a collection given as a scalar is refused | covered: check_schema.c |
| CK19 | every error in a layer is reported, not only the first | covered: check_schema.c |
| CK20 | the key path quotes a component that is not a bare word (`datasets."usr/local".readonly`) | covered: check_schema.c |
| CK22 | a file of the default layer takes every kind's keys; shtetl.conf's sections of settings are no recipe keys, and a file it imports may have none; an unknown key is refused | covered: check_schema.c test_default |
| CK23 | src_branch: main, stable/N or releng/N.M; anything else refused: invalid branch | covered: check_schema.c |
| CK24 | a block of one kind's keys (foundation, container, system) in a file of the default: its keys checked as that kind's, another kind's refused; no import in it; not an object refused; a block in a block, or in a recipe's own file, an invalid key | covered: check_schema.c test_blocks |
| CK25 | retired 2026-12-23 (Q-S1): requires' entry is true or a list of dataset paths now, `nginx = [ "www" ]`, not an object with datasets; CK28 | retired |
| CK26 | root (Q-S1, all kinds): keyed by dataset path, entries true or properties, as CK12 and CK13 say; `datasets` an invalid key | covered: check_schema.c test_data |
| CK27 | data (Q-S1, a container's): keyed by dataset path as CK12 says, entries true, or properties as CK13 says and `in`; data in a foundation or a system refused, "valid only in container recipe"; `in` a string "O:D", O a container's name and D a dataset path; not a string, no `:`, a bad name or a bad path refused, "invalid placement" | covered: check_schema.c test_data |
| CK28 | requires (Q-S1): an entry true, or a list of dataset paths, `nginx = [ "www" ]`, the empty list taken as true is; an object refused, "must be true or a list of dataset paths"; an invalid path in the list refused as a dataset key is; the list form `requires = [ "db" ]` a container and none of its data | covered: check_schema.c test_data |

### CS: shtetl.conf (docs/configuration.md 3; src/core/site.c)

Dimensions: section {properties, build, roll, run, lake, a removed
one, an unknown one}; value {the right type, each wrong one};
roll.depth's forms {0, a count, an interval, each malformed one};
a keep {1 or more, 0, a string}; layers {built-in only, shtetl.conf
over it}.

| cell | scenario | disposition |
|------|----------|-------------|
| CS1 | every section, as docs/configuration.md 3 shows them, is accepted | covered: check_site.c |
| CS2 | an unknown section, or an unknown key in a section, is refused; a key at the top that is neither a section nor a recipe's key is refused | covered: check_site.c |
| CS3 | retired: the spaces section went with one root to a space, on the first history | - |
| CS4 | properties: sections default, lake, run, config, build; string or bool values; a number refused; mountpoint, canmount, shtetl:* refused | covered: check_site.c |
| CS5 | build.make_jobs: 0 or more; negative, a string, a float refused | covered: check_site.c |
| CS6 | retired: update.suffix, with the staging tree it named (plan 11) | - |
| CS7 | roll.depth: 0, 10, "7d", "6m", "1y", "12H" accepted; -1, "7x", "d7", "", "0d", 1.5 and an unquoted 30d refused | covered: check_site.c |
| CS8 | with no shtetl.conf the settings are the built-in ones (the properties, make_jobs 0, roll.depth 0, run.keep 2, lake.keep 5) | covered: check_site.c |
| CS9 | shtetl.conf sets one property; the rest stay built-in, each with its layer | covered: check_site.c |
| CS10 | a section the new model removed, update or retention, is an invalid key | covered: check_site.c |
| CS11 | the default recipe's keys beside the settings: checked by the recipe schema, and out of the settings' view | covered: check_site.c |
| CS12 | run.keep and lake.keep: 1 or more (the active version counts); 0, negative, a string refused | covered: check_site.c |
| CS13 | remotes.src: a URL or a host and a path accepted; a directory of zconfig, an scp-style address, empty, a number refused | covered: check_site.c test_remotes |
| CS14 | remotes.recipes: name = remote; a bad name, a kind's directory of zconfig (foundations, containers, systems: reserved, ruled 2026-12-26), a bad remote, a list refused; remotes.lake an invalid key (out of scope) | covered: check_site.c test_remotes |
| CS15 | the src remote built in, no recipe repository; shtetl.conf's repositories in the order it gives them (sh_site_repos) | covered: check_site.c test_load |
| CS16 | run.keep less than lake.keep in the merged settings (ruled 2026-10-20): equal by shtetl.conf's run.keep or by its lake.keep refused, "shtetl.conf: run.keep: must be less than lake.keep"; less accepted | covered: check_site.c test_load |
| CS17 | roll.depth read for the roll (sh_site_depth): built in 0; a count; an interval, back from now on the local calendar as date(1) -v goes, y, m, w, d, H | covered: check_site.c test_depth (m5-roll) |

### CC: the cascade (docs/configuration.md 5, 6; src/core/cascade.c)

Dimensions: layers {the default (shtetl.conf present or absent, its
imports), imports flat, nested, repeated, cyclic, missing, the
target}; where the recipe is {the top, a repository, two places,
none, a repository not cloned}; merge {one value (agree, disagree, over the default), text
pieces, ver, collection add, a field given again (over a recipe file,
over the default), a dataset property overridden, a derivation given
again, a commands piece, array shorthand, true over fields, false};
the default's keys {of the recipe's kind, of another
kind, settings}; order; checks after the merge; the target's
spelling.

| cell | scenario | disposition |
|------|----------|-------------|
| CC1 | layer order: shtetl.conf (the default) after what it imports, then the recipe's imports in order, then the recipe | covered: check_cascade.c |
| CC2 | no shtetl.conf: the recipe resolves with no default layer | covered: check_cascade.c |
| CC3 | an import's own imports merge before it | covered: check_cascade.c |
| CC4 | a recipe imported twice merges once, at its first place | covered: check_cascade.c |
| CC5 | an import cycle is refused, naming the files in it | covered: check_cascade.c |
| CC6 | an import of a missing file is refused, naming the importing file | covered: check_cascade.c |
| CC7 | ver: every file's constraints kept, in layer order, each with its file, to hold together; src_branch, one value: given again only alike, else refused naming both files | covered: check_cascade.c test_stacked |
| CC8 | buildopts, jailconf and kernconf's lines append: a piece from each file, keyed by it, lower layers first | covered: check_cascade.c test_stacked |
| CC9 | collections: a key added; an entry's fields compose across files, each given once | covered: check_cascade.c |
| CC10 | array shorthand merges as name = true; true over an entry with fields keeps the fields | covered: check_cascade.c |
| CC11 | false as an entry is refused in every kind of recipe: dropping values is illegal | covered: check_cascade.c test_nodrops |
| CC12 | what stacks in the default (shtetl.conf and its imports), every recipe keeps, commands included | covered: check_cascade.c test_nodrops, test_default |
| CC16 | order: keys keep their first place across layers; an overridden commands block stays where it was first defined | covered: check_cascade.c |
| CC17 | the first history's worked example, its default in shtetl.conf: pkg sudo, tmux, apache24, py311-certbot, nginx; datasets tmp, var, usr/local, www; commands certbot, nginx | covered: check_cascade.c |
| CC18 | a foundation with no src_branch after the merge is refused | covered: check_cascade.c |
| CC19 | a derivation given in a second file, alike or not, is refused, naming the first | covered: check_cascade.c |
| CC20 | a kernconf config path or a patches directory that does not exist in the config root is refused, naming the key | covered: check_cascade.c |
| CC21 | requires naming a container with no recipe, or the container itself, is refused | covered: check_cascade.c |
| CC22 | targets: `containers/nginx` and `containers/nginx.conf` alike; an unknown kind directory, `..`, a bad name, a nested path, a missing recipe refused | covered: check_cascade.c |
| CC23 | errors in several layers are all reported, and nothing is merged | covered: check_cascade.c |
| CC24 | each merged entry names the layer that added it and the one that last set it | covered: check_cascade.c |
| CC25 | patches: a lower layer's sources come first; a source a nearer layer changes keeps its place | covered: check_cascade.c |
| CC26 | every layer is checked against the target's kind: kernconf in a fragment a container imports is refused, naming the fragment | covered: check_cascade.c |
| CC27 | the ver constraints of all the files must leave a version: >=16 with <15, =15.1 with >15.1, refused naming the two | covered: check_cascade.c test_ver |
| CC28 | a dataset property a nearer file gives again, differently, overrides, with a warning naming both values and the first file | covered: check_cascade.c |
| CC29 | a commands block given in several files stacks: a piece from each, keyed by its file, lower first | covered: check_cascade.c |
| CC30 | an entry's field a second file gives again, alike or not, is refused (a patch source's ref); a field the first did not give composes (dir) | covered: check_cascade.c |
| CC31 | a recipe takes from the default only the keys of its kind (a container no kernconf, a foundation no jailconf), and none of shtetl.conf's settings | covered: check_cascade.c test_default |
| CC32 | what a recipe gives again of the default's one-value keys, derivations, entries' fields and dataset properties overrides it, each with a warning naming the value replaced and its file; the default's value given again alike is no override and warns nothing | covered: check_cascade.c test_default; configuration.md, example default |
| CC33 | what stacks, stacks with the default: pkg, ver, text, commands | covered: check_cascade.c test_default |
| CC34 | the files shtetl.conf imports are of the default too | covered: check_cascade.c test_default |
| CC35 | shtetl.conf is checked whole wherever it is read: a refused setting refuses a recipe's resolve, naming the setting; a file shtetl.conf imports holds no settings | covered: check_cascade.c test_site_checked; configuration.md, example settings-refused |
| CC36 | in ver a bare major is every minor of it: =15 any 15.x, <=15 takes 15.x, >15 begins at 16.0; N.N is that version; each form's range, and the meets they make (=15 with >=15.3; =15 with <15 and >15 with <16 refused) | covered: check_cascade.c test_ver; configuration.md, example ver |
| CC37 | kernconf: the config from one file of the stack, a second file giving it refused, alike or not; the default's overridden with a warning; lines stack with the default's and the imports'; merged as { file; lines } | covered: check_cascade.c test_stacked, test_default |
| CC38 | a kind's block of a default file: a recipe of that kind takes it as a layer of its own after the file's ("container in shtetl.conf"), its values saying so; what it gives stacks with the file's, a commands label a piece of its own; a one-value key given again overrides the file's, with a warning; another kind's block not taken; a file shtetl.conf imports may hold blocks | covered: check_cascade.c test_blocks; running a block's pieces is m5-create's |
| CC39 | a recipe in a repository is found there, its file named with it; its imports are read there, the default's at the top | covered: check_cascade.c test_repos |
| CC40 | one recipe in two places (the top and a repository, two repositories) is refused: "B: already defined in A", the top first, then the repositories in order | covered: check_cascade.c test_repos; configuration.md, example repositories |
| CC41 | a recipe in no place: "F: no such file" | covered: check_cascade.c test_repos |
| CC42 | a repository named but not there (not cloned yet) is an empty one | covered: check_cascade.c test_repos |
| CC43 | requires names a container of another repository: found | covered: check_cascade.c test_repos |
| CC44 | a path a recipe gives (kernconf's config, a patches directory) is in its repository, not at the top; one the default gives is at the top | covered: check_cascade.c test_repos |
| CC45 | an import is read in its importer's place, never across to the top: "import: R/F: no such file" | covered: check_cascade.c test_repos |
| CC46 | a house stacked on its foundation version's shaken recipe (show's text, parsed back): the first layer, taken as the default is | covered: check_cascade.c test_stack |
| CC47 | what stacks, stacks: the foundation's packages and datasets first | covered: check_cascade.c test_stack |
| CC48 | the foundation's ver kept with the house's, to hold together | covered: check_cascade.c test_stack |
| CC49 | the foundation's kind alone (src_branch, kernconf) left out | covered: check_cascade.c test_stack |
| CC50 | commands: the shaken blocks' pieces keyed by their files; the default's piece given again, alike, one piece | covered: check_cascade.c test_stack |
| CC51 | a dataset property the house gives again overrides the foundation's, with a warning; a derivation the default gives again, alike, says nothing | covered: check_cascade.c test_stack |
| CC52 | a house's ver the foundation's cannot meet: refused naming the foundation version | covered: check_cascade.c test_stack |
| CC53 | retired 2026-12-23 (Q-S1): requires' lists across layers are CC54 | retired |
| CC54 | requires' lists across layers (Q-S1): a list over true, or true over a list, keeps the list; two lists for one container the union, each path with its layer, a path given again adding nothing | covered: check_cascade.c test_data |
| CC55 | data across layers (Q-S1): properties compose and a nearer one overrides with a warning, as a root entry's do; `in` given in a second file refused, "already defined in F", alike or not | covered: check_cascade.c test_data |
| CC56 | the merged recipe's data (Q-S1, docs/configuration.md 7): an `in` whose O is not required, or whose D is not in O's list, refused, "data.K.in: O:D: not required"; a data key that lies below a required dataset's path, with no `in` on it or above it, refused, "data.K: below a required dataset"; an `in` on an entry that lies below another data entry refused, "data.K.in: below data.P" | covered: check_cascade.c test_data |

### CW: what show prints (src/core/show.c)

| cell | scenario | disposition |
|------|----------|-------------|
| CW1 | a merged recipe prints as UCL that parses back to the same keys, values and order | covered: check_show.c |
| CW2 | every value names its layer; one changed by a later layer names both | covered: check_show.c |
| CW3 | quotes, backslashes and control characters are escaped, and come back the same | covered: check_show.c |
| CW4 | a multi-line string prints as a heredoc; one ending in a newline, or holding the terminator line, still comes back the same | covered: check_show.c |
| CW5 | keys that are not bare words are quoted (`"usr/local"`, a URL) | covered: check_show.c |
| CW6 | a collection written empty prints as an empty object | covered: check_show.c |
| CW7 | the site settings print with built-in or shtetl.conf on each value | covered: check_show.c |
| CW8 | a key that stacks prints its values with their layers: ver a value a line, each ending in its layer (a comment never between [ and the first value, which libucl would read as part of it); buildopts, jailconf and each commands block as an object of pieces keyed by their files, heredocs where they hold lines | covered: check_show.c |
| CW9 | kernconf prints as { file; lines { pieces } }; only a collection's entries carry a layer comment, so lines prints as text does | covered: configuration.md, examples keys and text |
| CW10 | one file's own tree printed bare, as shtetl repo writes shtetl.conf again (t-repo, Q-T7): every recipe the cells above show, its merged tree | parses back to the same tree; no layer's comment (RP5 holds the text whole) | covered: check_show.c |

### CL: retired

main's command line (`shtetl -C DIR config show`, tests/run-cli.sh)
is gone: show is the daemon's verb, its cells D19 - D24 of family D,
and the doc examples run the daemon's show itself (tests/docshow.c).

## Family I: the shaken recipe in what it built (m2-shake)

Dimensions: writing {into a tree with nothing on the way, over the
file there, a link on a directory of the way, a link at the file's
place}, the flag {one a user may set, schg as root on ZFS}; reading
{back through the snapshot's view, a link on the way, the file a
link, none there, the live tree changed after the snapshot}. The
shaken recipe's text is show's (CW1 holds that it parses back).

| cell | what | expected | disposition |
|------|------|----------|-------------|
| I1 | written into a tree | the text, mode 0444, the flag set; directories made 0755 | tests/check_shake.c |
| I2 | written again | replaced, its flag cleared first and set again | tests/check_shake.c |
| I3 | a link on the way | "var/db: a link", nothing written through it | tests/check_shake.c |
| I4 | a link at the file's place | replaced by the file, the link's target untouched | tests/check_shake.c |
| I5 | read through .zfs/snapshot/SNAP | parsed, the layer named as asked | tests/check_shake.c (a directory standing in) |
| I6 | a link on the way in the snapshot | ".zfs/snapshot/S/var: a link" | tests/check_shake.c |
| I7 | the file itself a link | "PATH: a link" | tests/check_shake.c |
| I8 | no such snapshot or file | the system's words | tests/check_shake.c |
| I9 | written schg, as root on ZFS | the flag on, mode 0444 | box: tests/box/shake.c |
| I10 | schg | root may not write it, nor unlink it: EPERM | box: tests/box/shake.c |
| I11 | written again over schg | replaced, schg again | box: tests/box/shake.c |
| I12 | read back through a real snapshot's .zfs view | parsed | box: tests/box/shake.c |
| I13 | a link in the snapshot on the way | refused | box: tests/box/shake.c |
| I14 | the live file rewritten after the snapshot | the snapshot's read unchanged | box: tests/box/shake.c |
| I15 | read from the tree as it is, no snapshot (m3-pkg); a link on its way | parsed; "var/db: a link" | tests/check_shake.c |
| I16 | a directory made in a tree (m5-own-line, a view's mountpoint): missing on the way, there already, a link on the way or at its place | made 0755 with those on the way; left; refused, "PATH: a link", nothing made through it | tests/check_shake.c |

A link on the way is told from other refusals by looking at it once
it is refused (fstatat, not following it): the errno a component
opened without following a link meets is ELOOP on the mac's open,
ENOTDIR on its openat with O_DIRECTORY, EMLINK on FreeBSD.


## Family J: jobs, steps and children (m3-builder)

Dimensions: a step {a child, a call, a call adding steps, a call in a
child of its own (m4-beam)}; how a child ends {exit 0, exit N, a
signal, not run at all}; what it writes {lines, a last line with no
newline, a line past 4096, nothing, many lines}; what it leaves
{nothing, a process of its group}; the daemon's signals {ignored
there}; standard input; the job stopped while a child runs.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| J1 | children in order, ending well | a line "# STEP" as each begins, then each line it writes, in order; the end with no why | tests/check_job.c |
| J2 | a child exiting 3 | "STEP: exited 3"; its lines logged; no later step | tests/check_job.c |
| J3 | a failing child of 20 lines | retired (m3-logs): nothing is told again; a failing child's lines are in its log | - |
| J4 | calls: one adding a child, one failing | the added child runs; "STEP: its words", no later step | tests/check_job.c |
| J5 | a child killed by a signal | "STEP: killed by signal 9" | tests/check_job.c |
| J6 | a program not there | "STEP: exited 127", the reason in the log | tests/check_job.c |
| J7 | a last line with no newline | told at the child's end | tests/check_job.c |
| J8 | a line past 4096 bytes | told in pieces of 4096 | tests/check_job.c |
| J9 | stopped while a child runs | the child and its group killed and reaped, no end | tests/check_job.c |
| J10 | a child leaving a process of its group behind | the leftover sent SIGTERM at the step's end | tests/check_job.c |
| J11 | SIGTERM ignored by the daemon | the child's own again: a child sending itself SIGTERM dies of it | tests/check_job.c |
| J12 | a child reading standard input | /dev/null: it ends | tests/check_job.c |
| J13 | a forked call ending well | "# STEP" logged, then what it writes; the daemon not held while it runs; what it changes not the daemon's; the next step, the end with no why | tests/check_job.c |
| J14 | a forked call failing | "STEP: its words", the last line it wrote; its words logged; no later step | tests/check_job.c |
| J15 | a forked call sending itself SIGTERM, the daemon ignoring it | "STEP: killed by signal 15" | tests/check_job.c |
| J16 | stopped while a forked call runs, a child of its own under it | both killed, reaped, no end | tests/check_job.c |
| J17 | stopped while a child runs, the kqueue used on after, the job's memory reused (a house's job, the houses started again) | the child's watch taken off the kqueue before it is killed: no event of its exit comes after | tests/check_job.c |
| J18 | a child that closes its output and lives on (a forked call's exit tearing down a copy of the daemon is one, briefly) | the output's end handed once and its watch taken off, not handed at every kevent until the exit, a spin | tests/check_job.c |
| J19 | a child given descriptors of its own (sh_job_term) | its standard input and output those descriptors, its standard error the job's pipe, what it writes there logged and none of it on the descriptors; a failure, a forked call's or a program's, said by the last line it wrote; its exit the step's end; stopped, killed as any child (amended by t-said) | tests/check_job.c |
| J20 | a child on a terminal, given its type or none | TERM that type; none, no TERM at all, the daemon's not handed on | tests/check_job.c |

Mutations caught: the signals not put back (J11), no SIGTERM to a
step's leftovers (J10). On FreeBSD, make check-freebsd (in the box run)
runs the same cells: EVFILT_PROC and a child gone before it is watched
(ESRCH) are kqueue's there.

## Family T: the builder's turns (m3-builder)

| cell | what | expected | disposition |
|------|------|----------|-------------|
| T1 | a turn asked of a free builder | given at once | tests/check_job.c |
| T2 | turns asked while one is out | given in the order asked, one at each give | tests/check_job.c |
| T3 | the last given back | the builder free; the next ask given at once | tests/check_job.c |

## Family G: what a roll fetches (m3-src)

The cells run git for real, over repositories made in the scratch
directory and reached as file:// remotes. Mutations caught: the clean
left out (GS2); the reset made a checkout (GS2); byte order for natural
order, and hidden names listed (GP7); git apply without --3way (GP9);
a directory always at zconfig's top (GP4); the ref or the dir passed
over (GP3); a recipe repository cloned though there (GR3). The patch
sources' shallow fetch is economy, and no cell's: a mutation of it
fails nothing.

### GS: the src checkout (plan 6 step 1)

Dimensions: zbuild's src {not there, a checkout as an earlier roll
left it: at an older head, a tracked change, a patch's new file, an
untracked and an ignored file, a conflict in the index}; the src
remote {there, not}; the branch {on it, not}; the remote's form {a
URL, a host and a path}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| GS1 | no checkout yet | src at the branch's head | tests/check_src.c |
| GS2 | a checkout at an older head, a tracked change, an untracked and an ignored file | at the new head, nothing else | tests/check_src.c |
| GS3 | a conflict an earlier roll's patch left in the index | gone; at the head | tests/check_src.c |
| GS4 | the src remote not there | "src: fetch: exited 128"; no step after | tests/check_src.c |
| GS5 | the branch not on the remote | "src: fetch: exited 128" | tests/check_src.c |
| GS6 | a file an earlier roll's patch changed, the patch now dropped, its time 2000 | unpatched, its time now's (main 8b27e68) | tests/check_src.c |
| GS7 | sh_src_reset after a failed patch | the checkout at HEAD, clean | tests/check_src.c |
| GS8 | a remote as a host and a path | https://host/path | tests/check_src.c (sh_src_url) |
| GS9 | a remote as a URL | as written | tests/check_src.c (sh_src_url) |
| GS10 | a FreeBSD src fetch over https | the checkout of a real branch | box: tests/box/build.sh R1, R2 |

### GP: the patches (plan 6 step 2)

Dimensions: the sources {none, one from a remote, a directory of
zconfig, several}; a remote source's {ref, HEAD} by {dir, its top}; a
directory's place {zconfig's top, as the default gives it; a recipe
repository, as a recipe in it gives it}; the files {*.patch, others,
hidden, numbered past 9}; a patch {applies, its context moved, merges
three ways, already in, conflicts, its base unknown and not
applying}; a remote source {fetched, not reachable, its dir missing}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| GP1 | no patches | the src steps alone; ends well | tests/check_src.c |
| GP2 | a remote source, no ref, no dir | fetched at HEAD into patches/1; its top's patches applied | tests/check_src.c |
| GP3 | a remote source with a ref and a dir | fetched at the ref; the dir's patches, not the top's | tests/check_src.c |
| GP4 | a directory a recipe in a recipe repository gives | read in the repository's place | tests/check_src.c |
| GP5 | a directory shtetl.conf's foundation block gives | read at zconfig's top | tests/check_src.c |
| GP6 | several sources | applied in the recipe's order | tests/check_src.c |
| GP7 | 1, 2 and 10.patch beside README and .#3.patch | applied 1, 2, 10; the others never | tests/check_src.c |
| GP8 | a patch whose context moved | applied | tests/check_src.c |
| GP9 | a patch whose context changed, its base in the checkout | merged three ways | tests/check_src.c |
| GP10 | a patch already in | goes on | tests/check_src.c |
| GP11 | a conflict | "LOC: NAME: exited 1"; no patch after it | tests/check_src.c |
| GP12 | a patch whose base the checkout lacks, not applying | "LOC: NAME: exited 1" | tests/check_src.c |
| GP13 | a remote source not reachable | "LOC: fetch: exited 128" | tests/check_src.c |
| GP14 | a remote source's dir not in it | "patches: PATH: No such file or directory" | tests/check_src.c |
| GP15 | natural order | 2 before 10, a2 before a10, 02 and 2 by their bytes once equal, x before x1 | tests/check_src.c (sh_natcmp) |

### GR: the recipe repositories (plan 4)

| cell | what | expected | disposition |
|------|------|----------|-------------|
| GR1 | none named | no step | tests/check_src.c |
| GR2 | one missing from zconfig | cloned into its directory | tests/check_src.c |
| GR3 | one there, behind its remote | no step; its head as it was | tests/check_src.c |
| GR4 | one whose remote is not there | "NAME: clone: exited 128" | tests/check_src.c |

## Family F: a foundation's roll (m3-roll)

Dimensions: the foundation {no version: a first roll; a version: an
update; stalled}; the ask {idle, waiting, rolling, stalled}; where the
roll ends {well; failing at the recipe, the ver before or after the
checkout, a patch, the version, the snapshot}; the recipe's datasets
{none, a child under a parent it does not give}; the daemon stopped
while a child runs, then the actor started again. The rolls run over
the fake ZFS with git real, on tests/src-fixture.sh's repositories;
what a roll fails with is read from the error sink, "foundation F:
STEP: why". Mutations caught: no stall set (F5); nothing put back
(F5); the head not unmounted (F1); every version of kind create
(F2); a placeholder with canmount on (F1); no zbuild reset (F5); no
ver held to the branch (F7) or to REVISION (F8); a roll asked twice
(F3); a stall not cleared (F4); the default's properties alone (F1);
the commit not the src's (F1).

| cell | what | expected | disposition |
|------|------|----------|-------------|
| F1 | a first roll ending well | F made with the site's properties, lake's over default's, F and every dataset made canmount=noauto (ruled 2026-11-03); usr a placeholder, canmount off; usr/local; var with its atime; every dataset snapshotted at once, <ver>-<date>-create, shtetl:kind create and shtetl:commit the src commit; foundation.conf in the head, the record over the shaken recipe; F idle at it, unmounted; the builder free | tests/check_roll.c |
| F2 | an update ending well | a new version, -update, kind update | tests/check_roll.c |
| F3 | asked while it rolls | "F: rolling" | tests/check_roll.c |
| F4 | asked while stalled | the stall inherited away; it rolls | tests/check_roll.c |
| F5 | an update failing at a patch | what the roll wrote gone; shtetl:stall and status say the step and why; zbuild reset; the builder free | tests/check_roll.c |
| F6 | a first roll failing | its datasets destroyed; no status line, no stall | tests/check_roll.c |
| F7 | ver refused by src_branch | "recipe: FILE: ver: releng/15.1 is not >=16"; nothing made | tests/check_roll.c |
| F8 | ver refused by the checkout's REVISION | "version: FILE: ver: 15.1 is not >=16" | tests/check_roll.c |
| F9 | a checkout with no newvers.sh | "version: sys/conf/newvers.sh: No such file or directory" | tests/check_roll.c |
| F10 | stopped while a child runs, an update; started again | F at its newest version, what the roll wrote gone, no stall; then it rolls | tests/check_roll.c |
| F11 | stopped while a child runs, a first roll; started again | no foundation | tests/check_roll.c |
| F12 | the snapshot refused | rolled back, stalled "snapshot: why" | tests/check_roll.c |
| F13 | a second foundation asked while one rolls | "waiting" in status; it rolls when the first's turn is given back | tests/check_roll.c |
| F14 | status while it rolls | "foundation F rolling STEP" | tests/check_roll.c |
| F15 | a recipe that is not there | "recipe: ..."; nothing made | tests/check_roll.c |
| F16 | shtetl roll over the socket: a bad name, a space missing, no argument | "NAME: invalid name: why", "no build space", the usage | tests/check_daemon.c |
| F17 | the rc script starting the daemon, git found under service(8) | a roll's git runs | box: tests/box/build.sh R1 |
| F18 | foundation.conf schg, a roll over libzfs | as F1, on ZFS | box: tests/box/build.sh R1 - R4 |
| F19 | asked while zbuild is reset after a failure | rolling still: "F: rolling"; stalled only once the reset is over | tests/check_roll.c |
| F20 | a roll ending well; one failing | the beam told of the version, once; told nothing (m4-beam) | tests/check_roll.c |
| F21 | a version's snapshot | shtetl:branch, the recipe's src_branch, beside shtetl:kind and shtetl:commit | tests/check_roll.c |

## Family K: the build and the install (m3-install)

Dimensions: the kernel's sync {a file alike, changed, gone from the
new kernel, new; a link alike or changed; a directory where a file was;
in a kernel directory or outside one; a kernel directory the new
kernel has none of}; installworld's backups {each kind, and names that
are none}; a tree removed {with flags, not there}; the make steps {a
first roll, an update}; the configs {kernconf a name or a path,
buildopts, make_jobs}; a make {failing, stopped}. The unit cells run
on files in the scratch directory (tests/check_install.c); the roll's
over the fake ZFS with tests/bin/make, which leaves what each target
would and logs its words (tests/check_roll.c). Mutations caught: no
delete-old on an update, or one on a first roll; installworld without
install -C; no removal in the kernel's directories, or a kernel
directory the new kernel lacks kept; a file alike copied anyway; no
backups step; .old alone taken for a backup; flags not cleared (on
the mac, when the flag was uchg; now the box's R5); no
MAKEOBJDIRPREFIX; the ident not in capitals; a kernconf path at
zconfig's top; make_jobs passed over; the scratch directory kept;
kernconf's lines or buildopts left out.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| K1 | a kernel file alike | kept: its inode the same, its mode set where it differs | tests/check_install.c |
| K2 | a kernel file changed | a copy in its place: a new inode, the content and mode | tests/check_install.c |
| K3 | a file the new kernel has not, in boot/kernel; one outside | removed; kept | tests/check_install.c |
| K4 | a kernel directory the new kernel has none of | removed | tests/check_install.c |
| K5 | a link alike; a link changed | kept; replaced | tests/check_install.c |
| K6 | a directory where a file was | the file removed, the directory made | tests/check_install.c |
| K7 | installworld's backups | boot's *.old, kernel.old, libexec's ld-elf*.so.1.old, sbin/init.bak removed; boot/.old, ld-elf.so.1, init, loader kept | tests/check_install.c |
| K8 | a tree with flags; a path not there | removed; done | tests/check_install.c (nodump, a user's flag: FreeBSD's ZFS has no uchg); schg, root's, box: tests/box/build.sh R5, installworld's backups |
| K9 | the build | env MAKEOBJDIRPREFIX=OBJ make -C SRC -jN buildworld buildkernel SRCCONF KERNCONFDIR KERNCONF | tests/check_roll.c |
| K10 | a first roll's install | installworld (install -C) into the head, installkernel into the scratch directory, distribution; no delete-old, no backups | tests/check_roll.c |
| K11 | an update's install | delete-old before installworld; the backups removed after | tests/check_roll.c |
| K12 | the configs | the kernel config: include of the checkout's GENERIC for this machine, ident in capitals, kernconf's lines; src.conf: buildopts | tests/check_roll.c |
| K13 | kernconf a path | include of the file of zconfig in the recipe's place | tests/check_roll.c |
| K14 | make_jobs | -jN from the site | tests/check_roll.c |
| K15 | a make failing | "installworld: exited 2"; make's words in the foundation's log; rolled back and stalled | tests/check_roll.c |
| K16 | stopped in the build; started again | the head at its newest version | tests/check_roll.c |
| K17 | the obj cache | made on a first roll with the site's properties and canmount=noauto, mounted; the scratch directory gone after | tests/check_roll.c |
| K18 | an update's kernel | synced into the head: the kernel replaced, a.ko kept, b.ko and the debug files gone, c.ko new | tests/check_roll.c |
| K19 | a real build and install | a FreeBSD world and kernel in the head | box: tests/box/build.sh R3 |

## Family X: the packages and the commands (m3-commands)

Dimensions: what the recipe gives {commands-external, pkg, commands,
none of them, commands alone}; the head's resolv.conf {none, its own};
a step {ending well, failing}; devfs {mounted, left by a failure or a
crash}. The rolls run as family F's, with tests/bin's fake mount,
umount, pkg and chroot logging to the fakes' log, which the
commands-external of the recipes write to as well, so the log holds
the order; a fake chroot runs nothing. Mutations caught: no
commands-external, or no SHTETL_KIND; no devfs, or devfs left
mounted; nothing lent, or a lent resolv.conf kept, or one lent over
the head's own; no commands; a chroot for a recipe with neither pkg
nor commands; a label's last piece alone.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| X1 | commands-external | on the host, before anything in the chroot, SHTETL_ROOT, SHTETL_NAME and SHTETL_KIND set | tests/check_roll.c |
| X2 | pkg and commands | devfs mounted on the head's dev; pkg -c HEAD install -y -- the packages; each command piece by chroot HEAD /bin/sh -e -c, a label's pieces in file order (an import's first); devfs unmounted | tests/check_roll.c |
| X3 | pkg, the head with no resolv.conf | the host's lent for pkg, taken back after | tests/check_roll.c |
| X4 | pkg, the head with its own | not lent; kept | tests/check_roll.c |
| X5 | no pkg, no commands | no chroot, no devfs | tests/check_roll.c (K10's exact log of r1) |
| X6 | commands alone | devfs and the chroot; no pkg, nothing lent | tests/check_roll.c |
| X7 | a command failing | "commands: LABEL: exited 1"; rolled back, stalled | tests/check_roll.c |
| X8 | devfs left mounted by a failure, a stop or a crash | unmounted by sh_foundation_idle before the head | box: tests/box/build.sh R9 (the mac mounts no devfs) |
| X9 | real pkg and chroot | the packages in the head | box: tests/box/build.sh R3 |

## Family U: a pkg roll (m3-pkg)

Dimensions: the foundation {a version, none, stalled}; its recipe
{as the version was built, changed since}; the upgrade {ending well,
failing}. Run as family F's, the fakes logging. Mutations caught: a
failed pkg roll resetting zbuild (U3); kind update (U1); the version's
datasets not mounted (U1); the commit not the version's (U1); no
refusal without a version (U2, a crash); no list given the upgrade, or its names dropped (U1); install for upgrade, and no
resolv.conf lent for it (U1).

| cell | what | expected | disposition |
|------|------|----------|-------------|
| U1 | a pkg roll | F and the datasets its version's foundation.conf gives mounted; devfs, the resolv.conf lent, pkg -c HEAD upgrade -y -- the packages that file lists (ruled 2026-10-20), devfs off; nothing built; F@<ver>-<date>-pkg on every dataset, kind pkg, the version's shtetl:commit | tests/check_roll.c |
| U2 | a foundation with no version | "F: no version" | tests/check_roll.c |
| U3 | the upgrade failing | "pkg: exited 1"; rolled back, stalled; zbuild untouched | tests/check_roll.c |
| U4 | the recipe given a dataset and a package since the version | neither made nor upgraded: the version's recipe is the pkg roll's | tests/check_roll.c |
| U8 | a version whose foundation.conf lists no packages | no chroot, no pkg; the -pkg version made | tests/check_roll.c |
| U5 | asked of a stalled foundation | the stall cleared; it rolls | tests/check_roll.c |
| U6 | shtetl pkg over the socket: no argument, no such foundation | the usage; "NAME: no such foundation" | tests/check_daemon.c |
| U7 | a real pkg upgrade | the packages upgraded in a version of kind pkg | box: tests/box/build.sh R8 |

## Family R: real rolls on the box (m3-box)

tests/box/build.sh: the daemon, installed and started by rc, rolling
a real foundation from the FreeBSD src remote on a pool kept between
runs, asked as a person asks and watched through shtetl status, what
it did read from ZFS and the head. The cells the families above defer
to the box are these.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| R1 | shtetl roll box, a first roll, the daemon rc's (F17, GS10) | idle at <ver>-<date>-create | tests/box/build.sh |
| R2 | the version | every dataset kind create; shtetl:commit zbuild's HEAD; usr a placeholder; box and usr/local canmount=noauto, set there; its log, /var/log/shtetl/box.log, the build's step line and the version's | tests/box/build.sh |
| R3 | the head (K19, X9) | bin/sh and boot/kernel/kernel; the package in usr/local; the command's motd; no resolv.conf left | tests/box/build.sh |
| R4 | foundation.conf on ZFS (F18) | schg, 0444; the head unmounted | tests/box/build.sh |
| R5 | an update | idle at -update, kind update | tests/box/build.sh |
| R6 | two patches of one line, a three-way conflict | stalled "patches/local: 2-b.patch: exited 1", shtetl:stall, the newest version unchanged, zbuild clean | tests/box/build.sh |
| R7 | the patch taken out, rolled again | the stall cleared, idle at -update, the first patch in the checkout | tests/box/build.sh |
| R8 | shtetl pkg box (U7) | idle at -pkg, kind pkg, the version's commit | tests/box/build.sh |
| R9 | the daemon stopped in a command, started again (X8, K16, F10) | devfs left on the head, a marker the roll wrote in it, then devfs and the marker gone; idle at the newest, no stall; unmounted | tests/box/build.sh |
| R10 | every roll of the run | syslog one line, R6's stall, and nothing else (m3-logs) | tests/box/build.sh |

## Family L: where a roll's output goes (m3-logs)

Ruled 2026-10-20 (plan 18): a roll's output in its foundation's log,
syslog one line for each roll that fails.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| L1 | a roll ending well | its log, F.log: a line "# STEP" as each program begins, their output, "# version SNAP" last | tests/check_roll.c |
| L2 | a second roll | the log made anew: the first roll's lines gone | tests/check_roll.c |
| L3 | a roll failing | syslog one line, "foundation F: STEP: why", and nothing else; the log "# failed: why", then zbuild's reset | tests/check_roll.c |
| L4 | a log that cannot be made | the ask refused, "PATH: why"; the foundation as it was | tests/check_roll.c |
| L5 | a roll ending well | syslog nothing | tests/check_roll.c |
| L6 | the daemon's start | the log directory made | tests/check_daemon.c |
| L7 | the box: every roll of a run, the log of the last | box: tests/box/build.sh R2, R10 | box |

## Family B: the beam (m4-beam)

Plan 8.1: every dataset's copy converges to its owner's, foundation
versions from lake/foundations to the foundations run/foundations
holds (one is there only while a house there needs it, so the beam
makes none: a house's pull does, ruled 2026-11-03), house versions from
run/containers and run/systems to lake/containers and lake/systems.
Each snapshot the copy lacks after the newest of the dataset's history
whose guid the copy's space holds, wherever it is there, is sent, in
origin order, oldest first: an incremental onto a copy there, a clone
stream onto the space's snapshot of that guid for a copy that is not,
a full stream where no guid of the history is held. A receive to
resume goes first in its top; nothing is destroyed, and a failure
holds up only the streams that need it. The shtetl:* properties of
each filesystem and snapshot are made the owner's once its version is
all there, the version's top last: a version whose top snapshot holds
them has arrived. The actor converges at its start, when told, and on
a timer, backing off while a convergence fails.

Dimensions: the pair {foundations, containers, systems}; a dataset's
history on the owner's side {its own snapshots only, a clone of a
snapshot outside the pair, a clone of one inside it, promoted, its
origin's filesystem destroyed}; the copy's side {nothing of the
history, its origin's snapshot only, behind, up to date, a receive to
resume, its newest no counterpart, promoted, a snapshot pruned}; a cut
at each stream of a convergence; the properties {a snapshot's, a
filesystem's, changed or taken away on the owner}; the actor {start,
told, told while converging, the timer, failing, a space gone, stop};
what it says {status, the log}.

The cells run over the fake, whose state is shared with the children
the beam forks for its streams, as ZFS's is in the kernel (Z18); a
stream is cut by zfake_cut_nth, a space made unreachable by
zfake_export.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| B1 | a foundation the run does not hold; then its copy pulled whole at a version, as a house's pull makes it | nothing sent, as no house there needs it (ruled 2026-11-03); the pulled copy's properties made the owner's, "# arrived" its top's, nothing sent | tests/check_beam.c |
| B2 | later versions | an incremental each, oldest first, from the newest the copy holds | tests/check_beam.c |
| B3 | up to date | nothing sent, nothing logged | tests/check_beam.c |
| B4 | a version with a dataset new in it | that dataset a full stream, the others incrementals; the version arrived once all of it is there | tests/check_beam.c |
| B5 | a house version on the run, cloned from a foundation copy | on the lake a clone stream onto the lake's own foundation snapshot of that guid; the house's own dataset a full stream | tests/check_beam.c |
| B6 | a house's own dataset cloned from the version before's | a clone stream onto the lake's copy of that snapshot. Since m5-own-line no dataset of a house is cloned from another version's (Y9); the rule stays for any clone | tests/check_beam.c |
| B7 | a promote on the run before the beam | the promoted clone a clone stream onto the lake's copy of its newest held guid, sent from the owner's snapshot where the promote moved it; nothing else sent | tests/check_beam.c |
| B8 | a promote on the run after the beam | nothing sent; its next snapshot an incremental | tests/check_beam.c |
| B9 | the lake's copy promoted | nothing sent again; the owner's next snapshot lands | tests/check_beam.c |
| B10 | the old version destroyed on the run, before the beam and after | nothing sent, nothing destroyed on the lake | tests/check_beam.c |
| B11 | a snapshot the copy lacks older than its newest held, pruned there | not sent again | tests/check_beam.c |
| B12 | a cut at each stream of B2, B4, B5, B6 and B7 (a foundation's first copy is a pull's, M5) | the convergence failing with the stream's words, a receive to resume left, nothing destroyed; the next resuming it first, then going on; converged, every guid and property the owner's, each version arrived once | tests/check_beam.c |
| B13 | a receive to resume whose stream's snapshot is gone | "SNAP: no such snapshot"; failing; the receive left | tests/check_beam.c |
| B14 | a copy with a snapshot of its own since | "newest snapshot is not FROM's counterpart"; failing; nothing destroyed; the version not arrived, the other datasets' streams sent | tests/check_beam.c |
| B15 | a filesystem's properties | the owner's shtetl:* set on the copy; one the owner lets go let go on the copy; any other property of the copy's left | tests/check_beam.c |
| B16 | a version cut after its top's stream; its properties failing part way | the streams not needing the cut one sent; the top's copy without the properties, nothing arrived; both once the rest is there | tests/check_beam.c |
| B17 | a convergence after an arrival | "# arrived" not again | tests/check_beam.c |
| B18 | told while converging | converging once more at its end | tests/check_beam.c |
| B19 | the timer after a convergence ending well | the next after the period; told meanwhile, at once | tests/check_beam.c |
| B20 | failing again and again, then ending well | the next after the retry, doubled each time to the period; then the period | tests/check_beam.c |
| B21 | the run's pool exported, then imported | failing with the walk's words; converged once it is back | tests/check_beam.c |
| B22 | stopped while converging | its child killed and reaped, nothing ended; a beam begun again converges | tests/check_beam.c |
| B23 | status | "beam converging STEP", "beam converged", a line "beam failing WHY" for each failure | tests/check_beam.c |
| B24 | the log | "# send SNAP" and "# resume DS" as each stream begins, "# failed: why", "# arrived SNAP"; nothing for a convergence with nothing to do | tests/check_beam.c |
| B25 | a receive to resume outside the beam's roots | left alone | tests/check_beam.c |
| B26 | both pairs lacking | the foundations' streams first | tests/check_beam.c |
| B27 | a system version | as B5, into lake/systems | tests/check_beam.c |
| B28 | the box: box pulled to the run by hand; its updates beamed onto the copy; a house stand-in's versions beamed to the lake as clones of box's versions there, arrived, canmount=noauto; one's stream cut by hand and resumed by the next convergence, first, in beam.log | tests/box/build.sh (m4-box) | box |
| B29 | a clone the walk finds before its origin's dataset (a top cloned from a deeper one) | the origin's streams first, the clone a clone stream | tests/check_beam.c |
| B30 | a stream failing, another foundation lacking a version | only the streams that need the failed one held back (its dataset's later ones, the copies below one it was making); the other foundation beamed and arrived in the same convergence; the failed top sent nothing more until the next (ruled 2026-10-20: a failure holds up only what needs it) | tests/check_beam.c |
| B31 | syslog | a failure said once, "beam: why"; failing so again, nothing; a new failure said; nothing when it is over (ruled 2026-10-20) | tests/check_beam.c |
| B32 | every copy the beam makes | canmount=noauto: nothing mounts it but shtetl (ruled 2026-11-03) | mapped to Z19: every copy is made by sh_zfs_send, which sets it |
| B33 | a pull of a foundation version the run does not hold, F not on the run | full streams of that version, a parent first, then every later version; the asker told once the copy's top holds it, arrived, before the convergence's prune | tests/check_beam.c |
| B34 | a pull of a version the run's copy is behind | the copy brought to it and on; told as B33 | tests/check_beam.c |
| B35 | a pull whose stream fails | the asker told the failure, once; nothing destroyed; a pull asked while converging taken at the end | tests/check_beam.c |

## Family P: the prune (m4-prune)

Plan 8.2: counts, not ages. Each house keeps run.keep versions on zrun,
the active one counted, and lake.keep on zlake, run.keep less than
lake.keep (CS16). A version leaves a space only when the other space
no longer needs it there. A house version is pruned by destroying it,
children first. Until m5-own-line every filesystem of its space that
was a clone of one of its snapshots, the newer version's own data, was
promoted first; since then nothing is a clone of one (Y21).

The rules, as plan 8.2, 7.2 and the beam (8.1) make them; those
beyond 8.2's words are marked (+):

- zrun, a house version (the house actor's, after a roll): the newest
  run.keep complete versions kept, the active counted; an older one
  pruned once its copy on zlake has arrived at its newest snapshot. A
  version not complete is the roll's: not counted, not pruned.
- zlake, a house version's copy (the beam's): the newest lake.keep
  arrived copies of each house kept; an older one pruned once zrun no
  longer holds the version, or the beam would send it back (+). A copy
  not arrived is not counted and not pruned.
- zrun, a foundation's copy (the beam's): held only while a house
  there relies on it (ruled 2026-11-03): every version not older than
  the oldest one a filesystem on zrun is a clone of, since a house
  rolls through every foundation version in order (7.2, ruled), so
  one stalled or frozen on an old version keeps every later one for
  its rolls (+); older ones pruned, and with no clone the copy
  destroyed whole. The beam makes no foundation copy (B1).
- zlake, a foundation: required and forward (ruled 2026-11-03), as
  zrun's copy, the clones counted in either space, by guid, so a house
  version on zrun not yet beamed keeps its clone stream's origin on
  zlake (+), and every version from it on, the base of zrun's copy's
  next stream among them. Older ones pruned, the version's snapshot on
  every dataset of the foundation. With none required, the newest
  kept, until foundations are made on demand (sprints/future-work.md),
  when the foundation goes whole.
- a house's line (m5-revert, family O, O21 - O25), before the keeps:
  every version of a house on a later foundation version than its
  active one's goes, whatever the keeps, on zrun first and then on
  zlake, as a restore leaves it.

Versions are ordered by createtxg, a house version by its newest
create or update snapshot's (O7), never by name. The beam prunes all four at the end of each
convergence, with both spaces read anew (sh_prune, told through
be_done, the daemon's): a roll tells the beam of its version, so what
it frees goes at the convergence that carries it, and no other actor
prunes.

Dimensions: the object {a house version on zrun, its copy on zlake, a
foundation version on zlake, its copy on zrun}; the count {within the
keep, beyond it; the newest, older}; the other space {holds it whole,
part of it, none of it, no longer}; clones of it {none, the newer
version's data, a house version in the same space, one in the other
space}; a house behind {none, stalled or frozen on an old version};
the version {complete, an update under way}; the kind {container,
system}; the houses on one foundation {one, two}; a refusal part way;
the trigger {a convergence, a roll's end}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| P1 | zrun: a house version beyond run.keep, its copy arrived on zlake | the version destroyed, children first; nothing promoted since m5-own-line (Y21) | tests/check_prune.c |
| P2 | zrun: beyond run.keep, its copy part there or not there | kept | tests/check_prune.c |
| P3 | zrun: the count | the newest run.keep complete versions, the active counted; a version not complete neither counted nor pruned | tests/check_prune.c |
| P4 | zrun: the promote | retired by m5-own-line: no filesystem is a clone of a house version's snapshot, so nothing is promoted (Y21) | retired |
| P5 | zlake: a copy beyond lake.keep, zrun no longer holding the version | destroyed | tests/check_prune.c |
| P6 | zlake: a copy beyond lake.keep, zrun still holding the version | kept | tests/check_prune.c |
| P7 | zlake: a copy not arrived | neither counted nor pruned | tests/check_prune.c |
| P8 | zrun: a foundation copy's version older than every origin there | retired (m5-restore): older than every origin in either space, O8 | O8 |
| P9 | zrun: a foundation copy a house version there is a clone of | kept | tests/check_prune.c |
| P10 | zrun: a foundation copy newer than a stalled house's origin, no clone of it | kept: the house rolls through it | tests/check_prune.c |
| P11 | zrun: a foundation copy no filesystem there is a clone of | the copy destroyed whole, its newest too (ruled 2026-11-03) | tests/check_prune.c |
| P12 | zlake: a foundation's newest | kept | tests/check_prune.c |
| P13 | zlake: a foundation version a copy on zlake is a clone of | kept | tests/check_prune.c |
| P14 | zlake: a foundation version a house version on zrun is a clone of (by guid), its copy not on zlake yet | kept | tests/check_prune.c |
| P15 | zlake: versions newer than the oldest required, nothing a clone of them, not yet on zrun | kept: forward | tests/check_prune.c |
| P16 | zlake: an older foundation version, no clone in either space | destroyed, its snapshot on every dataset of the foundation | tests/check_prune.c |
| P17 | the order | retired (m5-restore): a house version by its newest create or update snapshot's createtxg, O7 | O7 |
| P18 | a system's versions | as a container's, under systems | tests/check_prune.c |
| P19 | two houses on one foundation | each counted alone; a version of one pruned leaves the other's | tests/check_prune.c |
| P20 | a refusal part way (a destroy) | said; what is left stays; the next prune takes it up from what ZFS shows | tests/check_prune.c |
| P21 | the trigger | told once at the end of each convergence (check_beam); the daemon's prune by shtetl.conf's keeps, a foundation's older version gone and in beam.log (check_daemon) | tests/check_beam.c, tests/check_daemon.c |
| P22 | what it says | each version pruned in beam.log, "# prune NAME"; a refusal once to syslog, "prune: why", and a line of status while it fails (ruled 2026-11-03) | tests/check_beam.c |
| P23 | a house's roll | its old versions pruned at the convergence that carries its new one, by P1 - P4; the house actor prunes nothing | mapped to P1 - P4 and P21; the roll's tell is m5-roll's |
| P24 | the box: no house, no copy of box on the run; the run keeping 1, the lake 2: the stand-in's S1 pruned on the run once arrived, kept on the lake; S3 added: S2 pruned on the run, S1 on the lake; box's first version kept on the run while S1's copy is on the lake (O8), then gone from both spaces, its update kept on both for S2's copy; each pruned in beam.log | tests/box/build.sh (m4-box) | box |

## Family H: a house made (m5-create)

Plan 4, 7.1: `shtetl create H --on F`, a container's first version,
the person picking the foundation and the container's requirements
checked against it, its ver for now (ruled 2026-11-03). The version is
cloned from F's
newest version, on zrun's copy of F: the create always asks the beam
to pull F from it on (B33), and the clone is made when it is told the
copy has arrived, before that convergence's prune (P), so a pulled
copy is never nothing's clone; where zrun holds the version already,
the next convergence's end tells it at once. The version's name is F's snapshot name without its
kind, then the house: 15.1-releng-<date>-nginx, below run/containers.
Its root and every dataset are clones of F's, each canmount=noauto, a
placeholder canmount=off; the root has shtetl:house H. The shaken
foundation recipe is read from the clone, which nothing has run yet,
and the house's recipe stacked on it (plan 5): its ver checked, its
datasets that F lacks made, its packages and the command pieces F
did not run run in a chroot of the version, mounted at its own path,
house.conf injected, schg; the create snapshot -r, kind create, taken
last, makes the version complete; then its root's mountpoint set to
/containers/H, mounted there. Any failure destroys the version and
refuses the create with why. The house actor, one for each value of
shtetl:house on run/containers' children, starts from ZFS: the newest
complete version active and mounted at /containers/H, an incomplete
version destroyed.

Dimensions: the ask {H a house already, H no container recipe, F no
foundation, F no version, ver not held, two asks at once}; zrun's copy
of F {none, behind the version, holding it}; the pull {lands, fails,
cut and resumed}; the version's datasets {the root, a child, a
placeholder, the house's own}; a step failing {the clone, a dataset,
a package, a command, house.conf, the snapshot, the mount}; the actor
at its start {no version, one complete mounted, one complete not
mounted, an incomplete one, two complete}; what it says {status, the
reply}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| H1 | create on F, the copy told arrived | the version cloned then: its name, shtetl:house, every dataset a clone of the copy's, canmount=noauto, the placeholder off as the lake's owner is; the create snapshot -r, kind create; mounted at <containers>/H, the placeholder not | tests/check_house.c |
| H2 | zrun holding none of F | the beam pulls F from its newest on; the clone made when told, the copy kept by the prune that follows | tests/check_house.c |
| H3 | zrun's copy behind F's newest | the pull brings the version onto the copy; then as H2 | mapped to B34: the house sees only the pull told |
| H4 | the pull failing | the create refused, "H: pull: why"; no version | tests/check_house.c |
| H5 | the house's own datasets | made below data/H, outside the version, with the recipe's properties, canmount=noauto (Y2; until m5-own-line, below the version) | tests/check_house.c |
| H6 | the recipe stacked on the shaken foundation recipe | its packages and the command pieces F did not run run in a chroot of the version; F's pieces not again | tests/check_house.c |
| H7 | house.conf | the shaken house recipe, schg, 0444, in the version | tests/check_house.c |
| H8 | ver not held by F's version | refused, the recipe's words; the version destroyed | tests/check_house.c |
| H9 | a step failing: a package, the snapshot | said, "house H: STEP: why"; the version destroyed, the house gone; the copy pruned at the next convergence (P11) | tests/check_house.c |
| H10 | H a house already; no recipe | "H: exists"; the recipe's words | tests/check_house.c |
| H11 | a second create of H while one is under way | "H: creating" | tests/check_house.c |
| H12 | the actor at its start: one complete version | active, mounted at /containers/H, mounted already left | tests/check_house.c |
| H13 | the actor at its start: an incomplete version | beside a complete one, destroyed by the house's start job after its jail; alone, a create cut short, destroyed at once; the newest complete one active | tests/check_house.c |
| H14 | the actor at its start: two complete versions | the newest by its origin's createtxg active; the others unmounted and put back to their own paths | mapped to W13 (m5-roll) |
| H15 | status | "house H active VERSION", "house H creating STEP" | tests/check_house.c |
| H16 | the daemon: shtetl create H --on F | the reply at once, the create the daemon's; the usage, an invalid name, "F: no such foundation", "H: exists"; a house with a complete version started with the daemon, its line in status | tests/check_daemon.c |
| H17 | the box: a container made on the M3 foundation, pulled | made by shtetl create on box's newest version, active, its root a clone of the run's copy, placed at containers/H; the copy pulled whole where nothing in either space relied on box (O8) | tests/box/build.sh (m5-jail) |
| H18 | the actor's start, ZFS refusing a step of putting one house in place (a mount) | said once, "house H: why"; that house "house H failed", left out, not mounted or started; the others active and started; a create of it "H: exists" (ruled 2026-11-05, Q-H1) | tests/check_house.c |
| H19 | the actor's start, ZFS refusing to destroy a house's incomplete version | the house active and its jail started all the same, the refusal said once, "house H: clean: why"; the next start destroys it | tests/check_house.c |
| H20 | a create or a roll failing after the commands' devfs is mounted on the version's dev | the devfs released before the version unmounts, so it is destroyed, and a roll's old version started again and stalled | tests/box/build.sh (m5-roll): s2app rolled with a piece that fails; the fake mount mounts nothing |

## Family N: a container's jail (m5-jail)

Plan 5, 7.3: a container is started and stopped through its jail,
made and removed from a block shtetl writes whole to
/etc/jail.conf.d/H.conf at each start and never reads back. The
block holds what main's held (ruled 2026-10-14 on main, carried): the
path, the version's root as ZFS has it mounted, /containers/H; the
hostname H; rc's start and stop; exec.clean; mount.devfs with
devfs_ruleset 4; the host's network inherited; then the pieces of the
house's jailconf, each line a tab in. The jailconf is read from the
shaken house recipe in the active version's create or update
snapshot, which nothing in the jail could have written: through the
snapshot of the dataset that holds var/db/shtetl, the one mounted
nearest above it. Start is jail -f FILE -cm H, which makes the jail
and leaves one that runs already as it is, so a start after a crash
is a first start; stop is jail -f FILE -r H, which undoes mount.devfs
only for a jail its configuration names (box run 1). The jail's name
is the house's, so jexec H and pkg -j H reach it, and a name of
digits only is refused, since jail(8) takes digits for a jail's id
(ruled 2026-10-14 on main, carried). A create starts the jail last,
after the place, and a failure to start is the create's; the house
actor's start starts every house's active version.

Dimensions: the block {its fixed lines, jailconf none, one piece,
pieces of several layers, a piece of several lines with blank ones, a
last line with no newline, a block there before, a directory it
cannot be written in}; the shaken recipe read {from the create
snapshot, from an update snapshot, var/db/shtetl in the root, in a
child dataset, the live tree changed after the snapshot, missing from
the snapshot, a link on the way}; jail(8) {starting, stopping, ending
well, refusing; the jail running already}; when {a create's end, the
actor's start, the daemon's start, the daemon's stop}; a name {digits
only, as a recipe's, create's, in requires}; what it says {status, the
log, the sink}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| N1 | the block | written whole to <jails>/H.conf: a comment, "H {", path the version's mount, host.hostname H, exec.start "/bin/sh /etc/rc", exec.stop "/bin/sh /etc/rc.shutdown jail", exec.clean, mount.devfs, devfs_ruleset 4, ip4 and ip6 inherit, "}" | tests/check_jail.c |
| N2 | jailconf's pieces: none; one; several layers; lines with blank ones; a last line with no newline | none: no line; each line a tab in, in the layers' order, blank lines dropped, every line ended | tests/check_jail.c |
| N3 | a block there before | replaced whole | tests/check_jail.c |
| N4 | a block that cannot be written | refused, "FILE: why" | tests/check_jail.c |
| N5 | the start's and the stop's steps | a child named jail: jail -f FILE -cm H; jail -f FILE -r H | tests/check_jail.c |
| N6 | jail(8) refusing | "jail: exited 1", its words in the log | tests/check_jail.c |
| N7 | read from the version's create or update snapshot | the snapshot's jailconf, not the live tree's: house.conf rewritten after the snapshot, its directory renamed | tests/check_house.c (create), tests/check_daemon.c (update) |
| N8 | var/db/shtetl in a child dataset | read through that dataset's snapshot, not the root's | tests/check_house.c |
| N9 | house.conf not in the snapshot; a link on the way | the start refused, "block: PATH: why" | tests/check_house.c; a link mapped to I13 |
| N10 | a create's end | the block written and the jail started after the place, the last steps; the house active | tests/check_house.c |
| N11 | a create whose jail does not start | "house H: jail: exited 1"; the version destroyed, the block it wrote removed, the house gone | tests/check_house.c |
| N12 | the actor's start | every house's active version's jail started; "house H starting STEP" meanwhile, then "house H active VERSION" | tests/check_house.c |
| N13 | the actor's start, one house's jail failing | said, "house H: jail: why", in H.log too; it active still; the others started | tests/check_house.c |
| N14 | a start finding the jail running already | -cm: it runs on, its jid the same, devfs mounted there once, nothing said | tests/box/build.sh (the fake jail runs nothing) |
| N15 | the daemon's start and stop | the houses started with their jails, the blocks in the daemon's directory for them; at its stop no jail stopped (ruled 2026-11-05, Q-J1) | tests/check_daemon.c; on the box, a real jail through the daemon's stop, tests/box/build.sh |
| N16 | a name of digits only | refused: "containers/123: invalid recipe name: digits only", create's "123: invalid name: digits only", a requires entry | tests/check_cascade.c, tests/check_daemon.c, tests/check_schema.c |
| N17 | the box: a real jail from the block | made, at the version's path, with the recipe's jailconf; devfs at path/dev; jexec H and pkg -j H reach it; jail -r takes the jail and devfs away | tests/box/build.sh |
| N18 | the fake keeping files (zfake_files) | a snapshot of a mounted filesystem shows its files, not a child's, at MOUNT/.zfs/snapshot/SNAP; a mounted filesystem a mountpoint set moves takes its files along; unmounted, its files are gone from its mountpoint until it is mounted again (m5-roll's swap); destroyed, gone for good | tests/check_house.c, through N7, N8, N10; the real ones held on the box by I12, I14 and Z20 |
| N19 | the stop of a jail not running, its start having failed or a hand having removed it | jls -j H asked first; nothing refused, the step ends well; the stop of one running, jail -r as N5 (m5-roll, which stops first) | tests/check_jail.c |

## Family V: a house's saves and pkg upgrades (m5-save-pkg)

Plan 7.1: while a version is active, its snapshots after the create
or update snapshot are its saves and pkg upgrades, linear. `shtetl
save H` snapshots the active version -r, `<date>-save`, kind save.
`shtetl pkg H` snapshots it the same way, kind pkg, and then upgrades
the container's own packages in its running jail, `pkg -j H upgrade -y
--` with them (the snapshot first, ruled 2026-12-27). Its own packages are those its house.conf lists
less those its foundation.conf lists (ruled 2026-11-05): the
foundation's are the foundation's pkg roll's, reaching the container
when it rolls; both files are read from the version's create or
update snapshot, through the dataset holding var/db/shtetl, as the
jail's block is. A container with none of its own runs no pkg, since
pkg upgrade with no names upgrades everything, and is not snapshotted,
nothing being about to change. Each
snapshot is told to the beam, which carries it to the lake. A house
and a foundation never share a name (ruled 2026-11-05): `shtetl
create H` refuses a foundation's name, `shtetl roll F` a house's, and
`shtetl pkg NAME` is the house's or the foundation's, whichever it
names.

Dimensions: the act {save, pkg}; the house {active, creating,
starting, upgrading, failed, not there}; its own packages {some, a
package both files list, none}; what fails {pkg, the snapshot, a
file not in the snapshot}; a name {a house's, a foundation's, both
asked, neither}; what is told {the beam, status, the sink, the
reply}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| V1 | shtetl save H, H active | the active version's every dataset snapshotted at once, `<date>-save`, kind save; the reply empty; the beam told | tests/check_house.c, tests/check_daemon.c |
| V2 | save or pkg of a house not active, or not there | "H: creating", "H: starting", "H: upgrading", "H: failed"; save "H: no such house"; nothing taken | tests/check_house.c, tests/check_daemon.c |
| V3 | save refused by ZFS | the snapshot's words in the reply; the house active | tests/check_house.c |
| V4 | shtetl pkg H, packages of its own, one also the foundation's | house.conf and foundation.conf read from the create or update snapshot; `env ASSUME_ALWAYS_YES=yes pkg -j H upgrade -y --` its own, not the foundation's; before it the snapshot, kind pkg; "house H upgrading STEP" meanwhile; the beam told | tests/check_house.c |
| V5 | shtetl pkg H, none of its own | no pkg run; no snapshot | tests/check_house.c |
| V6 | pkg failing; a file not in the snapshot | said once, "house H: pkg: exited 1", "house H: packages: why"; the house active; the snapshot there where pkg failed, none where the file did | tests/check_house.c |
| V7 | one namespace | create of a foundation's name "H: a foundation"; roll of a house's name "F: a house"; pkg NAME the house's where a house, the foundation's where a foundation, "NAME: no such house or foundation" where neither | tests/check_daemon.c |
| V8 | the daemon's verbs | shtetl save H, shtetl pkg H in the usage; the reply at once, pkg the daemon's | tests/check_daemon.c |
| V9 | a create's end | the beam told, so the new version reaches the lake without waiting for the next convergence | tests/check_house.c |
| V10 | the box: save and pkg of a real container | kinds save and pkg on its every dataset; the save beamed to the lake; pkg -j upgraded its own package in the running jail, its log saying so | tests/box/build.sh |
| V11 | shtetl pkg H, its snapshot refused by ZFS | "house H: snapshot: why"; pkg not run; the house active | tests/check_house.c |

## Family W: a container's roll (m5-roll)

Plan 7.2, 7.3, probes P5 and P6: `shtetl roll H` moves a container
onto the next version of its foundation that the run's copy holds,
the oldest newer than its active version's origin. The steps, in one
job: the jail stopped; the final save, kind save; the copy of the
foundation mounted, since zfs_rebase reads every side through a
mounted dataset's .zfs/snapshot; the replay, for each dataset of the
next foundation version's tree, parent first: a placeholder cloned,
canmount off; one the active version has, its saves replayed, the
oldest of them by zfs_rebase's clone form onto the foundation version,
the result placed (readonly and mountpoint inherited, canmount
noauto, mounted at its own path), each later one by the dataset form
with -u, -b the save before it and the pre-apply snapshot named for
it, -m always; one the active version lacks cloned as a create does.
The saves are the active version's snapshots, oldest first, the last
roll.depth of them (0 every one, a count, or an interval). The
container's own data is not cloned since m5-own-line (Y9); then what
its recipe gained since its version was made: the recipe resolved on
foundation.conf as the foundation version's snapshot holds it, a
command piece the old house.conf holds not run again, its own
packages installed; house.conf; the update snapshot -r, kind update,
taken last; the swap, the old version unmounted and given back its
own path, the new placed at /containers/H; the start, its block from
the update snapshot; the copy unmounted where no other house's roll
is on it; the beam told. A failure
or a conflict before the update snapshot aborts every open zfs_rebase
run on the new version, found by zfs_rebase:tag set on a dataset
itself, destroys the new version where it is not complete (a complete
one at its name is not the roll's: O28), unmounts the copy, starts the
old
version's jail again and stalls the house: shtetl:stall on its active
version, "STEP: why". A crash is no failure: the next start aborts
and destroys what is incomplete and finishes a swap left undone.

The new version is the house's in ZFS from before it exists (m5-owned,
PROPOSAL, the issue's): the replay step names it on the active
version's root, shtetl:making, before zfs_rebase is asked to make it,
and the swap or the undoing lets the name go. The root's clone form
makes the version, and its shtetl:house is set only when the result
is placed; until then the start finds it by the name alone, whatever
its own properties say.

Dimensions: the ask {a house active, not active, stalled, no newer
version, not a house}; the trees {a dataset both have, a placeholder,
one new in the foundation, one the foundation dropped, the
container's own}; the saves {one, several, more than roll.depth, an
interval}; the recipe {unchanged, a piece added, a package added};
how a step ends {well, a conflict, refused, failed, killed}; where it
ends {before the first run has made anything, in the root's clone
form, between its done and its placing, in a later step, before the
update snapshot, after it, in the swap}; the start after {an
incomplete version with an open run, one no house's but by the name,
the name of none, the name of a complete one, a swap undone, two
complete versions}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| W1 | shtetl roll H, a newer version on the run | jail -r; the final save; the copy mounted but its placeholders (a copy is noauto throughout, and a placeholder mounted hides the directories its children mount on: build run 13); per dataset the clone form then dataset forms, as above; house.conf; the update snapshot, of the new version alone (Y9); the swap; block and jail -cm from the new version; the copy unmounted; the beam told; "house H rolling STEP" meanwhile; active on the new version | tests/check_hroll.c |
| W2 | the new version | named for the foundation snapshot less its kind, then H; its snapshots the replayed saves' names but the last, then `<date>-update`, kind update; shtetl:house; canmount noauto, placeholders off | tests/check_hroll.c |
| W3 | roll.depth | 0: every snapshot of the active version; a count: the newest that many; an interval: those younger | tests/check_hroll.c |
| W4 | the trees differ | a dataset new in the foundation version cloned from it; one the active version took from the foundation and the version lacks: stalled "replay: D: not in F@V", nothing made | tests/check_hroll.c |
| W5 | what the recipe gained | a command piece the old house.conf holds not run again, a new one run, its own packages installed; house.conf the new shaken recipe | tests/check_hroll.c |
| W6 | foundation.conf | read from the foundation version's snapshot on the run's copy, not from the new tree the replay wrote | tests/check_hroll.c |
| W7 | a conflict in the replay | the open run aborted, zfs_rebase --abort by its dataset; the new version destroyed; the copy unmounted; the old version's jail started again; shtetl:stall "replay: exited 1"; said once to the sink; "house H stalled ..." | tests/check_hroll.c |
| W8 | a failure at another step (the final save, pkg, house.conf, the update snapshot) | as W7, its step's words; nothing to abort where no run is open | tests/check_hroll.c |
| W9 | refusals | "H: up to date" where the run holds no newer version; "H: creating", "H: starting", "H: upgrading", "H: rolling", "H: failed" | tests/check_hroll.c |
| W10 | a stalled house | active and its jail running; save and pkg as ever; shtetl roll H clears the stall and rolls | tests/check_hroll.c |
| W11 | the daemon stopped at each step before the update snapshot | at the next start: every open run on the incomplete version aborted, it destroyed, the old version placed and started; no stall; the marker let go (W20) | tests/check_hroll.c: a child's clone form (usr/local) and the root's dataset form, the root placed; the root's own clone form and the steps around it are W21 - W23 |
| W12 | after the update snapshot, the swap refused part way, as the daemon stopped there leaves it | the house failed, said once, refused a roll; at the next start the new version active: the old unmounted and given back its own path, the new placed and started | tests/check_hroll.c |
| W13 | two complete versions at the start, the old one placed at /containers/H where a crash cut the swap short | the newest active, placed and started; the others unmounted and given back their own paths (H14) | tests/check_hroll.c |
| W14 | the daemon | shtetl roll NAME: a house's roll where a house, a foundation's where a foundation (one namespace), the reply at once, or for an attended roll at its end (Q13) | tests/check_daemon.c |
| W15 | the fake rebaser (tests/rbfake.c) | logs each start; the clone form a read-only clone, mountpoint none; the dataset form its pre-apply snapshot; the record set while a run is open, gone at done; a run asked to stop or fail does, and one asked to stop before it makes anything stops there, as zfs_rebase reading its sides; --abort undoes it, the clone form's taking its result away | tests/check_hroll.c; the real one held on the box by P6 and m5-box |
| W16 | the box: a real container rolled | zfs_rebase on the daemon's PATH; s2app, with no package of its own, rolled by the real zfs_rebase onto box's next version (a pkg roll), beamed to the run's copy; what the container wrote and its command wrote carried over; the jail at its path; the saves but the last, then the update; no stall or record left; the copy unmounted; the old version pruned, the new on the lake; nothing in syslog | tests/box/build.sh (m5-roll) |
| W18 | the undo refused part way (an abort, the new version's destroy) | the house stalled first, whatever ZFS says to it (its refusal the log's, the stall kept in memory), the old version's jail started next, then the aborts and the destroy: a refusal said once, the house running and stalled, the marker kept (W20), the next start cleaning up (plan 7.2: the start on every way out) | tests/check_hroll.c |
| W17 | an open zfs_rebase run in applying2 at the undo or the start's clean (a crash, or a failure part way) | aborted twice, zfs_rebase(8)'s --abort stepping back to the conflicts gate first, then taking the rebase away with its holds; one --abort for any other phase | tests/check_hroll.c |
| W19 | what zfs_rebase prints as a run ends (Q-A1) | -qq at every start, the clone form's and the dataset form's, beside -m, so that the tool's advice on what to run next is left out of the log and of the person's terminal; none on the picker's -c, which zfs_rebase refuses it on and which reads the level the start latched in the run's record | tests/check_hroll.c W1's and Q14's logs; tests/box/build.sh (m5-box): the pane of E10's attended roll, none of zfs_rebase's lines in it, and the house log, its words at the picker and none of the advice in them (amended by t-said) |
| W20 | the marker (m5-owned, PROPOSAL, the issue's) | the replay step, once the new version is named and before anything of it is made, sets shtetl:making on the active version's root, there itself, the new version's root its value; the root's children inherit it and nothing reads it there: the start reads it on each version's root as the root itself holds it, as zfs_rebase reads its record; the swap lets it go, on the old version as it is given back its own path; an undo lets it go once the new version is destroyed, and keeps it where the destroy is refused (W18) | tests/check_hroll.c |
| W21 | the daemon stopped with the root's clone form run open: an attended roll waiting at the root's conflicts gate, where etc's conflicts are, its picker on the person's terminal | the new version's root a clone with the run's record on it and no shtetl:house; at the next start it is the house's, the marker naming it: its run aborted, which takes the clone away, and nothing left of it; the marker let go; the old version placed and started, no stall, nothing said; the next roll onto the same foundation version runs, its name free. Before m5-owned the start passed the clone by, its run was never aborted, and the next roll's --result was taken | tests/check_hroll.c; tests/box/build.sh (m5-box), under the real zfs_rebase: the next roll the queue's, from no terminal, stalled on the same conflict |
| W22 | the daemon stopped between the root's clone form's done and its placing | the clone read-only, mountpoint none, no record, no shtetl:house: destroyed at the next start, nothing aborted, the marker let go | tests/check_hroll.c; the box deferred (m5-box): nothing outside the daemon stops it in that window; it needs a fault point |
| W23 | the daemon stopped in the replay before its first run has made anything, zfs_rebase still reading its sides | the marker names no dataset at the next start: let go, nothing aborted or destroyed, the old version started | tests/check_hroll.c (the fake's run stopped before its clone, W15) |
| W24 | the marker naming a complete version at the start: the update snapshot taken, the swap cut short before it let the marker go | the version not destroyed: the newest, active, the swap finished (W12, W13); the marker let go | tests/check_hroll.c, W12's |

## Family Q: the queue, freeze, the attended roll (m5-queue)

Plan 7.2, 7.4, ruled 2026-10-19: a house rolls as soon as a version of
its foundation arrives on the run, and through every one that arrives,
in order, each only when the house is idle and not stalled. What waits
is read from ZFS, not kept: the arrived versions of the run's copy
(the copy's top snapshot holds shtetl:kind, which the beam sets last)
newer than the active version's origin whose shtetl:branch the house's
ver allows, the oldest first; so the queue outlives any restart, and a
roll a crash cut short runs again. The daemon asks every house to take
the next when a convergence of the beam is over, after its prune, and
a house when it is idle again, at the end of an act. Such a roll is
automatic: never attended, a conflict stalls it, and a refusal before
it begins stalls the house too, said once, so that it is not asked
again at every convergence; nothing waiting is nothing said.

`shtetl freeze H` sets shtetl:stall "frozen" on the active version
(plan 7.2's PROPOSAL, under the ruling that freeze pins a house): a
stall the person set, which `shtetl roll H` lifts as it lifts any.

`shtetl roll H` from a terminal is attended (ruled 2026-10-19): the
command sends its standard input, output and error with its request
(SCM_RIGHTS), and the daemon answers when the roll ends, not at once.
At a conflict in the replay, `zfs_rebase -c -m -i IDENT` runs on those
descriptors, the built-in picker in the person's terminal, the house
down meanwhile; its exit 0 and the roll goes on, anything else and the
roll is undone and stalled as an automatic one is. The command's
SIGINT, SIGTERM and SIGHUP end the picker, not the roll: it half-closes
its socket, the daemon kills the picker, the roll is undone and
stalled, and the command, still connected, prints the stall, puts its
terminal's modes back and exits 1. Without a terminal the command
sends none, and the roll is the automatic kind with the reply at once.

Dimensions: the trigger {a convergence's end, an act's end, the
daemon's start, shtetl roll H}; the house {idle, creating, starting,
upgrading, rolling, stalled, frozen}; what waits {nothing, one, several,
one not arrived, one its ver refuses, one with no shtetl:branch}; the
roll {automatic, attended, unattended by hand}; the conflict's answer
{the picker ends 0, ends 1, killed by the command's signal, the
command gone}; the command {a terminal, none}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| Q1 | a convergence over, a house idle and not stalled, a newer version arrived on the run | after the prune, the house rolls onto it, "house H rolling STEP"; active on it after; no line in syslog | tests/check_hroll.c (the ask, as the daemon asks); the daemon's asking at a convergence's end and an act's: box (Q19) |
| Q2 | what waits | the copy's versions newer than the active origin, arrived, the oldest first; one whose top snapshot has no shtetl:kind yet (arriving) is not taken | tests/check_hroll.c |
| Q3 | the house's ver | a version whose shtetl:branch the ver refuses is passed over, the next allowed taken; all refused, or none with a shtetl:branch, and nothing waits; a ver changed in zconfig counts at the next ask | tests/check_hroll.c |
| Q4 | several versions waiting | rolled through one at a time, in order: each roll's end asks again, and the next convergence too | tests/check_hroll.c |
| Q5 | the house busy at the ask (creating, starting, upgrading, rolling) | not taken then; taken at its act's end | tests/check_hroll.c |
| Q6 | stalled or frozen | never taken automatically, at a convergence or an act's end | tests/check_hroll.c |
| Q7 | an automatic roll's conflict or failure | as W7, W8: undone, stalled, said once; nothing waits on a person | tests/check_hroll.c |
| Q8 | an automatic roll refused before it begins (a recipe zconfig cannot resolve) | the house stalled with the refusal, "next: why", said once; not asked again until rolled by hand | tests/check_hroll.c |
| Q9 | nothing waits | nothing done, nothing said, at every ask | tests/check_hroll.c |
| Q10 | the daemon stopped mid-roll, started again | the incomplete version cleaned (W11), the old version started, then the roll asked again and run | tests/check_hroll.c |
| Q11 | shtetl freeze H | shtetl:stall "frozen" on the active version, "house H stalled frozen"; kept over a restart; never taken automatically; shtetl roll H lifts it and rolls | tests/check_hroll.c, tests/check_daemon.c; tests/box/build.sh (m5-box): held through an arrival |
| Q12 | shtetl freeze: refusals | the usage; "NAME: no such house" for a foundation's or no name; "H: rolling" and the other busy states; a house frozen or stalled already, frozen again, its stall replaced | tests/check_daemon.c, tests/check_hroll.c |
| Q13 | shtetl roll H from a terminal | the command sends its three descriptors with the request; the reply when the roll ends: nothing and 0 rolled, "H: stalled STEP: why" and 1 stalled, a refusal at once as before | tests/check_daemon.c |
| Q14 | an attended roll's conflict | zfs_rebase -c -m -i IDENT run on the person's descriptors, its TERM their terminal's type (the fake picker refuses with none, as zfs_rebase-picker does), the step "picker"; exit 0, the roll goes on and ends active; nonzero, undone and stalled, the stall the last line zfs_rebase wrote on its standard error (amended by t-said) | tests/check_hroll.c |
| Q15 | the command's SIGINT, SIGTERM or SIGHUP during an attended roll | its socket half-closed; the daemon kills the picker if it runs, and no later conflict of that roll waits; the roll undone and stalled; the command prints the stall and exits 1; its terminal's modes put back | tests/check_daemon.c (the command waits on through its signal and is told the stall), tests/check_hroll.c (a hang-up ends the picker, or a later conflict fails); the half-close reaching a picker under way in the daemon: box (Q19) |
| Q16 | the command gone during an attended roll | as Q15; the reply dropped | tests/check_daemon.c (the daemon carries on, the roll ends stalled); its hang-up reaching a picker: box (Q19) |
| Q17 | shtetl roll with no terminal, or of a foundation | no descriptors sent, or those sent closed at once: the reply at once, a conflict stalls (W14, F16) | tests/check_daemon.c |
| Q18 | shtetl:branch (F21) carried to the run's copy | the beam makes a version's shtetl:* the owner's, shtetl:branch among them (B family) | tests/check_hroll.c reads it from the copy; box: m5-box |
| Q20 | a roll asked while another house is on the same copy: rolling from it, or starting with a crash's clean-up (each hold a zfs_rebase run releases unmounts the held snapshot's .zfs view by force under every other reader: build run 15's s2app, "exited 3") | by hand, refused, "H: G is rolling on F" or "H: G is starting"; by an ask, not begun and nothing said; the other's end asks every house, and it rolls | tests/check_hroll.c |
| Q19 | the box: a version arriving rolls a real container by itself; an attended roll's picker | box pkg-rolled again, s2app rolled onto it by itself, a clone of the run's copy at it, what it wrote carried over, syslog quiet; the picker in a person's terminal, its answer and its signals, by hand | tests/box/build.sh (m5-queue); by hand |

## Family E: the replay's conflicts and derivations (m5-derivations)

Plan 7.2 step 3 (plan 18, Q-D1, for now): a replay step stopped
at its conflicts (zfs_rebase's 1) has its resolution read where
zfs_rebase(8) keeps it, /var/db/zfs_rebase/<the dataset carrying the
record>/resolution: the result in the clone form, onto in the dataset
form, a dataset of the new version either way. The reader holds the
document to what the tool writes and reads (zfs_rebase_tool
src/manifest.c, zr_resolution_parse) and refuses what it refuses, in
its words. A conflict line whose path, read against that dataset's
tree, is a derived path of the roll's recipe is answered keep where it
is unanswered, and its derivation is owed; the document is written
back. Complete, the run is taken on to done, zfs_rebase -c IDENT;
else an attended roll opens the picker as Q14, and an unattended one
stalls as W7. Once every dataset is replayed, each distinct command of the derivations owed runs once, in a
chroot of the new version's tree, devfs mounted on its dev as for the
recipe's commands, before what the recipe gained: every dataset is
mounted there and every answer carried out, so a source in another
dataset and a source answered from need nothing of their own. What is
owed is the roll's, in memory: a crash is no failure (W11), the next
start destroys the incomplete version and the roll runs again, gates
and all. The roll's recipe is resolved before the replay, its gates
needing its derivations.

Dimensions: the document {as the tool writes it, a last line with no
newline, blank lines and comments, each refusal of the tool's, not
there}; the conflicts {only derived paths, derived and others, a
derived path answered already, in a dataset of its own, two derived
paths of one command, one derived path in two steps}; the source {in
the same dataset, in another, answered from}; the roll {unattended,
attended}; the command {succeeds, fails}; the start after {a crash
after a gate}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| E1 | a resolution as zfs_rebase writes it | the version line #rebase-resolution 5; #base, #from, #onto a name and a guid, #mode, #names, #unanswered, in that order, a line each; the tree from "/" to its "..", a directory opened by its trailing slash and closed by "..", indentation not read; each conflict and drift line its decoded path below the root, its kind and its choice; a directory line with a choice a line and a scope; the escapes (a backslash, three octal digits) decoded; blank lines anywhere, comments in the tree and after it; a last line with no newline | tests/check_resolution.c |
| E2 | the tool's refusals | "PATH: line N: why" in the tool's words, N its line: the version line missing, another's or another version; a header line missing, out of order, or its value refused (a name and a guid, a decimal guid of at most 20 digits within 64 bits, strict or permissive-merge, a count); no root line; a name line with no name, a bad escape, a "/", a NUL, "." or "..", no choice without a trailing slash, a word not conflict or drift, an action's word, no group number or 0, no choice, a word no choice, too many fields; the end inside the tree; anything after it; a name twice; #names or #unanswered not what the lines say | tests/check_resolution.c |
| E3 | answered and written back | keep over a "-", #unanswered recounted, every other byte as it was read, a last line with no newline among them; written in place, no temp file: a crash aborts the run, which takes its directory away (W11) | tests/check_resolution.c |
| E4 | the file not there, or unreadable | "PATH: why", the system's | tests/check_resolution.c |
| E5 | a step's conflicts all on derived paths, unattended | answered keep, the document written, zfs_rebase -c IDENT, done; after the replay, before the recipe's packages and commands: devfs on the new version's dev, chroot of its tree, /bin/sh -e -c the command, devfs off; the derived file in the new version what the command makes of the source the replay left; active, nothing said | tests/check_hroll.c |
| E6 | derived and other conflicts, unattended | the derived lines answered, the others not: stalled "replay: exited 1", said once, undone as W7; no derivation run | tests/check_hroll.c |
| E7 | derived and other conflicts, attended | the derived lines answered keep before the picker opens, so the person sees them answered; the picker as Q14; the derivations after the replay, once the person has answered | tests/check_hroll.c |
| E8 | a derivation's command fails | the roll's failure, stalled "derivations: PATH: exited 1", PATH the first derived path owed of those the command makes, in the recipe's order, said once; undone as W8, the new version's devfs released by its unmount (H20) | tests/check_hroll.c |
| E9 | a derived path in a dataset of its own (var/db/services.db, var a dataset), its source in the root's | the conflict line read against var's tree (/db/services.db in var's resolution); the command run where every dataset is mounted, so it reads the root's source and writes var's file | tests/check_hroll.c |
| E10 | a source answered from, by the person | carried out at done, before the derivation runs, which reads it as from placed it | tests/check_hroll.c (the order: the derivation after the picker's done); the content: tests/box/build.sh (m5-box), master.passwd answered from in the picker, pwd.db as it says; the fake rebaser making none |
| E11 | each distinct command once | two derived paths of one command, and one derived path conflicting in two steps (the clone form's and a dataset form's): one chroot | tests/check_hroll.c |
| E12 | a derived path answered already (by -m's merge, keep) | left as it is; its derivation owed all the same | tests/check_hroll.c |
| E13 | a resolution the reader refuses | the replay's failure, said once, stalled "replay: PATH: line N: why", naming the file and the fault; undone as every stall is (plan 7.2): only zfs_rebase writes what shtetl reads, the picker being the tool's own, so no person's answer is lost; zfs_rebase not taken on | tests/check_hroll.c |
| E14 | a crash after a gate, before the derivations | nothing to read again: the incomplete version aborted and destroyed at the next start, the roll run again from its start | W11, Q10 (what is owed is in memory, the roll's) |
| E15 | the fake rebaser's gate (tests/rbfake.c) | stopping at its conflicts, the resolution written where zfs_rebase keeps it, the test's or one conflict over /etc/motd; -c takes it on to done only with no name unanswered, else exit 1; the picker shows the document on the person's terminal, and a choice read answers every name left with it; done and --abort take the document away | tests/check_hroll.c |
| E16 | the box: a real conflict on etc/pwd.db replayed by the real zfs_rebase | the reader reads what the installed tool writes; pwd_mkdb run in the new version's chroot; pwd.db what pwd_mkdb makes of the merged master.passwd | tests/box/build.sh (m5-box) |

## Family O: a restore (m5-restore), a revert (m5-revert)

Plan 8.1: a restore is a beam the other way, by hand: `shtetl restore
H VERSION`, VERSION a version of H the lake keeps, named as status and
beam.log name a version, its dataset below <lake>/containers; H's by
its shtetl:house. The beam (sh_beam_restore) brings the lake's copy's
tree to <run>/containers by its own rule, found by guid in the run, in
the convergence that takes it; the top born shtetl:house H, nothing
else of the lake's copied, so the version is not complete on the run:
a version not complete is its roll's or its restore's, and the beam,
the prune and the queue leave it alone. Told, before the prune, the
house's job: its placeholders canmount=off, as the active version's
datasets of the same place are; the jail stopped; the final save on
the active version; the house frozen on the restored version,
shtetl:stall "frozen" (m5-revert); its update snapshot, -r, the switch
(PROPOSAL, the issue's): complete and the newest by createtxg; the
swap; the start. A failure before the update snapshot destroys the
restored version and starts the old one again, its stall as it was;
after it, the next start finishes the swap, as a roll's does.

The restored version is the house's in ZFS from before the beam is
asked (m5-owned, PROPOSAL, the issue's): the house names it on its
active version's root, shtetl:making, as a roll names its new version
(W20), and the swap or the undoing lets the name go. The top's
shtetl:house, which the receive sets, may not land on a stream cut on
the box (Z19's box note); the start finds the version by the name
alone, whatever its own properties say.

So that it can: a house version is ordered by the createtxg of its
newest create or update snapshot in its space (O7, PROPOSAL), not by
its origin's; the run's copy of a foundation keeps every version a
filesystem in either space is a clone of, and every later one (O8,
ruled 2026-11-29, Q-R2), so every version the lake keeps has its
foundation version on the run.

A restore is a revert (plan 18, Q-R1, ruled 2026-11-29; m5-revert).
A house's versions are a line, each on a later foundation version
than the one before it, and its active version, the newest complete
one on the run (O7), is the line's end; a restore makes an older
version the end. What lies beyond the end goes, in both spaces, by a
rule of the prune's, read from ZFS alone at the end of every
convergence (PROPOSAL, the implementer's: so a crash or a refusal part
way needs nothing kept beside ZFS): every version of the house on a
later foundation version than the active one's, found by the
createtxg of the run's copy's snapshot of its origin's guid, pruned as
the prune takes any version, destroyed, the latest first; on the run
first, complete versions only, then on the lake, complete or not, once
the run holds no version of its name, so the beam has nothing to send
back. Since m5-own-line (plan 18, Q-R4) the line runs at the start of
each convergence, a version holds none of the house's own data, and
nothing is promoted: the own data goes back along its one line of
snapshots, trimmed by the start on the run and by the line on the lake
(family Y). What the newer version gained goes with it (the author:
"yes the www-U snapshot should burn too, leaving it at www-T"). The restore freezes the house. The
queue reads the run alone again, the oldest foundation version newer
than the active version's origin, so a roll after the revert is a
fresh build onto the next foundation version from the restored
version's saves, its name free; m5-restore's rule in its place, a
foundation version newer than every one the house had a version on in
either space, which read the lake, is gone (O14).

Dimensions: the version {kept by the lake alone, the run's too (the
previous, the active), not there, another house's}; its datasets
{from the foundation, a placeholder, the house's own with every
snapshot held on the run (the newer version's, promoted), one whose
history the run holds none of}; its foundation version {on the run's
copy, pruned from it before O8}; the house {active, stalled or
frozen, busy}; a cut {in a stream, its top holding shtetl:house or
not, after the transfer, at each step of the job, after the update
snapshot}; after {the next convergence, the prune, the start, the
queue, a new foundation version}. The revert: the versions beyond the
end {the old active, one between it and the restored one, none; one
not complete, a roll's under way}; their own data {a clone of the
restored version's, the restored version's a clone of theirs}; the
space {the run, the lake, a copy there not complete}; a refusal {on
the run, on the lake}; a cut {after the switch, between the spaces};
the stall before {none, a roll's, a freeze}; a roll after {by the
queue, by hand before the convergence's prune, by hand after it}; the
active {a clone of a foundation version the run holds, of none}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| O1 | a restore of a version the lake keeps and the run does not, its foundation version on the run's copy | streams by the beam's rule, a parent first: a dataset from the foundation a clone stream onto the run's copy's snapshot of its origin's guid, then its later snapshots oldest first; the house's own data none since m5-own-line, a version holding none (Y17); one whose history the run holds none of, a full stream; each canmount=noauto; the top shtetl:house H from its birth, no shtetl:kind copied; the asker told once, before the convergence's prune | tests/check_beam.c |
| O2 | a restore of a version the run holds still, the previous | nothing sent, the asker told: one path; the house frozen on it (O26); the old active kept, unmounted, until the convergence's prune takes it as beyond the line's end (O21); the active one refused (O10) | tests/check_beam.c, tests/check_hroll.c |
| O3 | a restore whose stream fails, or whose top the lake holds no more | the asker told the failure, once; the beam destroys nothing; the house destroys what is there of the version, never stopped, and says it once, "house H: restore: why"; the marker let go (O18) | tests/check_beam.c, tests/check_hroll.c |
| O4 | a house version on the run not complete (a restore's, a roll's under way) | the beam leaves it alone: nothing sent, its copy's properties as they were; complete, converged as any | tests/check_beam.c |
| O5 | the convergence after a restore | the update snapshot sent to the lake's copy, the copy's shtetl:* made the restored version's, its old kinds let go; arrived at the update snapshot | tests/check_beam.c |
| O6 | the prune after a restore | the restored version kept; every version of the house on a later foundation version pruned, on the run and on the lake, whatever the keeps (O21, O23); those on older ones as run.keep and lake.keep count them | tests/check_prune.c |
| O7 | the order of a house's versions | by the createtxg of its newest create or update snapshot in its space: the start's active, the prune's count and the end of the house's line (O21); a restored version's update snapshot makes it the newest; names that sort the other way change nothing | tests/check_prune.c, tests/check_hroll.c |
| O8 | the run's copy of a foundation: a version a copy on the lake is a clone of, no clone of it on the run | kept, and every later one; older ones pruned; the copy destroyed whole only where nothing in either space is a clone of it | tests/check_prune.c |
| O9 | the house told its version is on the run | the placeholders canmount=off as the active's; the jail stopped; the final save on the active; shtetl:stall "frozen" on the restored version (O26); the update snapshot -r, kind update; the swap: the old active unmounted and its mountpoint inherited, the restored one at /containers/H, mounted, placeholders not; the jail's block from the restored version's update snapshot; jail -cm; the beam told; "house H stalled frozen"; the old version kept, unmounted, until the convergence's prune (O21) | tests/check_hroll.c |
| O10 | refusals | the version not on the lake: ZFS's words; another house's: "VERSION: not H's"; the house's active version: "VERSION: active", since an undoing would start its jail and then unmount it; a house creating, starting, rolling, restoring, upgrading or failed: "H: STATE"; not a house: "H: no such house"; a VERSION that is not one dataset's name, "15.1-releng-T-web/var" among them, whose inherited shtetl:house would pass for the house's: "VERSION: invalid name: why", before anything is read | tests/check_hroll.c, tests/check_daemon.c |
| O11 | a stalled or frozen house | not refused; frozen after it, whatever its stall was (PROPOSAL, m5-revert): a roll's stall was of a roll from the version the revert leaves, a freeze is the same freeze, and either way the house waits for shtetl roll H; a restore failing before the update snapshot leaves the old version's stall as it was | tests/check_hroll.c |
| O12 | a crash in the transfer, or after it and before the update snapshot | at the next start the restored version, not complete, destroyed, a receive to resume on it taken away first; the old active started; nothing said | tests/check_hroll.c, where the fake sets a stream's properties before it cuts it; the box's half: tests/box/build.sh (m5-box), the restore's first stream cut by the daemon's stop: the cut top kept -o shtetl:house, set locally, and the start took it away. And the abort's need: the fake destroys a filesystem a receive to resume stands on |
| O13 | a step failing before the update snapshot | the restored version destroyed, the house started again on the old active, not stalled; said once, "house H: STEP: why"; the marker let go (O18) | tests/check_hroll.c |
| O14 | the queue after a restore | read from the run alone, as before m5-restore: the oldest arrived foundation version newer than the active version's origin that its ver allows; frozen, nothing taken at a convergence's end or an act's (O26). m5-restore's rule, newer than every foundation version a version of the house in either space was a clone of (had(), which read the lake), gone (plan 18, Q-R1) | tests/check_hroll.c |
| O15 | the command | shtetl restore CONTAINER VERSION, its usage otherwise; the reply at once, empty; "house H restoring STEP" in status | tests/check_daemon.c, tests/check_hroll.c |
| O16 | the box: a container rolled twice, its first version pruned on the run, restored from the lake | its foundation version on the run's copy; the version received as clones, (until m5-own-line) its www a clone of the newer one's; the jail started on it; the next convergence's arrival and prune | tests/box/build.sh (m5-box); its www a clone of the newer one's is not read: the prune follows at the restore's own convergence |
| O17 | a restore of a version whose foundation version the run's copy lost before O8 | the beam's rule sends it whole, a version that is a clone of none, which the queue never rolls ("a hand's", roll_next) | deferred: O8 makes the state unreachable from now on; a run pruned before it is the box's, made anew for m5-box |
| O18 | the restore's marker (m5-owned, PROPOSAL, the issue's) | once the ask is taken and before the beam is asked, shtetl:making on the active version's root, there itself, the run's root of VERSION its value, as a roll's (W20); let go at the swap, or at the undoing once what there is of the version is destroyed or, complete, unmounted; kept where that is refused | tests/check_hroll.c |
| O19 | a restore's stream cut and the daemon stopped, the partial top holding no shtetl:house, as a cut whole receive may leave it on the box (Z19) | at the next start the version the marker names is the house's, whatever its own properties say: its receive to resume taken away, which takes the partial top with it; the marker let go; the old active started; nothing said; the name free for a retry | tests/check_hroll.c, the fake's stream cut with no properties; the box's half: tests/box/build.sh (m5-box) |
| O20 | the marker naming a complete version at the start: a version the run held, its restore cut before the update snapshot; the restored one after its update snapshot, the swap cut short | not destroyed: the one the run held kept, unmounted, a previous version; the restored one active, the swap finished (O13); the marker let go either way | tests/check_hroll.c |
| O21 | the line on the run: the restored version active, complete versions of the house on later foundation versions there (the old active, one between them) | at the start of the next convergence (Y19; at its prune until m5-own-line) each pruned, the latest first, whatever run.keep: destroyed, children first, nothing promoted (Y21), "# prune NAME"; versions on older foundation versions kept as run.keep counts them; a version not complete, a roll's under way onto a later foundation version, neither judged nor pruned | tests/check_prune.c |
| O22 | the restored version's own data a clone of the newer version's: a lake-only restore, the newer one's www promoted when the restored one was pruned from the run (O1) | retired by m5-own-line: a version holds none of the house's own data, which goes back along its own line (Y13, Y17, Y19) | retired |
| O23 | the line on the lake | each copy of the house on a later foundation version than the run's active one, complete or not (a version the beam had not finished sending), pruned the latest first once the run holds no version of its name; copies on older foundation versions as lake.keep counts them | tests/check_prune.c |
| O24 | a refusal part way: a destroy on the run; one on the lake | said, as any refusal of the prune's (P20), the house's line stopped there in that space; a run version refused keeps its lake copy, which the beam then has nothing to send back to; the next prune takes it up from what ZFS shows | tests/check_prune.c |
| O25 | a crash part way: the daemon stopped after the switch and before the convergence's prune; or between the run's destroys and the lake's | nothing kept beside ZFS is needed: the next start keeps the restored version active by its update snapshot, frozen, the newer versions complete, put back unmounted at their own paths; the first convergence's prune takes them in both spaces, as from any state the line leaves. The marker (O18) was let go at the swap and plays no part | tests/check_hroll.c (the start, then the prune), tests/check_prune.c (a prune from a state half done) |
| O26 | the freeze (plan 18, Q-R1) | shtetl:stall "frozen" set on the restored version before its update snapshot, so the switch carries it: "house H stalled frozen" after it and after a restart; never taken by the queue; shtetl roll H lifts it as any stall | tests/check_hroll.c |
| O27 | shtetl roll H after the revert, the prune done | the freeze lifted; a fresh build onto the oldest foundation version newer than the restored version's origin, the one the destroyed version was on, which the run's copy kept as a later one (O8), from the restored version's saves: the clone form --from the restored version's oldest save, --result the destroyed version's name, free on the run and the lake | tests/check_hroll.c |
| O28 | shtetl roll H after the switch and before the convergence's prune: the newer version still at the roll's name | zfs_rebase refuses the result, its name taken; the undo destroys the new version only where it is not complete, so a complete one at its name, never the roll's, is left whole for the prune; the house stalled, its jail started again; rolled again after the prune, a fresh build (O27) (PROPOSAL) | tests/check_hroll.c |
| O29 | the active version standing nowhere: a clone of no foundation version the run's copy holds (O17's) | no line: nothing judged beyond it, nothing destroyed for it; the keeps as ever | tests/check_prune.c |
| O30 | the box: a container made on a foundation version T and rolled twice, onto U and V, the run keeping 2, so T is the lake's alone; T restored, then rolled | on real ZFS: T active, frozen; at the start of the next convergence U and V destroyed on the run and then on the lake, beam.log a "# prune" line each; T's own data rolled back on the run to T's last snapshot by the start, its lake copy trimmed by the line (Y24); the lake's T given T's update snapshot; shtetl roll: a fresh build onto U from T's saves, its name free, beamed to the lake as a new copy; U and V's foundation versions kept on the run's copy throughout | tests/box/build.sh (m5-box); until m5-own-line the convergence's stream of the restored www was refused, EINVAL (Q-R4, ruled 2026-12-22) |
| O31 | a refusal on the lake after the run's destroy, then shtetl roll H by hand before the next prune | the roll's version takes the name the lake's old copy still holds, on the same foundation version, so the line no longer reaches that copy and the beam's stream to it fails for good: Q-B1's stall, a copy newer than what it shares with its owner, the person's to clear | not built, ruled 2026-11-29 (plan 18, Q-R3): left to the person, as Q-B1's stalls are; it needs a refusal on the lake, a person's doing (a hold or a clone of theirs), and a roll by hand in the one window |

## Family Y: a house's own data (m5-own-line)

Plan 4, 7.1, 7.3, 8.1 and 8.2, as ruled on 2026-12-22 (plan 18,
Q-R4). A house's own data is the datasets that its recipe gives and
its foundation does not have. They live below <run>/data/<house>,
outside every version, and each keeps one line of snapshots for the
life of the house. Every snapshot of the active version takes them in
the same lzc_snapshot, and each such snapshot carries shtetl:on, the
guid of the active version's origin. A revert rolls them back along
that line. The start trims the run's datasets, and the house's line,
which runs at the start of each convergence, trims the lake's copies.
The jail sees the own data through nullfs views that its block names.

Dimensions: the house {with own data, with none, with an own dataset
below a path its foundation lacks}; the act {a create, a save, a pkg
upgrade, a roll, a restore, a start}; the line {nothing past it,
snapshots past it on the run, on the lake, in both}; a snapshot's tag
{a later foundation version, the active one's, an older one, a guid
the run's copy does not hold, missing}; a crash {between the trim's
destroys and its rollback}; a refusal {a destroy, the rollback, a
mount}; a link {in the jail's root, on the way to a view's
directory}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| Y1 | the daemon's start, lake and run found | <run>/data is made with mountpoint=/data and canmount=off, and <lake>/data with mountpoint=none and readonly=on, where missing (S13) | tests/check_spaces.c |
| Y2 | a create of a house whose recipe gives www and usr/local, usr/local its foundation's | data/H is made first, canmount=off and shtetl:house H; data/H/www is made with the recipe's properties and canmount=noauto, and mounted on the host; usr/local stays in the version, and nothing of www is made there | tests/check_house.c; on the box, s2app's www: tests/box/build.sh (m5-box) |
| Y3 | a create of a house whose recipe gives no dataset of its own | data/H is made all the same, an empty placeholder, so that every house has its place and every snapshot of it takes the same trees | tests/check_house.c |
| Y4 | an own dataset below a path the foundation does not have, var/db/x | data/H/var and data/H/var/db are made as placeholders, canmount=off, and data/H/var/db/x is the own dataset | tests/check_house.c |
| Y5 | the create's commands | they see each own dataset read-write at its path: after devfs, mount -t nullfs from the dataset's mountpoint to HEAD/PATH, its directory made first beneath the head and never through a link; unmounted before devfs; no chroot and no views where nothing runs | tests/check_house.c |
| Y6 | the create snapshot | one lzc_snapshot over the version's tree and data/H's tree, kind create, each snapshot carrying shtetl:on, the guid of the version's origin | tests/check_house.c |
| Y7 | a create that fails, or one cut short and found at the start with no complete version | data/H is destroyed with the version | tests/check_house.c |
| Y8 | a save and a pkg upgrade | one lzc_snapshot over the active version's tree and data/H's tree, kind save or pkg, shtetl:on the active version's origin's guid | tests/check_house.c |
| Y9 | a roll | the final save takes data/H with the active version; the update snapshot takes the new version alone; nothing of the own data is cloned (step 6 is gone); the gained commands and the derivations see each own dataset read-only through a view in the new version's tree | tests/check_hroll.c |
| Y10 | a gained command that writes into the own data | the read-only view refuses the write, the command fails, and the roll stalls as any failure does | tests/box/build.sh (m5-box); the fake chroot runs no real command |
| Y11 | the start's block | each own dataset mounted on the host where it is not; its directory made in the active version's tree beneath the root, never through a link; a line `mount += "SRC ROOT/PATH nullfs rw 0 0";` for each, after the jailconf's lines, in path order; none for a house with no own data | tests/check_jail.c, tests/check_house.c |
| Y12 | a link in the jail's root on the way to a view's directory | the start refuses, "PATH: a link", and the jail is not started | tests/check_house.c |
| Y13 | the start's trim: snapshots of data/H's tree whose shtetl:on names a foundation version later than the active version's origin, by the createtxg of the run's copy's snapshot of that guid | shtetl:trim set on each such dataset to the guid of its newest snapshot on the line; the later ones destroyed, newest first; the dataset rolled back to that snapshot; shtetl:trim let go; then the block and jail -cm | tests/check_hroll.c |
| Y14 | the trim with nothing past the line: tags of the active version's foundation version or older ones, of a guid the run's copy does not hold, or none | nothing destroyed and nothing rolled back, so a jail that runs on through a restart of the daemon keeps what it wrote | tests/check_hroll.c |
| Y15 | a crash between the trim's destroys and its rollback | the next start finds shtetl:trim, destroys what is still newer than the snapshot it names, rolls back to it, and lets it go | tests/check_hroll.c |
| Y16 | a refusal in the trim | the start fails and says so once, "house H: trim: why", as any start's refusal does (Q-H1); the next start trims again | tests/check_hroll.c |
| Y17 | a restore | the final save takes data/H with the old active version; the update snapshot takes the restored version alone; the start trims data/H back to the restored version's last snapshot; no own data comes back from the lake, since a version holds none | tests/check_hroll.c |
| Y18 | the beam's fourth root | run/data converges to lake/data: data/H's tree by a full stream first and incrementals after, a parent first; sent once its top holds a create snapshot, as a version is; the copies' shtetl:* made their owners', on the snapshots too (shtetl:on, shtetl:kind) | tests/check_beam.c |
| Y19 | the house's line at the start of each convergence | it runs before the first look: on the lake, each dataset of a copy below lake/data trimmed back to the newest snapshot its owner on the run still holds (as built; plan 8.2), the newer ones destroyed, newest first, the copy rolled back to it under shtetl:trim, tagged or not, since the beam copies a snapshot's tag in a later look; a snapshot the owner still holds kept, tagged or not; then the versions past the line as O21 and O23 | tests/check_beam.c, tests/check_prune.c |
| Y20 | the convergence after a revert | the run's next save of data/H goes as an incremental from the restored version's last snapshot onto the trimmed copy, and nothing fails | tests/check_beam.c |
| Y21 | the prune's keeps | they take nothing of data/H in either space, and they promote nothing, since no filesystem is a clone of a house version's snapshot | tests/check_prune.c |
| Y22 | a refusal in the line's trim on the lake, a destroy or the rollback after one | said as the prune's refusals are, "beam: prune: why"; the trim stops there until the next convergence, whose line finds the marker on the copy and rolls back to the snapshot it names, though nothing newer is left (Q-L1) | tests/check_prune.c, tests/check_beam.c |
| Y23 | a version's tree unmounted (the swap, an undoing, a cut create) | every nullfs and devfs mount below its mountpoint released first, the deepest first, so that a failure part way through the commands' views leaves nothing that ZFS will not unmount | box only: tests/box/build.sh (m5-box); the fake mounts nothing |
| Y24 | the box: s2app reverted (O30) | its www rolled back along its one line on the run; the lake's copy trimmed at the next convergence's start; that convergence clean | tests/box/build.sh (m5-box) |
| Y25 | a recipe that gives srv/x before srv (ruled 2026-12-23) | made in path order: srv with its properties, then srv/x below it; no placeholder in its place | tests/check_house.c |

## Family NS: data one container shares with another (m5-nest)

Plan 7.5, as ruled on 2026-12-22 in outline (plan 18, Q-R4) and
PROPOSAL in its details, with Q-N1 to Q-N3 built as their
recommendations until they are ruled. The author's example is nginx,
whose recipe gives www, and apache, which requires nginx's www and
gives its own www/apache. A container sees each dataset it requires
read-only, at the path the dataset has in its owner's jail. An own
dataset below a required one is nested in it, but only in the jails'
views: in ZFS it sits below its own house's place, and it carries
shtetl:in, the name of the house it is nested in. A jail that sees a
dataset also sees every dataset nested in it, read-only unless it is
its own, since a nullfs view does not show what is mounted below its
source (P7.1).

Dimensions: the house {the outer one, the nested one, a third that
requires the outer dataset and has no data in it}; the act {a create,
a start, a revert, a roll}; the required dataset {given by its owner,
not given, a placeholder, the owner missing}; a view's path {free,
taken by another dataset}; the other houses {idle, busy}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| NS1 | a create that requires a dataset its owner does not give: no such house, no such dataset, or a placeholder | refused before its commands run, "requires.O: D: no such dataset"; the version and data/H destroyed, as any create that fails; checked before any dataset of its own is made (ruled 2026-12-23) | tests/check_house.c |
| NS2 | retired 2026-12-23 (the nested dataset is named without the outer path now, data/apache/apache; NS17) | | retired |
| NS3 | a create whose own dataset and a required one, or two required ones, have the same path | refused, "PATH: seen from two datasets", nothing left | tests/check_house.c |
| NS4 | the nested house's jail | views in path order: nginx's www read-only at www, its own www/apache read-write at www/apache; the nested view's directory made in the outer dataset on the host, /data/nginx/www/apache, never through a link | tests/check_house.c; on the box, s2php: tests/box/build.sh (m5-box) |
| NS5 | the outer house's jail, after the nested one is made | its own www read-write at www, and apache's www/apache read-only at www/apache, its directory made in its own www | tests/check_house.c; on the box, s2app: tests/box/build.sh (m5-box) |
| NS6 | a third house that requires nginx's www and has no data in it | nginx's www read-only at www, and apache's www/apache read-only at www/apache | tests/check_house.c |
| NS7 | a start | every dataset its views come from mounted on the host where it is not, whatever house it is, so the houses start in any order | tests/check_house.c |
| NS8 | the nested house's create commands | the same views as its jail, its own read-write and the rest read-only, the nested view's directory made in the outer dataset first | tests/check_house.c |
| NS9 | a roll's commands and derivations | every view read-only, its own included (Y9) | tests/check_hroll.c |
| NS10 | retired 2026-12-23 (Q-N3 ruled (b): the running jails get the new views mounted, no restart; NS22 to NS25) | | retired |
| NS11 | retired 2026-12-23 (Q-N2 ruled (c1): nothing is held at the ask, and a revert holds only the houses its trim would strand, with --stop-nested; NS27 to NS31) | | retired |
| NS12 | retired 2026-12-23 (Q-N2 ruled (c1): a busy house refuses the revert only where the trim would strand its views; NS30) | | retired |
| NS13 | retired 2026-12-23 (Q-N2 ruled (c1): NS31) | | retired |
| NS14 | a revert of the nested house | nothing held: the outer jail's view of the nested dataset survives its rollback (P7.5) | tests/check_hroll.c |
| NS15 | retired 2026-12-23 (Q-N2 ruled (c1), Q-N3 ruled (b): the box's cells are NS26 and NS34) | | retired |
| NS16 | a create that requires a dataset of a house being reverted | refused at the ask, "requires.O: O is restoring", nothing made | tests/check_hroll.c |

### Ruled 2026-12-23: the recipe syntax, Q-N2 (c1) and Q-N3 (b)

Plan 18, Q-N2, Q-N3 and Q-S1, and plan 7.5 as now written. A
container gives its foundation's datasets' properties in root, its
own data in data, and the data it borrows in requires. An own
dataset K is data/H/K in ZFS, whatever its place in the jail. `in =
"O:D"` places it, and every dataset below it, inside O's D: it
carries shtetl:in O and shtetl:at P, P the path of O's D in a jail,
which its children inherit, and its path in a jail is P/K. A revert is refused while a jail runs with
a view on a directory that its trim would take away, unless
--stop-nested is given; a nested create mounts its views into the
running jails that see them.

Dimensions: the placement {none, `in` on the entry, `in` above it,
inside the version's tree}; the version {has the root entry, lacks
it, has the data entry's path}; the other house's jail at a nested
create {running and idle, busy, not running, failed}; the mount
{taken, refused}; a view {already mounted, missing}; the trim's
target {nothing past the line, a snapshot with the nested directory,
one without it}; the flag {given, not}; the houses that see the
directory {the nested one, a third, a chain, busy, failed}.

| cell | what | expected | disposition |
|------|------|----------|-------------|
| NS17 | a create whose data gives `apache { in = "nginx:www"; }` | data/apache/apache made with shtetl:in nginx and shtetl:at www, no placeholder above it; its views at www/apache; nothing made below data/nginx but the view's directory | tests/check_house.c test_nest |
| NS18 | a dataset below a placed one, `"apache/cache" {}` | data/apache/apache/cache, shtetl:in and shtetl:at inherited; seen at www/apache/cache by every jail that sees www/apache, read-write in apache's, its directory made in apache's dataset | tests/check_house.c test_nest |
| NS19 | own data inside the version's tree, `"var/db/x" {}` | as Y4: data/H/var and data/H/var/db placeholders, seen at var/db/x | Y4, tests/check_house.c |
| NS20 | a data entry the version has, `var` where the foundation gives var | refused at the create before any dataset of its own is made, "data.var: in the version" | tests/check_house.c test_nest |
| NS21 | root at a create and a roll: an entry the version lacks; properties the foundation and the house give | refused, "root.K: no such dataset", nothing made; each of the version's datasets the merged recipe's root names takes its properties, the foundation's and the house's, at the create and at each roll | tests/check_house.c, tests/check_hroll.c |
| NS22 | a nested create, the outer house idle with its jail running (Q-N3 (b)) | when the create ends, a job of the outer house's own, "# views": each of the new house's views that is not mounted at ROOT/PATH mounted there, read-only, by mount -t nullfs where jls finds the jail running, then the block written with every view; no jail stopped or started; a house that sees none of the new datasets has no job | tests/check_house.c test_nest |
| NS23 | the outer house busy at the create's end | the job taken when it is next idle; a view its own start mounted already, found in the mount table, not mounted again | tests/check_house.c test_nest for the job taken late; the mount table on the box only, since the mac's fakes mount nothing (NS26) |
| NS24 | the outer house's jail not running, its house active | jls finds no jail: nothing mounted, the block written, the next start mounting the view; a failed house has no job | tests/check_house.c test_nest |
| NS25 | the mount refused | the job fails, said as "house H: mount: exited 1", the block not written, the house active | tests/check_house.c test_nest |
| NS26 | the box: s2php made while s2app runs | s2app's jail sees www/php at once, its jid unchanged, and its block names the view; a stop and start of s2app after that clean | tests/box/build.sh (m5-box) |
| NS27 | a revert of the outer house whose trim rolls nothing back, or goes back to a snapshot that holds the nested directory | the check, the revert's first step, "nested", finds nothing: no house held, no other jail stopped; the revert as before | tests/check_hroll.c test_hold |
| NS28 | a revert of the outer house whose trim goes back to a snapshot without the nested directory, the nested house's jail running, no flag (Q-N2 (c1)) | the restore fails at its first step, before any jail is stopped, "nested: apache sees www/apache, which the version predates: restore with --stop-nested"; undone as any failure before the update snapshot; both houses active, both jails running | tests/check_hroll.c test_hold |
| NS29 | the same with --stop-nested | each house whose views hold the nested dataset with its directory in the outer one, the nested house and a third that requires www, held from the check, "house K held H"; their jails stopped before the reverted house's; after its start, each started again by a job of its own; a house that sees nothing taken away not held | tests/check_hroll.c test_hold |
| NS30 | a house that the check would hold is busy | refused at the check, "nested: K is rolling", with the flag or without | tests/check_hroll.c test_hold |
| NS31 | a revert with --stop-nested that fails after the check: a step before the update snapshot, one after | each held house let go and started again by a job of its own, after the reverted house's start or its undoing | tests/check_hroll.c test_hold |
| NS32 | a chain: php's dataset placed in apache's, apache's in nginx's www; apache reverted to before php | the houses whose views hold php's dataset with its directory in apache's, php and nginx, are the ones the check counts | tests/check_hroll.c test_hold |
| NS33 | shtetl restore H V --stop-nested | taken; any other third word refused with the usage | tests/check_daemon.c |
| NS34 | the box: s2app reverted to before www/php existed | refused without the flag, both jails up; with it, s2php's jail stopped and started around the revert, both views there after | tests/box/build.sh (m5-box) |
| NS35 | the nested house failed, no jail | not counted: the revert goes ahead without the flag, and the house's next start makes the directory again | tests/check_hroll.c test_hold |

## Family ST: status (m7-status)

Plan 7.4, 7.2 and 8.1, as ruled on 2026-12-23 (plan 18). `shtetl
status` shows each actor's state and the step under way, a stall's
step and reason, and the beam's failures; these are built, and their
cells are D1, A8, F5, F13, F14, H15, O15, B23 and P22. What this
family adds: a NAME, the foundation versions each house has queued,
and the beam's lag. Dimensions: the words (none, a house's name, a
foundation's, a name of neither, an invalid name, two words); a
house's queue (newer versions of its foundation on the run, none, one
its ver refuses, one not arrived, the one a roll is on, a version that
is a clone of none, no active version, its recipe refused now); the
beam (converging with a pass whose streams bring one version's
datasets or several versions, after a failed convergence, converged).
Syslog stays as ruled on 2026-10-20, errors alone, one line each;
nothing here adds a line to it.

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| ST1 | status H, a house | H's lines alone, its state and its queue; no space, no other house or foundation, no beam; 0 | tests/check_daemon.c |
| ST2 | status F, a foundation | F's line alone; 0 | tests/check_daemon.c |
| ST3 | status N, neither | "shtetl: N: no such house or foundation", 1, nothing on standard output | tests/check_daemon.c |
| ST4 | status N, an invalid name | "shtetl: N: invalid name: WHY", 1 | tests/check_daemon.c |
| ST5 | status with two words | the usage, 2 | tests/check_daemon.c |
| ST6 | a house frozen, two newer versions of its foundation on the run | after its state line, "house H queued V1 V2", the foundation versions by their snapshots' names, oldest first | tests/check_hroll.c; on the box, s2app frozen through box's next version, at Q11 (tests/box/build.sh) |
| ST7 | a newer version its ver refuses; one with no shtetl:kind, not arrived | neither listed, as the queue takes neither (plan 7.2) | tests/check_hroll.c |
| ST8 | a house rolling onto V1, V2 after it | "house H queued V2": the version the roll is on is not queued | tests/check_hroll.c |
| ST9 | none newer; a version that is a clone of none (a hand's); a house being made, with no active version | no queued line | tests/check_hroll.c |
| ST10 | the house's recipe refused now (zconfig changed) | its state line; "shtetl: house H: queued: WHY" on standard error; every other line printed; 1 | tests/check_daemon.c |
| ST11 | the beam converging | "beam converging STEP, N versions left": N the versions the stream under way and those after it bring, a version a top's snapshot, a foundation's version or a container version's snapshot, counted once whatever number of datasets it holds; a stream that resumes or clones counted by its top | tests/check_beam.c |
| ST12 | after a convergence that failed | the "beam failing WHY" lines, then "beam retrying at HH:MM", the local time its timer is set for | tests/check_beam.c |
| ST13 | converged | "beam converged", nothing more | tests/check_beam.c |

## Family SC: the scheduled roll (m7-clock)

Plan 2 rule 4 and 9, as ruled on 2026-12-23 (plan 18): shtetl has no
clock, and a foundation's schedule is a line the person writes in the
host's crontab, `shtetl roll F --scheduled`. Dimensions: the name (an
idle foundation, a stalled one, a rolling or waiting one, a name with
no foundation yet, a house); the words (the flag, another word in its
place, a word more).

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| SC1 | shtetl roll F --scheduled, F idle | the roll asked, as shtetl roll F asks it; the reply at once, empty; 0 | tests/check_daemon.c |
| SC2 | F stalled | "shtetl: F: stalled", 1; shtetl:stall kept, nothing asked of the builder | tests/check_daemon.c |
| SC3 | F rolling or waiting its turn | "shtetl: F: rolling", 1, as without the flag | maps to F19: the flag adds no path for a busy foundation, which act_roll hands to sh_roll_ask as it does without it (tests/check_roll.c) |
| SC4 | a name with no foundation and no house | a first roll asked, as shtetl roll F asks one | tests/check_daemon.c |
| SC5 | H, a house | "shtetl: H: no such foundation", 1; nothing asked of the house | tests/check_daemon.c |
| SC6 | another word in the flag's place; a word more | the usage, 2 | tests/check_daemon.c |
| SC7 | docs/configuration.md | the crontab line shown with the foundation's recipe | by reading |


## Family NO: the notifier (m7-notifier)

Plan 7.4, as ruled on 2026-12-23 (plan 18): at each stall, shtetl runs
the program shtetl.conf names, with one line on its standard input.
The setting is a section of its own, `notify { program = "..."; }`,
since every other key at shtetl.conf's top is the default recipe's
(PROPOSAL). The line is the stalled object's status line, "house H
stalled WHY" or "foundation F stalled WHY", as `shtetl status` shows
it. Dimensions: the setting (none, a path in zconfig, an absolute
path, refused); what stalls (a house's roll, the queue's ask, a
foundation's roll) and what does not (a freeze, a restore's freeze, a
foundation's first roll); the program (it ends well, it exits non-zero,
it cannot be run).

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| NO1 | shtetl.conf's notify | an object whose one key is program, a string: an absolute path, or a path in zconfig as import takes one; a number, an empty string, a path with an empty, `.` or `..` component, or another key refused | tests/check_site.c |
| NO2 | a stall, notify not given | nothing run, nothing said | tests/check_notify.c |
| NO3 | a house's roll stalls, notify.program a path in zconfig | that program of zconfig run once with no arguments, its standard input the line "house H stalled WHY" and then the end of the file; what it writes in notify.log of the log directory, after "# notify"; the stall and its other lines as without a notifier | tests/check_notify.c (the run), tests/check_hroll.c (the line) |
| NO4 | the queue's ask of a house refused, which stalls it | the program run with "house H stalled next: why" | tests/check_hroll.c |
| NO5 | a foundation's roll stalls | the program run with "foundation F stalled WHY" | tests/check_roll.c |
| NO6 | shtetl freeze H; a restore, which freezes H; a foundation's first roll failing, which stalls nothing | nothing run | tests/check_hroll.c, tests/check_roll.c |
| NO7 | notify.program an absolute path | that program run | tests/check_notify.c |
| NO8 | the program exits non-zero, or cannot be run | "notify: exited N" said once to the error sink, syslog in the daemon; one that cannot be run exits 127, as sh(1)'s does, its reason in notify.log; the stall stands as it was | tests/check_notify.c |
| NO9 | shtetl.conf refused when the stall comes, edited since the roll began | its reasons said to the error sink, after "notify: "; nothing run | tests/check_notify.c |
| NO10 | docs/configuration.md | the section, its form, and the line the program reads | by reading |

## Family SY: systems as houses (m6-boot-envs)

Plan 4, 7.1 and 7.3, as ruled on 2026-12-23 (plan 18, Q-Y1 to Q-Y3):
a system is made and rolled as a container is, and what differs is
whether the host runs it. Its versions are below run/systems, each
root's mountpoint its own name by inheritance (PROPOSAL), and its
active version is the newest complete one. A system the host does not
run has no stop, swap or start. The system the host runs is the one
whose active version is mounted at `/`; shtetl never mounts or
unmounts it, and its roll and restore are m6-outer-space's.
Dimensions: the recipe (a system's, a container's, both, neither); the
host (running none of the system's versions, its active version, an
older one booted by hand); the act (create, the start, save, roll,
restore, the queue, pkg); a crash part way, as families H and W cut
one. A system's own data waits (plan 7.1): the schema gives `data` and
`requires` to containers alone.

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| SY1 | the skeleton made | run/systems canmount=off, its mountpoint `/` and its own dataset name, so that each version below it has its own name for a mountpoint, which rc.d/zfsbe boots | tests/check_spaces.c; booted, m6-vm |
| SY2 | shtetl create S --on F, systems/S.conf the recipe | the pull; the copy's tree cloned below run/systems as `<fver>-S`, the root shtetl:house S, each clone canmount noauto, off where the lake's owner is a placeholder, its mountpoint inherited; mounted at its own path; the recipe's packages and pieces in a chroot of it, SHTETL_KIND system; house.conf; the create snapshot; the version unmounted; no block and no jail; "house S active V"; the beam told | tests/check_house.c; m6-vm |
| SY3 | a name with containers/N.conf and systems/N.conf both | "N: a container and a system", nothing pulled or made | tests/check_house.c |
| SY4 | a system recipe giving data or requires | refused as a container's key | maps to CK4 and CK27 (tests/check_schema.c) |
| SY5 | the start, a system none of whose versions the host runs | its versions found below run/systems, the newest complete one active, every version unmounted, one a crash left mounted at its own path among them; its own data's line trimmed, as a container's is; no block, no jail; "house S active V" | tests/check_house.c; m6-vm |
| SY6 | the start, the host running S's active version, its root mounted at `/` and its children at their paths | nothing of it unmounted, nothing mounted; active | tests/check_house.c |
| SY7 | the start, a system's version a create cut short | destroyed at once, as H13 says of a container's | tests/check_house.c |
| SY8 | shtetl save S | its active version's every dataset snapshotted, kind save, as V1 says, mounted or not; the beam told | tests/check_house.c |
| SY9 | shtetl roll S, the host not running it, a newer version waiting | no jail stopped; the active version mounted at its own path, which zfs_rebase reads; the final save; the replay into the new version below run/systems, at its own path; what the recipe gained, in a chroot of it; house.conf; the update snapshot; the swap: the old version unmounted and its marker let go, the new one unmounted; no jail started; the copy unmounted; active on the new version; the beam told | tests/check_hroll.c |
| SY10 | S's roll failing before its update snapshot | the new version destroyed; S stalled on its old version, which is unmounted; no jail | tests/check_hroll.c |
| SY11 | shtetl roll S or shtetl restore S V, the host running S's active version | outer space's entry, family OS (OS1, OS3), since m6-outer-space; until then "S: booted", 1, and nothing done | tests/check_hroll.c |
| SY12 | a newer version of S's foundation arrives, S idle and not stalled | not taken (Q-Y1); status shows "house S queued V" after S's line | tests/check_hroll.c; m6-vm |
| SY13 | shtetl restore S V, the host not running S | as a container's restore, with no jail stopped or started; S's versions unmounted at its end; its own data's line trimmed back to V's (Y17); the lake's copy read at lake/systems/V | tests/check_hroll.c; the lake's path, tests/check_daemon.c |
| SY14 | a container's create, its owed views, and its restore's nested check, a system among the houses | the system's house.conf not read: it sees no house's data; nothing said of it | tests/check_house.c, tests/check_hroll.c |
| SY15 | shtetl pkg S | no package upgraded and nothing snapshotted: its step refused, "house S: packages: ...", said once; a system's packages wait (sprints/future-work.md) | tests/check_house.c |
| SY16 | an older version of S booted by hand from the loader's menu, its active one not | the start leaves the booted one as it is; S's roll and restore refused, "S: the host runs V", before anything is done, a freeze kept (ruled 2026-12-25) | tests/check_hroll.c |
| SY17 | the usage | create, freeze, pkg, restore, roll and save name a HOUSE | tests/check_daemon.c (D-cells' usage) |
| SY18 | the daemon's start, a system first by name among the houses | its start, which runs no program, ends at once and asks the houses idle; a house not yet given its version is starting from the moment it is found, so none is asked to roll | tests/check_daemon.c |

## Family OS: outer space (m6-outer-space)

Plan 7.3, as ruled on 2026-10-15 (the protocol, probe P4), 2026-12-23
(Q-Y2: activation is the dual reboot) and 2026-12-24 (Q-Y4: nothing
of the machine is copied into a system; Q-O1 to Q-O5: the wait, a
person's commands, activation's save, a live save, the copy's
snapshot). The stop of the system the host runs is outer space. The
daemon copies the tree of the dataset at `/` into a pool on a
swap-backed memory disk, records the act on the copy's root, points
vfs.root.mountfrom at it and has init reroot (reboot -r). The daemon
that starts there finds the record on `/`, starts no container, and
asks the act of the record's system, which is not booted there, so
that it runs as m6-boot-envs's roll and restore of a system the host
does not run. When it is over, the daemon sets bootfs to that
system's active version and has init reboot for real. The memory
pool is named shtetl-outer and the copy's root shtetl-outer/root; the
record is shtetl:act (roll, restore or activate), shtetl:act-house,
shtetl:act-from, the dataset copied, and for a restore
shtetl:act-version (PROPOSAL). The copy is made of a snapshot of the
tree at `/`, `<date>-outerspace`, shtetl:kind outerspace, which the
replay leaves out and the prune takes once a save follows it (Q-O5).
Activation saves the system the host ran, in outer space, where it is
at rest (Q-O3); a save asked of the running system is taken live
(Q-O4). A system's own data is its placeholder alone, which no house
sees (7.1), so a restore of one holds no house and the record leaves
--stop-nested out. Dimensions: the act (roll, restore, activate); the
root the host runs (S's active version, another system's, one no
house owns); the entry's step that fails; the act's end in outer
space (done, stalled, refused); what else is asked meanwhile.

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| OS1 | shtetl roll S, S the system the host runs (its active version at `/`), a foundation version waiting for it | its stall lifted; the entry, a job of S's, "house S rolling outer space", one step forked: the tree of the dataset at `/` snapshotted, `<date>-outerspace`, shtetl:kind outerspace; a swap-backed memory disk of twice the tree's referenced bytes, rounded up to a GiB; a pool shtetl-outer on it, no cache file, its top canmount=off; each filesystem of the tree sent whole below shtetl-outer/root as it sits below the root, canmount noauto as every copy, or off where the source's is off, the root given the record; init asked to reroot onto shtetl-outer/root; the snapshot kept, the beam's; the reply as a roll's, at once, or held to the entry's end where the person attends from a terminal | tests/check_outer.c, tests/check_hroll.c; m6-vm |
| OS2 | shtetl roll S, S booted: no version waiting; S busy; another house rolling on S's copy | "S: up to date", the busy refusal, "S: G is rolling on F", as ever, and nothing made | tests/check_hroll.c |
| OS3 | shtetl restore S V, S booted | as OS1, "house S restoring outer space", the record's act restore and shtetl:act-version V; V refused before the entry as any restore's is (not S's, the active one) | tests/check_hroll.c |
| OS4 | shtetl activate S, S a system the host does not run, the host on another system's version R, or on a root no house owns | exit 0 at once; the entry as OS1, "house S starting outer space", of whatever tree is at `/`, its record activate S and shtetl:act-from that root | tests/check_outer.c, tests/check_daemon.c, tests/check_hroll.c; m6-vm |
| OS5 | shtetl activate S refused | a container, "S: not a system"; no such house, whatever the name; a busy system, the busy refusal; the usage for other arguments; nothing made (amended by t-loader: the system the host runs is no longer refused, LD9) | tests/check_daemon.c, tests/check_hroll.c |
| OS6 | an entry step refused: the root not ZFS's, the snapshot, the memory disk, the pool, a send, the reroot | what the entry made gone, the pool and the memory disk, vfs.root.mountfrom as it was; the snapshot kept on a house's root, the beam's; "house S: outer space: WHY" to syslog; a roll's entry stalled as any roll's failure before its update snapshot is, "outer space: WHY", the notifier told | tests/check_outer.c, tests/check_hroll.c |
| OS7 | the daemon's start with a dataset at `/` whose shtetl:act is set (outer space) | the spaces, foundations and beam started as ever; the houses found, no container started (no block, no jail, there or at any start in outer space), the systems started as ever, none booted there; once no house is starting, the record's act asked of its system as the person's command asks it, unattended: roll S, restore S V; for activate, a save of the house whose active version is shtetl:act-from, where one is (Q-O3) | tests/check_daemon.c |
| OS8 | the act in outer space over: done, stalled, or refused when asked, said to syslog, "outer space: why" | bootfs set to S's active version where S has one, the new version after a roll or a restore, the one it was otherwise, S's after an activation, and its loader staged (LD10); then init asked to reboot; a stall is S's as any is (shtetl:stall), syslog's and the notifier's | tests/check_daemon.c; m6-vm |
| OS9 | the daemon's start in outer space refused (the spaces, the houses' datasets) | said to syslog; then outer.wait seconds waited and init asked to reboot, bootfs untouched, so the machine comes up on the version it booted; 0, at once; -1, never; the daemon stopped while it waits, no reboot (Q-O1) | tests/check_daemon.c |
| OS10 | an act asked of the daemon in outer space, by a person logged in there | answered as at any time (Q-O2) | tests/check_daemon.c |
| OS11 | the memory copy's mounts in outer space | the copy's root at `/`; each child mounted by rc.d/zfsbe at its path below `/`, its mountpoint inherited from the pool's top; a placeholder with canmount=off not mounted; the disk pool's own filesystems by zfs mount -a as ever | m6-vm |
| OS12 | the real reboot | the machine on bootfs's version; the memory pool gone with its disk, which no cache file names; the record gone with the copy | m6-vm |
| OS13 | a crash or a power loss in outer space | the machine boots bootfs as it was; what the cut act left is put back by the start, as a cut roll's or restore's is (families W and O) | m6-vm, by reading |
| OS14 | the machine up on S's new version | S booted on it, its start leaving it mounted (SY6); status shows S active on it | m6-vm |
| OS16 | shtetl.conf's `outer { wait = N; }` | an integer, -1 or more; another value refused, "outer.wait: ..." as any setting's; none given, 3600 (PROPOSAL); shown by shtetl show | tests/check_site.c |
| OS17 | shtetl save S, S the system the host runs | its active version snapshotted at once as SY8 says, the system running on; no outer space, which takes only the saves that end a run, a roll's and an activation's (Q-O4) | tests/check_house.c |
| OS15 | a booted system's roll that meets a conflict | never attended, since outer space has no terminal of the person's: the conflict stalls it. To answer one, the person activates another system, rolls S from a terminal there, and activates S again | by reading (docs/configuration.md) |
| OS18 | a roll's replay, the active version holding an outerspace snapshot | that snapshot left out: neither replayed nor counted by roll.depth, the rebase ending at the save after it (Q-O5) | tests/check_hroll.c |
| OS19 | the prune at a convergence's end, a house version on the run holding an outerspace snapshot | once the snapshot after it on the version has arrived on the lake: destroyed on every dataset of the lake's copy where it is there, then of the run's version, each said in beam.log; while it is the newest, or the one after it has not arrived, kept; a refusal on the lake keeps the run's | tests/check_prune.c; m6-vm |
| OS20 | the entry from a root no house owns (no shtetl:house), as at the first activation | its outerspace snapshot destroyed once the copy is made, and when a step fails | tests/check_outer.c; m6-vm |
| OS21 | the daemon refused before its start in outer space, its lock its own: the lock's or the socket's path refused | as OS9: outer.wait waited, then init asked to reboot, bootfs untouched; not in outer space, nothing; "already running" waits for nothing (D5); ZFS not opened, nothing, since nothing says where it is (ruled 2026-12-25) | tests/check_daemon.c |

## Family LD: the loader a system boots with (sprint 2, t-loader)

Sprint 2's plan 10 (ruled 2026-12-26). The firmware starts FreeBSD's
loader from a file on an EFI system partition; a system's own is its
/boot/loader.efi. shtetl's two files there are EFI/shtetl/a.efi and
b.efi. Dimensions: the machine (no UEFI, another loader, ours); the
file it was started from (its own, a, b); the new loader against it
(the same bytes, others); the slot's boot entry (none, there, there
with bytes the firmware added); its place in BootOrder (none, last,
first); the trial (came up, did not); the step refused; who asks
(outer space's end, activate of the booted system, the start).

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| LD1 | no UEFI; UEFI, but no word of FreeBSD's loader's about where it was started from | nothing done, nothing said, as before t-loader | tests/check_loader.c |
| LD2 | the system's loader the same bytes as the one the machine was started from | nothing written: no slot, no variable | tests/check_loader.c |
| LD3 | another, the machine started from its own loader | written to a.efi, on the disk; its entry, active, in the first number free; that number last in BootOrder; BootNext it; the machine's own file and entry untouched | tests/check_loader.c; the box (tests/vm/results/loader-20261227T040328Z.log) |
| LD4 | started from a.efi; from b.efi, its case the firmware's | written to the other slot, the one started from untouched | tests/check_loader.c; the box (tests/vm/results/loader-20261227T040328Z.log) |
| LD5 | the slot's entry there already, bytes the firmware added after it or none; in the order already | used as it is; neither it nor the order written | tests/check_loader.c |
| LD6 | the daemon up on a system, the machine started from a slot | that slot's entry the first of BootOrder, the others after it in their order, no order one of it alone; first already, nothing written | tests/check_loader.c; the box (tests/vm/results/loader-20261227T040328Z.log) |
| LD7 | the trial did not come up, the machine reset: started from the loader before it, by a person, or the firmware's watchdog where the loader hangs before it turns that off | the order as it was; the start says the loader is not the system's (LD11); the next roll or activate stages it again | tests/check_loader.c; the box (tests/vm/results/loader-20261227T040328Z.log) |
| LD8 | a step refused: the partition's mount, the system's loader or the one started not read, a slot not written, no boot entry free, BootOrder, BootNext | said; the partition let go; BootNext not set, so the next boot is as the last | tests/check_loader.c |
| LD9 | shtetl activate S, the host running S's active version | exit 0; bootfs set to it and its /boot/loader.efi staged, no outer space, no reboot | tests/check_daemon.c, tests/check_hroll.c; the box (tests/vm/results/loader-20261227T040328Z.log) |
| LD10 | the end of an act in outer space (OS8); its loader's step refused | S's active version mounted, its loader staged, unmounted, then the reboot asked; refused, "outer space: why" to syslog, bootfs set and the reboot asked all the same | tests/check_daemon.c; the box (tests/vm/results/loader-20261227T040328Z.log) |
| LD11 | shtetl status, the host on a house's version, the machine started from another loader than that version's; status NAME | "loader not the running system's", the last line; not with a name | tests/check_daemon.c |
| LD12 | the daemon's start, the host on a root no house owns, or in outer space | the partition not looked at | by reading (loader_up) |
| LD13 | several EFI partitions, as a mirror's disks have | the one the machine was started from alone is written; another disk's keeps its own loader and entry, and boots by them | by reading; worklog t-loader |
| LD14 | the FreeBSD calls: the loader's variables read, the partition found, mounted at /boot/efi or where it is, a device path made | as src/core/host.h says | the box (tests/vm/results/loader-20261227T040328Z.log) |

## Family FA: shtetl facts (sprint 2, t-facts and each page's facts)

Sprint 2's plan 3 (Q-T1, ruled 2026-12-25): `shtetl facts` returns
what status says as one JSON document that libucl writes, for the TUI
to read with libucl. Dimensions: the words (none, one); the spaces
(all three, the lake alone); each foundation's state; each house's
state and kind; a house's queue (waiting, none, unreadable); the
beam's state, and no beam. Facts and status must never disagree, so
every test program that reads status also reads the facts of the same
objects and words them again (tests/factread.c, fact_lines): each
state a status cell reaches is a facts cell too.

t-facts-houses adds the facts page 1 shows, each read where it lives
(plan 3): outer space; each foundation's newest version's creation
and its schedules, its lines in /etc/crontab read as cron reads them
(Q-T4); of each house, frozen, the foundation version its active
version is a clone of, the version of a system the host runs, its
jail, its versions in the run and the lake, the snapshots the lake
lacks (Q-T6), what its jail sees and its recipe's layers. Further
dimensions: a crontab's line (five fields, an @ word, cron's
options, a setting, a comment, every other form) and the crontab
(there, not there, no foundation to read it for); a version (a
clone, made whole; on the run, the lake, both; a house's own, or
another's, or incomplete); a snapshot (one the lake has, one it
lacks, two taken at once); a jail (running, not); what a jail sees
(its own, another's read-only, its own inside another's); a recipe
(read, not there, refused); a fact ZFS or a file will not give; a
failed house; a run with no lake.

t-facts-recipes adds the facts page 2 shows: the recipe repositories
shtetl.conf names, and every recipe file in zconfig, with what is
made from it. Further dimensions: a repository (none named, cloned,
not cloned); a file in a kind's directory (N.conf, another name, a
directory); a recipe's place (zconfig's top, a repository) and kind;
what is made from it (a foundation, a container, a system, nothing);
a kind's directory (there, not there, unreadable); and shtetl.conf
(read, refused).

t-facts-resources adds the facts page 3 shows: the pools the spaces
are on, and the datasets of the spaces, with the full name of each
dataset a jail sees, so that page 3 joins them without reading a
name. Further dimensions: pools and spaces (two spaces on one pool,
one on another); a pool's disks (none, a mirror, a disk alone) and
health; a dataset (a space's root, one below it, owned by a house or
by none); a pool or a dataset ZFS will not give.

t-graph adds each recipe's layers, which page 2's graph draws, as a
house's are resolved. Further dimension: the recipe (resolved, from
zconfig's top or a repository; refused; found in two places).

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| FA1 | shtetl facts, a lake alone: no foundation, house or beam | the document as libucl writes JSON: spaces.lake, foundations and houses empty, the lake's pool, the lake's root and the five it keeps, no beam key; 0 | tests/check_daemon.c |
| FA2 | a full daemon: three spaces, a foundation, a system and two containers, the beam converged | each space by its name, none for a space not found; what status says of each foundation, house and the beam, in its order | tests/check_daemon.c |
| FA3 | a house's kind | system for a system, container for a container | tests/check_daemon.c |
| FA4 | shtetl facts with a word | the usage, 2, nothing on standard output | tests/check_daemon.c |
| FA5 | a house frozen, a version waiting | state stalled, stall frozen, version its active one's name, queued the waiting versions oldest first; no queued key where none waits | tests/check_daemon.c |
| FA6 | a house's recipe refused now | the queue's refusal said as status says it, every other fact written, no queued key for that house; 1 | tests/check_daemon.c |
| FA7 | every foundation state the suites reach: idle, waiting, rolling at a step, stalled; idle with no version | the words status gives, version its newest, step, stall; the idle one with no version left out, as status leaves out its line | tests/check_foundation.c, tests/check_roll.c, at each status read |
| FA8 | every house state the suites reach: active, stalled, frozen, failed, held by a house, each act at each step, pull and beam among them | the words status gives, and version, step, stall and by | tests/check_house.c, tests/check_hroll.c, at each status read |
| FA9 | every beam state the suites reach: converging with versions left, converged, retrying after failures | converging with step and left as status counts them; converged; retrying with each failure as status words it, and at, the time it tries again in seconds | tests/check_beam.c, at each status read |
| FA10 | a crontab's line: five fields, the user, then `shtetl roll F --scheduled`, the command bare or by a path ending in /shtetl; two lines for one foundation | F's schedule, its fields drawn together by one blank, as written; each line in the file's order | tests/check_crontab.c |
| FA11 | an @ word for the schedule, then the user and the roll | the @ word, alone | tests/check_crontab.c |
| FA12 | cron's -n and -q between the user and the command, in either order | read past, the schedule the same | tests/check_crontab.c |
| FA13 | no schedule: a blank line; a comment, its # against the first field; a setting, NAME=VALUE or NAME =VALUE, whose words would read as an entry's; a roll by hand, with no --scheduled; a word after; another program; another verb; a field short; no user; a line longer than an entry's thirteen words | none of them told; nothing refused | tests/check_crontab.c |
| FA14 | a crontab that is not there | "FILE: why", -1 | tests/check_crontab.c |
| FA15 | the daemon's crontab: two lines for generic, one for a foundation there is none of | generic's two schedules, in the file's order; nothing of the other | tests/check_daemon.c |
| FA16 | the daemon's crontab not there; and not there with no foundation | "shtetl: FILE: why", the rest written, 1; with no foundation not read: nothing said, 0 | tests/check_daemon.c |
| FA17 | a foundation with a version | made, its newest version's creation in seconds since the epoch | tests/check_daemon.c |
| FA18 | the daemon in outer space; and not | outer true; no outer key | tests/check_daemon.c |
| FA19 | a system the host's root is a version of; another system; the host in outer space, its root the copy | booted, the version's name; no booted; no booted | tests/check_daemon.c |
| FA20 | a container's jail running, and not; a system | jail true; no jail; no jail | tests/check_daemon.c, tests/check_house.c |
| FA21 | a house frozen; and not | frozen true; no frozen | tests/check_daemon.c |
| FA22 | a version that is a clone of a foundation's version; one made whole | foundation and on, its origin's dataset's last word and its snapshot's name; neither | tests/check_daemon.c, tests/check_house.c |
| FA23 | a house's versions: on the run alone; on the run and the lake; an older one the lake alone keeps; another house's on the lake; one of its own on the run with no create snapshot | each by name, oldest made first: made, the creation of its newest create or update snapshot; snapshots, counted on the run where it is, else the lake; run, lake; the house's made its active version's; the other house's and the incomplete one not among them | tests/check_house.c, tests/check_daemon.c |
| FA24 | the snapshots the lake lacks: a create snapshot, the version's and the own data's at once; the version's sent, the own data's not; both sent; a save of both at once; a snapshot of the version alone | left 1, 1, none, 1, 2: a snapshot the lake has by guid not counted, two of one transaction (createtxg) counted once | tests/check_house.c, tests/check_daemon.c |
| FA25 | what a jail sees: a house's own data, data another house gives, its own placed inside another's | sees, by path: dataset, its full name (t-facts-resources), house, data, at, in for one placed in another's, ro for another's | tests/check_house.c |
| FA26 | a recipe resolved; one not there; one refused | layers, nearest last; none, nothing said; none, the queue's refusal said once | tests/check_daemon.c |
| FA27 | a fact that cannot be read: the active version's house.conf gone | "house H: why", once, the house's other facts and the other houses' written, 1 | tests/check_daemon.c, tests/check_house.c |
| FA28 | a failed house | what status says of it, and nothing more read | tests/check_house.c |
| FA29 | a run and no lake, as when the lake's pool is not imported (Q-T8, ruled 2026-12-25) | the run's versions alone, run true, their snapshots counted there; no left; nothing said | tests/check_house.c |
| FA30 | the recipe repositories: none named; one cloned and one not | none, the key left out; each in shtetl.conf's order, its name and remote, cloned where its directory is in zconfig | tests/check_daemon.c |
| FA31 | the recipe files of zconfig's top and of each repository: N.conf of each kind, a file of another name, a directory named N.conf; a repository not cloned | each regular N.conf listed, by kind (foundations, containers, systems), then the top's and each repository's in order, then by name: its name N, kind, recipe as shtetl show takes it (kind's directory and N), and in, the repository; the rest left out; none from the repository not cloned | tests/check_daemon.c |
| FA32 | what is made from a recipe: a foundation, a container, a system of a repository, nothing; a recipe of one kind named for a house of another | made true where the foundation or house of its name and kind is listed; left out where none is, and where only another kind's has the name | tests/check_daemon.c |
| FA33 | a kind's directory that cannot be read | said, its path in zconfig and why; the other recipes written; 1 | tests/check_daemon.c |
| FA34 | shtetl.conf refused, no house with a queue to say it; no config space | said once, "recipes: why"; no repositories, no recipes, the houses written; 1. With no config space: neither key (FA1) | tests/check_daemon.c |
| FA35 | the pools of the spaces: two spaces on one pool, one on another; a pool with no disk, one with a mirror of two disks and a disk; ONLINE, DEGRADED | each pool once, in the order of its first space: name, health, size, allocated and free in bytes, the names of its spaces; vdevs, each its type and its disks' paths in order, none for no disk | tests/check_daemon.c |
| FA36 | a pool that cannot be read | said once; the other pools written, and the datasets; 1 | tests/check_daemon.c |
| FA37 | the datasets of the spaces: a space's root, a filesystem below it, one owned by a house; another space | each filesystem of each space, in the spaces' order, each before those below it: name, space, used (it and all below), available, referenced, house where shtetl:house says one, none where nothing does | tests/check_daemon.c |
| FA38 | a dataset that cannot be read | said once; its space's walk ends there, the datasets before it and the other spaces' written, and the pools; 1 | tests/check_daemon.c |
| FA39 | each recipe's layers: one at zconfig's top, one of a repository, one refused, one at the top and in a repository both | the layers, nearest last, as a house's are, the default's first and the repository's named in it; none for one refused, and none for either of the two, nothing said, 0 | tests/check_daemon.c |

## Family TV: the TUI's views (sprint 2, t-frame and each page)

Sprint 2's plan 2 and 6: shtetl-tui asks the daemon for its facts
every two seconds and draws them, a page being a function from the
facts to a grid of cells that the curses layer copies to the screen.
Dimensions: the reply (none yet, a document, a document and an error,
no reply, a reply unreadable, a document of another version); each
foundation and house state, and a queue beside it; the beam's state,
and none; the page; the band's place against the rows and the window;
the window's size (the floor, wider, below); the key; and, on the
box, the terminal (its kind, its colors, a resize, a signal, a hang
up, the end). The mac tests the pages through their grids,
tests/check_tui.c; the terminal is the box's, under tmux, keys sent
and panes read. A freeze is a stall whose reason is the word frozen,
and nothing reads a stall's text: the fact frozen says it
(t-facts-houses, FA21), and page 1 draws it FROZEN (TV5).

t-houses draws page 1 whole, TV27 to TV37, and adds dimensions: a
house's place (on a foundation listed, the last on it, on none); its
marks (a jail running, the system the host runs); its beam (the share
of the run's snapshots the lake has, a count that fits or does not,
nothing on the run, no beam); its badges against the width; a stall's
line against the window; the header's parts; the details pane (a
house's, a foundation's, its versions against its room); an age's
unit; and the terminal's UTF-8. Page 1's columns are laid out for the
floor's 80, where the design's were drawn at 100: a name of 12, and a
schedule shown as written without the word cron.

t-recipes draws page 2, TV38 to TV49, and t-builder its builder's box,
TV50. They add dimensions: a repository cloned or not, its recipes
counted, its name and remote against their room; a recipe's kind and
place (zconfig's top or a repository), and what is made from it, the
foundation or the house of its kind and name, in each state page 1
draws, or none (AVAILABLE); the same recipe in two places; the lists
against the window, both longer, and none; the text shtetl show sends,
its tabs, a line wider than the window, more lines than it holds; and
the boxes, the add box's fields against their room, the create box's
foundations against its own. The design's MADE AS column is left out:
what is made from a recipe has the recipe's name, so the column said the
name again.

t-resources draws page 3, TV51 to TV57. It adds dimensions: a pool's
share allocated (under 80 percent, 80 itself, above, no size said),
its vdevs (a mirror, lone disks, none) against their room; a space's
pool; a dataset (a space's root, one below it, one of a space not
listed, a name longer than its column), its owner (a house, none) and
the houses that see it (its owner alone, another read-only, two
others); the datasets against the window; the window's width; and a
document from a daemon older than page 3.

t-graph draws each page as a graph, TV58 to TV65, toggled by g and
held across the pages. It adds dimensions: on page 1, an edge (a
dataset another house's jail sees, read-only or not; one house seeing
two of one owner's; a house's own data; what a house not listed owns)
and a name against its column; on page 2, the recipes' layers as a
tree (layers recipes begin with alike, a recipe's file another
imports, a last layer with one recipe or several below it, a recipe
refused, a document's layers of another type); on page 3, a space
(on a pool listed, on none) and a dataset (seen by its owner, by
others read-only, by none, a name longer than its column); the lines
against the window; the keys a graph takes and does not; the
terminal's UTF-8. The design's enter on an edge, and its line under
page 1's graph on rolling back a dataset another house requires, are
left out: no issue needs them.

t-box runs the TUI on the box, in a tmux window of the box run
(tests/box/tui.sh), and adds TV66 and TV67: the machine's own state
against each page, and a container that requires another's data in
the graphs and in SEEN BY. TV52's yellow bar and FULL badge are shown
on the box after it: page 3 shows only a pool that holds a space, and
the box's one pool holds the run, so a filesystem outside the spaces
is filled with random blocks to 84 percent, which leaves the run room,
and destroyed.

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| TV1 | the window drawn before the daemon first answers | daemon down, no beam, no counts but 0, the column heads and no row | tests/check_tui.c |
| TV2 | shtetl facts' JSON, as FA1 gives it | read: no foundation, house or beam | tests/check_tui.c |
| TV3 | a reply that is no document, or a document that is no object | refused, why said after "facts: " | tests/check_tui.c |
| TV4 | a document of another version: a key missing, an array that is not one, an element that is no object, a number or a flag of another type | a blank for each, no rows for the array, a row of blanks for the element, 0 for the number and the flag; nothing refused | tests/check_tui.c |
| TV5 | page 1 at 80 by 24, every foundation state and every house state, act and queue, no house on a foundation listed | the ruled header, its tabs, the machine's line; NAME, KIND, MADE, SCHEDULE, BEAM, STATE; foundations, then houses, in the facts' order, each made by hand, - for no time and no bar; CURRENT, BUILDING step, WAITING, STALLED and its stall's line; UPDATE n, FROZEN and UPDATE n with no stall's line, CURRENT, HELD by, STALLED and its line, ROLLING step with no room for UPDATE n, SAVING, ROLLING, FAILED; page 1's key bar | tests/check_tui.c |
| TV6 | each badge's cells | black on its color, FROZEN on white, the blanks either side too, the gap between two not; the key bar reversed across the row | tests/check_tui.c |
| TV7 | the band, and down and up | on the first row at the start, the row on bright black, a badge its own color; moved by one, stopped at either end | tests/check_tui.c |
| TV8 | more rows than the window holds | the band past the last row shown scrolls them by one, its row kept in sight, both ways | tests/check_tui.c |
| TV9 | facts that shrink under the band, scrolled to the end of a longer list | the band on the last row there is, the rows shown from the first where the window has room for them all | tests/check_tui.c |
| TV10 | 2, 3, 1 | the page's tab bracketed, page 1's rows not drawn, page 2 its own (TV39) and page 3 its own (TV51), page 1's band's keys nothing there, page 1 back with the band where it was | tests/check_tui.c |
| TV11 | a key with no use | nothing | tests/check_tui.c |
| TV12 | a document and an error, as FA6 gives | the facts taken, the error's first line in the key bar until the next key | tests/check_tui.c |
| TV13 | no reply: the daemon down | daemon down, why in the key bar, the last facts kept | tests/check_tui.c |
| TV14 | a reply unreadable | why in the key bar, the daemon up, the last facts kept | tests/check_tui.c |
| TV15 | the beam converged, retrying; one foundation and one house | beam and its state in the header; the counts in the singular | tests/check_tui.c |
| TV16 | a window wider than the floor; a host name longer than the box | the header and the key bar across the width; the line cut at the box's edge, the edge kept | tests/check_tui.c |
| TV17 | q on any page | the TUI ends | tests/check_tui.c |
| TV18 | the floor | 80 by 24 and more drawn; 79 or 23 refused, said | tests/check_tui.c |
| TV19 | started in a terminal, and q | the alternate screen, page 1 of the daemon's facts; after q the shell's screen as it was, its modes as stty -g gave them, 0 | tests/box/tui.sh; by hand in t-frame's worklog |
| TV20 | started where it cannot be: standard input not a terminal, no TERM, a TERM terminfo does not know, a window of 79 by 24 | the reason on standard error, 1, the terminal never written | tests/box/tui.sh; by hand in t-frame's worklog |
| TV21 | the window resized while up: wider, then below the floor | drawn again at the new size; below the floor ended, the floor's line, 1, the terminal as it was | tests/box/tui.sh; by hand in t-frame's worklog |
| TV22 | a fatal signal while up: SIGTERM, and C-c | the terminal as it was, and the TUI dead of the signal | tests/box/tui.sh; by hand in t-frame's worklog |
| TV23 | the daemon stopped, then started again, while up | daemon down within two seconds, the last facts kept; up again within two seconds of its start | tests/box/tui.sh, within three seconds, one past the two between the facts' asks; by hand in t-frame's worklog |
| TV24 | the terminal hung up while up | the TUI ends, and does not spin | tests/box/tui.sh; by hand in t-frame's worklog |
| TV25 | a terminal with eight colors, and one with none | the band reversed where there is no color 8; each badge reversed and bold where there are no colors | tests/box/tui.sh; by hand in t-frame's worklog |
| TV26 | a byte that is not printable ASCII, a control among them, in a message or a name | drawn as ?, none reaching the terminal | tests/check_tui.c |
| TV27 | the town at 80 by 24: houses on each foundation, a jail running, the system the host runs, versions and what the lake lacks | MADE an age; SCHEDULE a foundation's first schedule as written and +n for the rest, or by hand; with F for a container on F, by hand for a system, frozen for a frozen house; the beam's bar and count; the badges | tests/check_tui.c |
| TV28 | a house on a foundation listed, the last on it, a house on a foundation not listed | below its foundation on the tree's line, the last on the elbow; with the houses on none, after the foundations | tests/check_tui.c |
| TV29 | a container whose jail runs, the system the host runs, a house with neither; the band on one | a mark in green, in magenta, none; on the band the mark keeps its color | tests/check_tui.c |
| TV30 | the beam's bar: 3 of 4 snapshots on the lake, 1 of 3, all, none, 100 of 200; a version on the lake alone; no beam | of the run's snapshots the share the lake has, in eighths of eight cells, filled cells blue, the rest shaded, full only where the lake lacks none; the count after where it is no more than two digits, else left out; - with nothing on the run, and with no beam | tests/check_tui.c |
| TV31 | BOOTED, and BOOTED with a queue; UPDATE n after ROLLING replay at 80 and at 100; HELD by a long name | BOOTED magenta in place of CURRENT, UPDATE n after it; UPDATE n left out at 80, where it does not fit whole, drawn at 100; the state cut at the edge | tests/check_tui.c |
| TV32 | a stall's line; the band on a row whose stall's line is past the window | at column 18 below the row, the band not on it, none below a frozen house; the rows scrolled so both are seen | tests/check_tui.c |
| TV33 | the header with the system the host runs, in outer space, at 80 and at 100 | runs S; OUTER SPACE in magenta; the counts left out where they do not fit whole, drawn where they do | tests/check_tui.c |
| TV34 | enter on a house, on a foundation; up and down in the pane; esc; a pane taller than the window leaves, versions more than its room | the pane at the bottom, the list above it: a house's title, active, on, queued, beam, requires, own data, recipe, booted, its versions with * before the active one and the band on it first; a foundation's newest and schedules; the version chosen moved, stopping at either end; esc closes it; the band's row kept, the pane no taller than leaves it, its versions scrolled to keep the one chosen in sight; the pane's keys in the bar | tests/check_tui.c |
| TV35 | the town without UTF-8 | # for a full cell of the bar, . for a part of one or none, \| and \` for the tree's lines, * for a mark | tests/check_tui.c |
| TV36 | ages of 0 and 59 seconds, 59 minutes, an hour, 23 hours, a day, 99 and 100 days, 99 and 100 weeks | 0m, 0m, 59m, 1h, 23h, 1d, 99d, 14w, 99w, 1y, each with ago; - where there is no time (TV5) | tests/check_tui.c |
| TV37 | page 1 on the box's terminal, in a UTF-8 locale and in the C locale; enter and a lone esc; the marks and the bar with colors and without | the blocks, lines and marks drawn as UTF-8, and as # . \| \` * in the C locale; the pane opened and closed, esc answered within 60 milliseconds; the marks and the bar in their colors, bold where there are none | tests/box/tui.sh; by hand in t-houses' worklog |
| TV38 | the facts' repositories and recipes; a document of another version: a list missing, an element that is no object | read, a recipe in zconfig's top with no repository; none for the list missing, blanks for the element | tests/check_tui.c |
| TV39 | page 2 at 80 by 24: a repository cloned and one not, recipes of each kind at the top and in a repository, what is made from them in each state | REPOSITORY, CLONED, RECIPES, REMOTE; each repository's name cut at 12, yes or no, the count of its recipes, its remote cut at the edge; a blank line; RECIPE, FROM, STATE; each recipe in the facts' order, as shtetl show takes it, top or its repository, and the badges page 1 draws of what is made from it (CURRENT, BUILDING step, FROZEN, UPDATE n, BOOTED), AVAILABLE in slate where nothing is; page 2's key bar | tests/check_tui.c |
| TV40 | what is made from a recipe: a foundation's recipe named as a container is; a container's named as a system is; the same recipe at the top and in a repository | the foundation or the house of its kind and name: AVAILABLE for the first two; the house's badges on both rows of the third | tests/check_tui.c |
| TV41 | page 2's band, and down and up; the pages | on the first recipe at the start, on bright black, a badge its own color, the repositories never on it; moved by one, stopped at either end; page 1's band and page 2's each kept across the pages | tests/check_tui.c |
| TV42 | more recipes than the window holds; then facts that shrink under the band | the band past the last shown scrolls them by one, the heads and the repositories kept, its row in sight both ways; on the last recipe there is, shown from the first | tests/check_tui.c |
| TV43 | more repositories than the window holds | cut so that the recipes' heads are seen, no recipe drawn and nothing over the key bar; the band's keys harmless | tests/check_tui.c |
| TV44 | no lists: the daemon down, a refused shtetl.conf (FA34) | the heads alone, why in the key bar; enter and c nothing | tests/check_tui.c |
| TV45 | page 2 wider than the floor | the remote drawn further, to the edge | tests/check_tui.c |
| TV46 | shtetl show's text taken (TA16); a text with tabs, a line wider than the window, more lines than it holds; down, up, esc, the pages, q | from row 3 to the key bar, a line to a row from column 2, tabs to the next eighth column, a wide line cut at the edge; down scrolls by one and stops with the last line on the last row, up stops at the first; esc the list back, the band where it was; page 1, and page 2 with the text still shown; q ends the TUI; its key bar | tests/check_tui.c |
| TV47 | the add box drawn: empty, typed into, a remote longer than its field | a ruled box from column 10, the remote's field then the name's, the one the keys go to on the band; a field longer than its room showing its end; what shtetl repo does; its key bar | tests/check_tui.c |
| TV48 | the create box drawn: two foundations, none, more than it holds | a ruled box titled with the house, a foundation to a line, the band on the one chosen, inside the box alone; none: the box's two rules; more: scrolled to keep the band in sight; its key bar | tests/check_tui.c |
| TV49 | page 2 on the box's terminal: backspace as the terminal sends it (the backspace key's code, C-h, DEL); a paste into the add box | each taken as backspace; the paste typed as its characters | tests/box/tui.sh; by hand in t-recipes' worklog |
| TV50 | b on page 2, then any key: x, q, a page's digit, esc, enter (t-builder) | the recipe builder's box, saying it is not plumbed and what it is to be, its bar any key back; the key closes it and does nothing else, the list and page 2's bar back | tests/check_tui.c |
| TV51 | page 3 at the floor: three pools, a mirror under half full, two lone disks above 80 percent, one that says no size; and without UTF-8 | from row 3, a pool to a row in the facts' order: name, health, the share allocated as a bar of 12 cells in eighths, its percent, allocated of its size in 1024s; its vdevs, a mirror's type before its disks, a lone disk its path alone, "; " between, cut at the edge; no size: 0 percent, the bar empty; # and . for the bar's cells without UTF-8 | tests/check_tui.c |
| TV52 | a pool's share: under 80 percent, 80, 81, 84 | the bar in the terminal's own color to 80 itself; above it, yellow, and a FULL badge in yellow after the percent | tests/check_tui.c; on a real terminal, tests/box/tui.sh: the run's pool filled to 84 percent and emptied again |
| TV53 | the spaces, four on three pools | a blank line, the heads, a space to a row in the facts' order: its name, its root, the pool that lists it | tests/check_tui.c |
| TV54 | the datasets at the floor: roots, ones below them, one of a space not listed, a name longer than its column; owned by a house and by none; seen by its owner alone, by another read-only, by two others | a blank line, the heads, a dataset to a row: its space's name and the rest of its name below the space's root, a root its space's name alone, one of a space not listed its whole name; a name longer than its column its middle cut out; used and referenced in 1024s, a decimal below 10, available left out at the floor (ruled 2026-12-26); its owner or -; the houses but its owner that see it, read-only after one that sees it so | tests/check_tui.c |
| TV55 | page 3 wider than the floor: 85, 86 and 100 columns | the datasets' names take the width beyond 80, the rest of each row after them; AVAIL, available in 1024s, drawn from 86 columns, where the window has its six beyond the floor; a pool's disks whole; every dataset in sight | tests/check_tui.c |
| TV56 | down and up on page 3: more datasets than the window holds | down shows the next, the heads kept, held where the last is in sight; up back, held at the first; the key bar up/dn, g graph, the pages and q (amended by t-graph) | tests/check_tui.c |
| TV57 | page 3 from a daemon older than it: no pools, no datasets; spaces, pools and datasets of another type; a pool that is no object | the heads, each space with no pool, nothing else; none of each, and a pool of blanks | tests/check_tui.c |
| TV58 | g on page 1 at the floor: two foundations, houses on each and one on none, with marks; one owner's dataset seen read-only by one house and read-write by another, a second of its datasets seen by the second; a house's own data; a dataset of a house not listed; a name longer than its column | heads BUILT ON and OWNS AND REQUIRES; the foundations and houses as the list has them, their marks, tree lines and names cut before the edges, no band; from each owner an edge for each house that sees one of its datasets, first on its own row and the rest below it, owns, the dataset as OWNER:DATA, read-only or not and where, an arrow to the house; cut at the window's edge; no edge for a house's own data, or for what a house not listed owns; the graph's key bar | tests/check_tui.c |
| TV59 | page 2 as a graph: recipes whose layers begin alike, a recipe's file another imports, a layer that is the last of its siblings with one recipe below it and with four, a recipe refused | heads LAYERS, NEAREST LAST and STATE; the layers as a tree, each below the one before it, sorted at each level, those recipes begin with alike drawn once; the importing recipe below the imported one; no line passing below a last sibling; at each recipe's own file the state of what is made from it as the list draws it, AVAILABLE where none is; the refused recipe not drawn | tests/check_tui.c |
| TV60 | page 3 as a graph at 80 and 120 columns: spaces on two pools and one on none; a dataset seen by its owner and others, one by another read-only, one by none, a name longer than its column | heads POOL, SPACE, DATASET, OWNER, MOUNTED IN; each space after its pool and two lines, none before one on no pool listed; below it the datasets of it a house's jail sees, each with its tree's line, its name as the list has it cut in the middle at 80 and whole at 120, its owner, and every house that sees it, read-only where it does; none for the dataset no house sees | tests/check_tui.c |
| TV61 | g on page 1, then 2 and 3, then g again on each page; g with page 1's details open | each page's graph, the toggle held, the key bar up/dn, g list, the pages and q; g again each page's list, its key bar naming g graph (page 1's without the pages, which do not fit beside it at 80); the details still open behind the graph | tests/check_tui.c |
| TV62 | a graph's keys: u and enter on page 1; enter, c, a and b on page 2; q | nothing asked, opened or sent, the graph kept; q quits | tests/check_tui.c |
| TV63 | down and up in a graph of more lines than the window holds, 31 for 19; a page's digit after scrolling | down shows the next, the heads kept, held where the last is in sight; up back, held at the first; the next page's graph from its top | tests/check_tui.c |
| TV64 | the graphs on a terminal without UTF-8 | the lines as - and |, the last as `, the arrows' heads as > | tests/check_tui.c |
| TV65 | the graphs of no facts; a document from a daemon older than t-graph, a recipe with no layers, layers that are no list | the heads alone on each page; no layers, page 2's graph empty | tests/check_tui.c |
| TV66 | on the box: a container that requires another's data, s2php of s2app's www | page 1's graph an edge on the owner's row to the dataset, read-only, at where it is mounted, to the house that sees it; page 3's graph the dataset under its space, its owner, and both houses that mount it, the other read-only; page 3's list the other in SEEN BY, read-only | tests/box/tui.sh |
| TV67 | on the box: each page against the machine | page 1's names the foundation, then the houses as shtetl status lists them; page 2's recipes those shtetl facts lists, in its order; page 3's spaces on the run's pool those ZFS holds, each at its root | tests/box/tui.sh |

## Family TA: the TUI's acts (sprint 2, t-houses, t-handoff, t-recipes)

Sprint 2's plan 4: an act is the request the shtetl command sends,
with the same words, asked first as a yes-or-no question in the key
bar, and its reply said there. Dimensions: the key (u, s, f, a, r,
any other at a question); where the band is (a house, the system the
host runs, a foundation, the details pane and the version chosen in
it); the answer; the steps of a roll told before its reply; the reply
(its exit status, and what it said on standard output and error);
the bar's width against the question; and the facts changing between
the question and its answer. The page asks the daemon nothing: it
sets the request and says to send it, and main sends it with
sh_command from the person's terminal, as the shtetl command sends
it from one, and asks for the facts right after. The mac tests the
page, tests/check_tui.c; the requests sent are the box's. The TUI
checks nothing in advance: an act the daemon refuses, a save of a
foundation or an activate of a container, is asked, sent and its
refusal said.

t-recipes adds page 2's acts, TA16 to TA22: show, which changes
nothing and is sent at once; a repository added, typed into the add
box; and a house created from a container's or a system's recipe, its
foundation chosen in the create box. A box is the question: enter
sends its request, esc lets it go, and it takes every other key. c on
a foundation's recipe does nothing: a foundation is made by its first
roll, which the TUI does not send (TA14).

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| TA1 | s on a house, then y | save H? in the bar, y/n after it, nothing to send; on y the request save H, to be sent once, the bar saying shtetl save H until the reply | tests/check_tui.c |
| TA2 | f on a house, then y | the question freeze H?, then the request freeze H | tests/check_tui.c |
| TA3 | a on a system the host does not run, then y | the question activate S through outer space?, then the request activate S | tests/check_tui.c |
| TA4 | r in the pane on the version chosen, then y; r outside the pane; r in a foundation's pane | the question restore H?, naming H alone, its warning whole at 80 columns, the version the pane's band, then the request restore H V; nothing asked outside the pane or in a foundation's (amended by t-sys) | tests/check_tui.c |
| TA5 | any key but y at a question: q, down | the question gone, nothing to send, and the key nothing else: q does not quit, down does not move the band | tests/check_tui.c |
| TA6 | s on a foundation, then y, and the daemon's refusal | asked and sent as typed; the refusal's first line in the bar | tests/check_tui.c |
| TA7 | the reply: exit 0 and nothing said, exit 0 and a line, exit 1 and an error, exit 1 and nothing; a facts reply, then a key | VERB H: done; its first line; the error's first line; VERB H: refused; kept in the bar across the facts' replies until the next key | tests/check_tui.c |
| TA8 | a question longer than the bar, its house's name long | cut so that its y/n is seen (amended by t-sys) | tests/check_tui.c |
| TA9 | on the box: a save, a freeze, a refusal; activate and restore of a system | the request sent as the shtetl command sends it, its reply in the bar, the facts asked right after; outer space entered, the session ending | tests/box/tui.sh: a save, a container's activate refused, a freeze; a save and a refusal by hand in t-houses' worklog; a system's activate, the booted one's refused, and restore by hand on shtetl-sys, a throwaway system beside s2sys (tests/vm/results/tui-20261226T205730Z.log, t-sys) |
| TA10 | the facts changing between the question and its answer | the request keeps the words asked | tests/check_tui.c |
| TA11 | u on a house, then y | the question update H?, then the request roll H | tests/check_tui.c |
| TA12 | a step of the roll told, then another, then the reply | shtetl roll H: STEP in the bar for each as it begins; the reply after them, as TA7 | tests/check_tui.c |
| TA13 | u on the system the host runs | the warning first: update S through outer space? this session ends; a conflict stalls it | tests/check_tui.c |
| TA14 | u on a foundation; u in a house's pane | nothing asked, a foundation's roll being another act; asked in the pane as outside it | tests/check_tui.c |
| TA15 | on the box: u on a house whose replay stops at its conflicts | the steps drawn live; the picker on the terminal alone, nothing drawn or read meanwhile; the screen taken back at the next record and drawn whole; the reply in the bar; at the TUI's end, the terminal as it was found, none of zfs_rebase's lines on the normal screen, its words at the picker in the house log (amended by t-box, and by t-said) | tests/box/tui.sh |
| TA16 | enter on a recipe; the reply, its text, a refusal; enter with no recipe (TV44) | no question: the request show RECIPE to be sent at once, the bar saying it; the text shown (TV46), nothing in the bar; a refusal's first line in the bar, nothing shown | tests/check_tui.c |
| TA17 | a, the remote typed, backspace, tab, the name typed, enter; the reply | the add box (TV47); the keys to the field on the band; the request repo NAME REMOTE, the box closed, the bar saying shtetl repo NAME REMOTE until the reply, said as TA7 | tests/check_tui.c |
| TA18 | in the add box: q, a page's digit, y and the band's letters; up and down; a field at its room; esc | typed, nothing else done; nothing; no more taken; the box closed, nothing sent, page 2's bar back | tests/check_tui.c |
| TA19 | enter in the add box, its fields empty | sent as typed, the daemon's refusal said | tests/check_tui.c |
| TA20 | c on a container's recipe, down, up, q, enter; c on a system's, esc; c on a foundation's | the create box (TV48); the foundation chosen moved, stopped at either end; q nothing; the request create H --on F, the box closed, the bar saying it; the reply as TA7; the box, closed with nothing sent; nothing | tests/check_tui.c |
| TA21 | the facts changing under the create box: fewer foundations, none | the band on the last there is, the request keeping its house; the box empty, enter nothing | tests/check_tui.c |
| TA22 | on the box: show, a repository added and one refused, a house created | the request sent as the shtetl command sends it, its reply taken, the facts asked right after: the text shown; shtetl.conf written and the repository listed not cloned; the refusal in the bar; the create, which builds a house | tests/box/tui.sh; show and the repositories by hand in t-recipes' worklog |
| TA23 | a on the system the host runs, then y | the question boot S from now on? nothing restarts, then the request activate S (t-loader) | tests/check_tui.c |

## Family HO: an attended roll's steps (sprint 2, t-handoff)

Sprint 2's plan 5 (Q-T3): on an attended roll's connection the daemon
sends a record as each step of the roll begins, with its name, its
kind saying whether the step runs on the person's terminal
(SH_WIRE_STEP, SH_WIRE_HAND), and the reply after them. Dimensions:
the step (the roll's own or its undoing's; the daemon's, or the
picker on the person's terminal); the listener (the TUI's, or none,
as the shtetl command has); how the roll ends against its request
(after it is answered, or inside it, as a system's whose undoing is
all calls); and the person (there, signalled, gone). Only a roll with
a person tells its steps: the job's listener is set for no other.

t-said, after t-box: the picker's step has the person's terminal for
its standard input and output only, and its standard error is the
job's pipe, as every step's is, so that only the picker draws on the
terminal and shtetl says the rest: zfs_rebase's words are the house
log's, and the step's failure is the last line it wrote. A request
from a terminal sends two descriptors, its input and output. HO8 is
the cell; J19, D28, Q14, W19, TA15 and HO4 are amended by it.

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| HO1 | an attended roll refused at its save, a container's | its steps told as each begins, the roll's (jail, save) and then its undoing's (stall, trim, block, jail, undo); the reply after them | tests/check_daemon.c |
| HO2 | an attended roll whose replay stops at its conflicts, the picker refusing, and then the picker answering | the picker told as on the terminal; the step after it, the undoing's or the roll's, as any other | tests/check_daemon.c |
| HO3 | the shtetl command, which has no listener | the steps dropped; its output the reply alone | tests/check_daemon.c (Q15's command; Q13 and D28 compare the command's output whole) |
| HO4 | the command's signal during an attended roll | the signal that half-closed it said to its caller; the TUI raises it again once the reply is in and the screen taken back, and ends as it would have, none of zfs_rebase's lines on the normal screen, the stall the last line it wrote, its stop in the house log (amended by t-box, and by t-said) | tests/check_daemon.c (said to the caller); the TUI's end: tests/box/tui.sh |
| HO5 | an attended roll that ends before its request is answered: a system's, its save refused, its undoing all calls | its steps, its reply once, and the connection closed | tests/check_daemon.c (read by hand to the close) |
| HO6 | the person gone while the roll tells its steps | the writes refused let go, the connection held to the roll's end, the roll ended and stalled | tests/check_daemon.c (Q16) |
| HO7 | an unattended roll | no step told, the reply at once | by construction: the job's listener is set only for a roll with a person; tests/check_daemon.c (Q17) |
| HO8 | what the picker's step says: zfs_rebase's account and refusals, and the picker's own refusal, as it is answered, refused, or stopped by a hang-up | none of it on the person's terminal; all of it in the house log; a failure said to the person by its last line, in the command's reply and the TUI's bar | tests/check_job.c (J19); tests/check_daemon.c (D28's refusal); tests/check_hroll.c (Q14's unanswered name); tests/check_tui.c (TA11's reply cut at the bar's edge); tests/box/build.sh (W19's terminal and log); tests/box/tui.sh (TA15 answered, HO4 stopped) |

## Family RP: shtetl repo (sprint 2, t-repo)

Sprint 2's plan 4 (Q-T5, Q-T7, ruled 2026-12-25; ruled again
2026-12-26): `shtetl repo NAME REMOTE` adds a recipe repository to
shtetl.conf and does nothing else. It reads shtetl.conf, adds NAME
under `remotes.recipes`, checks the file as it is and as it would be,
writes it whole through show's writer, bare, to shtetl.conf.new, and
renames that over shtetl.conf; the reply is at once. The next
foundation build clones the repository, as it clones every one
missing (family G). Dimensions: the words; the config space (mounted,
not, none); shtetl.conf (refused as it is, a name or a remote it
refuses, written again); the repository (new, named already); the
remote's form; the new file (written, refused); the rename (made,
refused).

| cell | what happens | expected | disposition |
|------|--------------|----------|-------------|
| RP1 | shtetl repo with no word, one, three | the usage, 2 | tests/check_daemon.c |
| RP2 | zconfig not mounted; no config space | said as show says it, 1 | tests/check_daemon.c |
| RP3 | a name, a remote shtetl.conf's check refuses: a name with a dot, a kind's directory (systems), an absolute path | said as the check says it, the key's path in shtetl.conf; 1; shtetl.conf as it was, no new file | tests/check_daemon.c |
| RP4 | shtetl.conf refused as it is: a setting it refuses; a remotes not an object, which adding the repository would write over | its refusal, 1; the file as it was | tests/check_daemon.c |
| RP5 | a repository added | the reply at once, 0 and empty; shtetl.conf written again whole, its own settings in their order and values, no comment, a list a value a line, a text of lines a heredoc, the repository under remotes.recipes, remotes added last where it was not there; no new file left; nothing cloned; the facts saying it named, not cloned | tests/check_daemon.c |
| RP6 | a repository named already, another remote given | its remote the new one, in its place; the others as they were | tests/check_daemon.c |
| RP7 | retired 2026-12-26: the repository's directory there, git refusing the clone; shtetl repo clones nothing | - | - |
| RP8 | retired 2026-12-26: a remote git cannot clone; the build's clone says it (family G) | - | - |
| RP9 | retired 2026-12-26: a second request while a clone was under way; the act is now one call, done before the next request is read | - | - |
| RP10 | retired 2026-12-26: the person gone while the clone was under way | - | - |
| RP11 | the rename refused, shtetl.conf immutable | "shtetl.conf: why", 1; the new file dropped, shtetl.conf as it was | tests/check_daemon.c, where the immutable flag is taken: the mac, or the box as root; ZFS on FreeBSD refuses it to anyone else (EOPNOTSUPP), and the cell is passed over there |
| RP12 | the new file not written | said, 1; shtetl.conf as it was | tests/check_daemon.c |
| RP13 | retired 2026-12-26: the daemon stopped while the clone was under way | - | - |
| RP14 | retired 2026-12-26: repos.log, the clone's log | - | - |
| RP15 | a remote given as a host and a path | written to shtetl.conf as given; the build clones it over https (family G, sh_src_url) | tests/check_daemon.c |
