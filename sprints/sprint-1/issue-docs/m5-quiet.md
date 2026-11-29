# m5-quiet: zfs_rebase's closing advice left out

## What was built

Q-A1, ruled 2026-11-14 (plan 18): "-qq should silence even the ending
tooltip messages". tests/MATRIX.md W19.

Every replay start passes -qq beside -m: the clone form's first step
and each dataset form step (roll_replay, src/core/house.c). -qq is
zfs_rebase's second level of --quiet. Beyond the final check's report,
which -q alone leaves out, it leaves out every line, or the part of a
line, that names a command to run next where a run stops or ends: the
two Q-A1 names, "place it with zfs inherit mountpoint ..." and
"continue with: zfs_rebase -c ... -i", and their kind. Refusals, what
the run did, why it stopped and the exit status stay. The level is
latched in the run's record (zfs_rebase:quiet "twice"), so the
picker's zfs_rebase -c -m -i, which may not be given --quiet, reads it
from there and carries none.

The fake rebaser (tests/rbfake.c) passes over -qq as it passes over
-m.

## The tool's half

Built on zfs_rebase_tool's branch qq, 1cbda8e, on its main 69d8223; not
merged into the tool's main. Its worklog, the list of what it silences
and keeps by line, and the record value's compatibility (an older
tool reads "twice" as no --quiet: louder, never quieter) are in
shtetl's first history, branch m6-rebase-quiet,
docs/worklogs/m6-rebase-quiet-tool.md, which is where that branch's
agent was told to write it. That branch also passes -qq in main's
update, which this history replaces; only the tool's half carries.

## Verification

- make check, gate and xcheck at this commit.
- W19: W1's and Q14's logs in tests/check_hroll.c pin the start's
  words, "zfs_rebase -m -qq --from ..." and "zfs_rebase -m -qq -u -b
  ...", and the picker's, "zfs_rebase -c -m -i IDENT", exactly.
- Two mutations caught: -qq dropped from the dataset form's step (W1's
  log); -qq added to the picker's -c (Q14's).

## Owed to the box (m5-box)

The dev VM's zfs_rebase is a copy of the tool's main at 69d8223, which
does not know -qq: it refuses the option, exit 2, so every roll there
is refused, said as the replay's failure, until the tool at 1cbda8e or
later is built and installed in it. Then an attended roll's terminal
(the tmux session's capture) should end with shtetl's own lines, no
zfs_rebase advice above them; and build.sh's rolls as before.

2026-11-29: the tool at 1cbda8e built and installed in the dev VM
(its make check-freebsd there: 126 fixtures passed, 12 skipped), the
copy of 69d8223 kept beside it. run.sh 146 ok, 0 failed at fea28de
(69c47da); build.sh 95 ok, 0 failed at f77015d (dc12e6d): W16's,
H20's and Q19's rolls by the real zfs_rebase, -qq on every start.
Still owed: the attended roll's terminal, by hand in the tmux session.

## Gotchas

- -qq goes on a start only. zfs_rebase refuses --quiet on --continue
  and --abort at both levels.
- The tool's own option parser has no bundling of short options; -qq
  is the one two-letter word it reads, so -qqq stays an unknown
  option.
