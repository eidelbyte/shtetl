# m6-booted-older: a system's older version booted by hand

## What was built

As ruled on 2026-12-25 (plan 18): where the host runs a version of
the system S other than its active one, booted by hand from the
loader's menu, `shtetl roll S` and `shtetl restore S V` are refused,
`S: the host runs V`. Either would take S's active version while the
host runs the other one.

1. `other_booted` in house.c reads the dataset at `/` from
   sh_host_root, statfs(2)'s source, and that dataset's shtetl:house
   from ZFS. Where the house is S and the dataset is not S's active
   version, it says the refusal.
2. sh_house_roll asks it before a stall is lifted, so a refused roll
   leaves a stall or a freeze as it was. sh_house_restore asks it
   after the version's own checks, where it asks whether the host runs
   S's active version.

## Decisions

- `shtetl activate S` is not refused there. Activating S takes the
  machine through outer space onto S's active version, which is the
  way back from an older version booted by hand.
- The start is unchanged: it leaves the booted version as it is, and
  S stays active on its newest complete version (SY16).

## Tests

- check_hroll: SY16. box is made and rolled onto a second version;
  the first is booted, the host's root named by FAKE_ROOT, and box
  frozen. The roll and the restore are refused with the reason, box
  stays frozen, and nothing reaches the host, outer space or the new
  version's marker.
- The fake's zfake_boot leaves an earlier version mounted at `/`
  where one was, so the cell makes box afresh rather than booting a
  second version over the first.
- Breaks tried, each failing its cell: the code before this issue
  (the roll begins); the check moved after the stall is lifted (the
  freeze is lost).

## Verification

On the mac: make check passes all 23 programs, the gate is clean, and
tools/xcheck-freebsd.sh passes every source.

On shtetl-sys at 601fe90, on 2026-12-25, with m6-vm's s2sys still
there, stalled by the failing roll, its second version active. bootfs
was set to its first version, as a choice from the loader's menu
would, and the machine rebooted onto it. The daemon installed in that
version, from before this issue, started and left the version booted
as it was (SY16's start). Then the new build's daemon, run from the
checkout in its place, refused `shtetl roll s2sys` and `shtetl restore
s2sys 15.1-releng-2026-12-25T06_16_23Z-s2sys`, each "s2sys: the host
runs 15.1-releng-2026-12-25T06_16_23Z-s2sys", exit 1. After both,
s2sys was stalled as before, with its two versions, bootfs as it was,
no shtetl-outer pool, and nothing in s2sys's log. I stopped that
daemon, set bootfs back to the image's root, and rebooted onto it.

## Commits

- baddf82 plan, open questions: the rulings of 2026-12-25
- 2bd27b5 m6-booted-older: a system's roll refused under an older
  version
