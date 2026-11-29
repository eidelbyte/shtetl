# m5-owned: a version being made is its house's from the start

## What was built

The issue's fix, one pipeline for a roll and a restore (PROPOSAL, the
issue's; plan 7.1, 7.2, 7.3, 8.1; tests/MATRIX.md W20 - W24, O18 -
O20). Built on the mac, the dev VM out of this run's reach.

The problem, as found in the review of m5-restore: the start
(sh_houses_start) knew a house's version only by its root's
shtetl:house. A roll's new version is made by the root's clone form,
and roll_place sets shtetl:house only after that run's done. A daemon
stopped while the run is open (an attended roll at the root's
conflicts gate, where etc's conflicts land) or before roll_place left
a version no house owned: the start passed it by, its zfs_rebase run
was never aborted, and the next roll's --result was taken. A restore's
stream cut on the box may leave its top so too (Z19's box note,
m5-restore's Owed).

1. The marker: `shtetl:making` on the house's active version's root,
   set there itself, its value the dataset name of the root of the
   version being made.
2. A roll sets it in its replay step (roll_plan), once the new version
   is named and the old version's tree checked against the next
   foundation version, before anything of it is made: before the
   first zfs_rebase run is started. A restore sets it in
   sh_house_restore after the refusals and before the beam is asked;
   a refusal of the set is the ask's refusal.
3. It is let go (zfs inherit):
   - at the swap (swap(), shared by both), on the old version as it is
     given back its own path, after its unmount and its mountpoint,
     before the new version is placed;
   - at a roll's undoing (roll_undo), once the new version is
     destroyed; where the destroy is refused it stays, for the next
     start;
   - at a restore's undoing (restore_undo), once what there is of the
     version is destroyed or, a complete one the run held, unmounted;
     kept where that is refused.
4. The start reads it on each child of <run>/containers as that root
   holds it itself (sh_zfs_props, making_one), as zfs_rebase reads its
   record: the root's children inherit it, and an inherited value names
   nothing. A version a house's version names so is that house's,
   whatever its own properties say; from there the pipeline is the
   one there was: complete, it is one of the house's versions (made
   active if it is the newest, the swap finished, W13); not complete,
   it goes to the house's clean, its open zfs_rebase runs aborted
   (aborts()) and a receive to resume on it taken away (tree_destroy)
   before it is destroyed.
5. The clean (house_clean) passes by a version that is not there any
   more: zfs_rebase's --abort of a clone form takes its result away
   ("the clone destroyed", zfs_rebase(8)), so after the root's clone
   form's abort there is nothing left to destroy. Then it lets the
   active version's marker go.
6. A marker whose version is not to be cleaned, one naming no version
   (the crash came before anything was made) or a complete one (the
   swap cut short), is let go at the start, before the house's job.
7. The fake rebaser stops a run before it makes anything when asked
   (rbfake_end -3), as zfs_rebase does while it reads its sides; the
   window W23 tests.

The issue's cases, each a cell and a test (tests/check_hroll.c):

- named version not there: W23, the daemon stopped as the root's run
  starts, before its clone;
- named version complete: W24 (W12's test, the swap refused at the
  old version's unmount) for a roll; O20 for a restore, both a version
  the run held, its restore cut before its update snapshot, and the
  restored one after its update snapshot, the swap cut short (O13's
  test);
- a crash at each step of a roll: W23 before the first run; W21 with
  the root's clone form run open, an attended roll at its conflicts
  gate, its picker killed with the daemon; W22 between that run's done
  and roll_place; W11's two, the child's clone form and the root's
  dataset form, for the later steps;
- a restore cut mid-stream with no shtetl:house on the partial top:
  O19, the fake's stream cut with no properties;
- the next roll after the clean-up: W21's, onto the same foundation
  version, active; O19's stream of a retry, which the name being free
  lets through.

## Decisions beyond the plan and the issue

- PROPOSAL: the name `shtetl:making`, and its value the full dataset
  name of the version's root, as an origin names its snapshot: no
  name is parsed, and the start compares it with the children it
  lists. A pool imported under another name would make a standing
  marker name nothing (see Gotchas).
- PROPOSAL: the marker is read as the root itself holds it, not with
  sh_zfs_user's inherited value. Nothing sets it above a root, so the
  two agree in every test (mutation 14 survives); the local read is
  what keeps a child's inherited copy, or a value set on the
  containers' dataset by hand, from naming anything, and it is what
  makes "the root only" testable (mutation 2 is caught only because of
  it; mutation 15, a child read that takes inherited values, survives).
- PROPOSAL: the marker makes the version named the house's, and the
  start then treats it as any of the house's versions. There is no
  branch of its own for "the marker's version": completeness decides,
  as it decides for every version. The old way of finding an
  incomplete version, its own shtetl:house, stays beside it: a
  create's version has no active version to carry a marker.
- PROPOSAL: in the swap the marker is let go with the old version's
  mountpoint, before the new version is placed. After the update
  snapshot the new version is complete and carries its own
  shtetl:house, so the marker has nothing left to do; a swap cut short
  anywhere leaves either no marker or one naming a complete version,
  which the start lets go. The order is not pinned by a test, and need
  not be (mutation 13 survives).
- PROPOSAL: the clean lets go of the active version's marker, not of a
  marker it was handed. A version not complete and named is named by
  the active version: the marker was set on the version active then,
  the newest complete, and nothing has made a version complete since,
  or the named one would be complete. A clean with nothing named lets
  go of nothing (zfs inherit does nothing where the property is not
  set).
- A refusal reading the marker (the walk of a root's properties) fails
  the house at the start, said once, "house H: why", as a refusal of
  complete() does (Q-H1). A refusal letting it go at the start is said
  and nothing more: what it names is not destroyed either way.
- The restore's receive still sets shtetl:house on the top (a5867c1).
  With the marker the start no longer rests on it; it is left as built.

## Verification

- Matrix first (abca7db): W20 - W24, O18 - O20; W11, W15, W18, O3,
  O12, O13 amended.
- make check, 21 programs; gate; xcheck-freebsd; before each commit.
- Before the fix, check_hroll failed at the first marker check (W18).
  With the start's ownership by the marker taken out again (mutation
  10, the bug as it was) and CHECK made to go on past a failure, these
  fail, and nothing else: W21, the clone left there, its run never
  aborted, the next roll's --result taken; W22, the clone left; O19,
  the partial top left, and a retry's stream refused on it.
- Mutations, each by hand, check_hroll run, the file put back:
  1. the release at the swap dropped: caught, W1 (the marker left on
     OLD after a roll);
  2. the marker read on a child (var), as the child holds it: caught,
     W21 (the clone left);
  3. a complete named version destroyed: caught, W24 (W12's restart:
     NEW destroyed, OLD active);
  4. roll_undo's release dropped: caught, W7;
  5. restore_undo's release dropped: caught, O3;
  6. roll_undo's release before its destroy: caught, W18 (the marker
     gone while NEW stands);
  7. the clean not passing by a version the abort took away: caught,
     W21 ("no such filesystem" said, the clean failed);
  8. the clean's release dropped: caught, W18's restart;
  9. the start's release of a marker naming none or a complete one
     dropped: caught, W23;
  10. the marker giving no ownership: caught, W21, W22, O19 (above);
  11. the marker set at the root's placing, after its clone form, where
      shtetl:house is set: caught, W21 (no marker at the gate);
  12. the restore setting no marker: caught, O18;
  13. the release at the swap moved last, after the new version is
      placed: survives, as above;
  14. the marker read on the root with its inherited value: survives,
      as above;
  15. the marker read on a child with its inherited value: survives;
      the local read is what tells the root from its children.
- Owed to the box (m5-box): see Owed.

## Gotchas for the next issues

- The marker is one value per version. Where the start's clean is
  refused, the marker stays and the house runs on, and its next act's
  marker replaces it. A roll's leftover with no shtetl:house is rolled
  onto again, the queue counting no version of the house on its
  foundation version (had() reads shtetl:house; m5-revert: had() is
  gone and the queue counts none at all, the same here): the replay
  finds its result's name taken and fails, and the undoing aborts and
  destroys it, a stall but no orphan (m5-revert: it destroys only a
  version not complete, which a leftover is). One with shtetl:house
  is found by it at the next start, as before m5-owned. A restore's
  leftover with no shtetl:house is passed by until a restore of it is
  asked again, whose marker names it once more.
- The beam makes a copy's shtetl:* its owner's, so the lake's copy of
  the active version carries the marker while a roll or a restore
  stands, and lets it go at the convergence after the swap. Nothing
  reads it there; a restore copies nothing of the lake's but
  shtetl:house.
- The marker's value names a dataset by its full name. A pool renamed
  between a crash and the next start leaves it naming nothing: let go,
  and the version it named, if it had no shtetl:house of its own,
  passed by as before m5-owned.
- house_clean's pass-by: aborts() runs zfs_rebase --abort, and for a
  clone form that destroys the result. Anything added to the clean
  after the aborts must expect the root gone.
- In a test, W22's window (the run done, the job not told) is held by
  not handing on the kqueue (until_closed); the fake's -2 gives the
  second it needs to see the record first.
- m5-revert: neither easier nor harder. Its destroys of the versions
  newer than the restored one come after the swap, which has let the
  marker go, so the two do not meet. The old active version, which
  holds the marker during a restore, is among the versions it
  destroys; destroyed, it takes a standing marker with it. A revert
  cut short needs its own way back from ZFS (the versions newer than
  the active one, by foundation version), which this marker, naming a
  version being made, is not.

## Owed

- The box (m5-box):
  - the root's clone form crash under the real zfs_rebase: an attended
    roll stopped at the root's conflicts gate (a conflict in etc), the
    daemon killed, then started again: the run aborted (the real
    --abort destroying the clone, as zfs_rebase(8) says), nothing left
    of the new version, the marker let go, the next roll running; and
    the daemon killed between the clone form's done and its placing;
  - a restore's stream cut on real ZFS, the daemon started again:
    whether the partial top keeps -o shtetl:house (Z19's box note says
    a cut whole did not keep -o canmount=noauto); either way the
    marker names it, and the start takes the receive away and destroys
    it, the marker let go.
- Not owed any more: Z24 over libzfs passed in the dev VM on
  2026-11-29 (run.sh at fea28de, the log
  tests/box/results/20261129T214617Z.log): an uncut stream, whole or
  a clone, is born with its -o property, so a restored version keeps
  shtetl:house once its stream lands. Only a cut stream's property is
  still open, the restore half above.

## Commits

9ba8f6e (matrix), 988de9d (the house and its tests), and this
worklog's, with the plan and the tracker; abca7db, d8908be and
54c5059 before they were rebased onto the box's commits of the same
day.
