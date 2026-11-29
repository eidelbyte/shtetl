# m5-restore: a kept house version made active again

## What was built

Plan 8.1's restore, tests/MATRIX.md family O. Built in one night with
the owner asleep and the box down, resumed after a usage cutoff with
the coordinator's review.

Since then m5-revert (2026-11-29, Q-R1 ruled) made the restore a
revert: the house frozen on the restored version, its stall replaced;
every newer version of the house destroyed in both spaces at the
prune; the queue reading the run alone again, had() gone. Each
statement below that this changed is marked "(m5-revert: ...)"; the
rest stands as built.

1. `shtetl restore H VERSION` (daemon.c act_restore): VERSION one
   dataset's name of the characters ZFS takes (sh_syn_dataset, no
   "/"), the dataset <lake>/containers/VERSION, the name status and
   beam.log give a version; refused "H: no such house", "no lake
   space", "VERSION: invalid name: why". The reply at once, as
   create's and an unattended roll's; status shows "house H restoring
   STEP".
2. The ask (house.c sh_house_restore): refused as a save is (the house
   not idle), "VERSION: not H's" (the lake's copy's shtetl:house not
   H's, or unset), "VERSION: active", and what ZFS says of a VERSION
   the lake does not hold. Then the house is restoring, "beam" its
   step, and the beam is asked.
3. The beam (beam.c sh_beam_restore, restores): in each look, after
   the copies' streams, each restore asked is planned by the beam's
   own rule the other way, the lake's copy to its place below
   run/containers, found by guid in the run, a parent first. A dataset
   from the foundation is a clone stream onto the run's copy's
   snapshot of its origin's guid, then incrementals; the house's own
   data, whose every snapshot the run holds in the newer version it
   was promoted into, a clone of the run's snapshot of the newest
   (plan()'s new case, "# clone DS" in beam.log); a dataset whose
   history the run holds none of, a full stream. The stream making the
   top carries shtetl:house H as a receive property (sh_zfs_send's new
   props, a5867c1), so the top is H's from its birth; nothing else of
   the lake's is copied. The asker is told at the end of the
   convergence that took it, before the prune: the run's top, or why
   (the top's failure, the look's, or the lake holding no such top).
4. A house version on the run with no create or update snapshot is
   left alone by the beam (parts, bf_part): nothing sent, its copy's
   properties untouched. That is a restore's version until its update
   snapshot, and a roll's new version until its own.
5. The house's job, told (restored): placeholders (each dataset of the
   restored version canmount=off where the active version's of the
   same place is, since a copy is noauto); mount (at its own path, as
   a roll's new version is while it is made); the jail stopped; save
   (the final save on the active version); update (the house's stall
   set on the restored version first, then its update snapshot, -r,
   kind update: the switch; m5-revert: shtetl:stall "frozen" set
   there, whatever the stall was); swap (now one helper with the
   roll's); the
   start (the block from the restored version's update snapshot, jail
   -cm). The end tells the beam, which carries the update snapshot and
   the final save to the lake, and asks the queue.
6. Failures (restore_end, restore_undo): before the update snapshot,
   the beam's failure among them, the old version is started again
   (jail -cm leaves a running jail as it is) and what there is of the
   restored version is destroyed where it is not complete, a version
   the run held and still holds complete only unmounted; no stall, the
   failure said once, "house H: STEP: why". After it, as a roll's: the
   next start finishes the swap.
7. The start (sh_houses_start): a version's place is now the createtxg
   of its newest create or update snapshot (complete() returns it),
   and a version not complete is destroyed as before; tree_destroy
   takes away a receive to resume on a dataset first (sh_zfs_abort),
   one a crash left in a restore's stream.
8. The prune (prune.c): the same order for both spaces' house
   versions; the run's copy of a foundation counts clones in either
   space, as the lake's does (O8).
9. The queue (roll_next): the next foundation version is the oldest on
   the run's copy newer than every one a version of the house in
   either space is a clone of, by guid (had(), the origins of the
   children of both spaces' containers that carry its shtetl:house).
   (m5-revert: gone; the oldest newer than the active version's
   origin, read from the run alone, as before.)

## The questions the issue set, answered

- Which versions: the lake keeps lake.keep (5) arrived copies of each
  house, the run run.keep (2) complete versions, so the lake alone
  holds the older ones; a restore is of those, and as built also of
  the previous version, which the run still holds: the beam has
  nothing to send, one path. The active version is refused (O10).
- What makes a version kept and how VERSION is named: a child of
  <lake>/containers whose shtetl:house is H's, a complete copy (an
  arrived one, its top's snapshot holding shtetl:kind). VERSION is
  its dataset's name, as `shtetl status` ("house H active VERSION")
  and beam.log ("# prune NAME") print it: a person names a dataset,
  nothing parses it; its house is read from shtetl:house.
- What the run needs of the foundation: the run's copy's snapshot of
  the version's origin's guid, the base of every dataset of it that
  came from the foundation. A copy only grows at its new end, so that
  snapshot must never have left the run: hence O8 (Q-R2). The pull
  (sh_beam_pull) is not used: it makes a copy only where the run holds
  none of the foundation, which is never so while the house is there.
- The old active version stays on the run as a previous one, with a
  final save taken at the stop, and the prune counts it as any: with
  run.keep 2 the restored version and it are kept and the one before
  goes (O6). (m5-revert: it, and every version of the house on a
  later foundation version than the restored one's, go from both
  spaces at the prune, whatever the keeps; O6 rewritten.)
- Newest complete: the issue's PROPOSAL, built. The restored version's
  update snapshot is taken after the old one's final save, and the
  start and the prune order versions by that snapshot's createtxg
  (O7). No property marks it.
- Not fighting the beam and the prune: the run owns the restored
  version from its first byte; the lake is the owner of nothing on the
  run. Until its update snapshot the version is not complete, and so
  is its restore's: the beam sends nothing of it and does not make its
  lake copy's properties its (which would have let go the copy's
  shtetl:house and kinds), the prune neither counts nor prunes it but
  counts it as a clone of its foundation version, and the lake keeps
  its copy since the run holds a version of that name. Once complete,
  the beam converges the lake's copy to it: the update snapshot sent,
  the old snapshots' kinds let go (they were never copied to the run),
  arrived at the update snapshot (O5).
- The queue: by the old rule it would roll the restored house straight
  onto the next foundation version, one it has had a version on, a
  name taken on the run or the lake. As built it takes only a
  foundation version newer than every one it has had (O14, Q-R1), so
  the restore holds until a new one arrives. Q-R1 was ruled otherwise
  on 2026-11-29 (plan 18), for m5-revert: the restore destroys every
  newer version of the house on the run and the lake and freezes the
  house, so a later roll is a fresh build and the queue reads the run
  alone.

## Decisions beyond the plan and the issue

- PROPOSAL, the issue's: the restored version made complete and the
  newest by a new update snapshot; with it the O7 order (a house
  version by its newest create or update snapshot's createtxg, not
  its origin's). Plan 8.2 amended, P17 retired.
- Q-R2, ruled as built 2026-11-29: the run's copy keeps every
  foundation version a copy on the lake is a clone of (O8), widening
  the 2026-11-03 ruling. P8 retired; the box's P24 told what O8 keeps
  (build.sh).
- Q-R1: the queue's rule (O14), ruled otherwise 2026-11-29; it holds
  until m5-revert replaces it. (m5-revert: replaced.)
- A version the run holds still is restored, not refused, as the
  dispatch suggested refusing it: the same path, the beam having
  nothing to send. Going back to the previous version is the restore
  most wanted, and refusing it would make the restore wait for the
  next roll to prune it.
- The active version is refused, "VERSION: active" (the coordinator's
  review): restored, a step failing before its update snapshot would
  start its jail and then unmount it under the jail (restore_undo).
- VERSION is one name (the review): a child's name, VERSION/var,
  would pass "not H's" on the shtetl:house it inherits, and the beam
  would restore the child alone. The review said sh_syn_name, as roll
  checks its name; that refuses the "." of every version's name
  (15.1-releng-...), so VERSION is held to sh_syn_dataset, ZFS's
  characters, and no "/".
- A stalled or frozen house is not refused (O11): its stall is set on
  the restored version before the update snapshot, so it holds after
  the switch and a restart. Only `shtetl roll` lifts a stall.
  (m5-revert: every restore sets "frozen" there, a stall it had
  replaced.)
- The transfer runs with the house up; it goes down only from the stop
  to the start, as for a roll. The beam does the transfer, one actor,
  in its own convergences, so a restore never runs beside a look that
  would read it half made.
- A copy whose every snapshot its space holds is a clone of the
  newest held, in every pass of the beam, not only a restore's: the
  m4-beam gotcha (an old version's www, all its snapshots in the newer
  one after a promote) has nothing left of it for the restore, and the
  other passes never meet such a copy (a complete version's datasets
  all hold its create or update snapshot).
- The beam leaves alone any house version on the run not complete, a
  roll's new one under way too: what a timer's convergence could have
  sent of a roll later undone would have stayed on the lake,
  incomplete, which the lake's prune never takes (read, not seen).
- sh_zfs_send takes receive properties (Z24) rather than the beam
  setting shtetl:house after the first stream: as a receive property
  it is there before the data lands, in the fake; see Owed for the
  box.
- The restore replies at once, as create does; its failure is said to
  syslog and H.log. An attended restore was not asked for.

## Verification

- Matrix first (2b6e26a): family O, O1 - O17; Z24; P8, P17 retired.
- make check, 21 programs; gate; xcheck-freebsd; before each commit.
- check_beam O1 - O5 (the restore's streams by guid, the www clone of
  the promoted snapshot, a full stream, the birth property, no kinds
  copied, told before the prune; an incomplete version left alone; the
  convergence after the update snapshot; a run-held version; a top the
  lake lacks; a failing stream). check_prune O6 - O8. check_hroll O2,
  O3, O7, O9 - O15: a run-held and a lake-only version restored, the
  block from the restored version's house.conf (jailconf
  allow.raw_sockets where the active's was allow.mlock), placeholders
  off and not mounted, the start keeping it, the queue holding (also
  with the newer version gone from the run and only its lake copy
  left) and then rolling from it onto a new foundation version, the
  refusals, a crash after the transfer and in a cut stream, the beam's
  failure, a save refused, a swap refused, a frozen house.
  check_daemon O10, O15: the verb's usage and refusals, VERSION/var
  and v@x among them. zcells Z24 (the fake; libzfs owed to run.sh).
- Mutations, each by hand, each caught, each restored:
  1. prune: the run's copy counting the run's clones only (O8);
  2. prune: a version ordered by its first snapshot, where that one is
     complete (O7);
  3. beam: an incomplete top's properties made the copy's (O4);
  4. beam: no clone for a fully held copy (O1: www missing);
  5. beam: the birth property dropped (O1);
  6. house: the queue's reset on a foundation version the house has
     had removed (W tests fail at once: the house rolls onto its own);
  7. house: the queue reading the run only, not the lake (O14, the
     newer version gone from the run);
  8. house: placeholders not set off (O1/O9 lake-only);
  9. house: the stall not carried (O11);
  10. house: the active version not refused (O10);
  11. daemon: VERSION's "/" not refused (O10).
- Owed to the box (m5-box; the box was down): O16, a container rolled
  twice, its first version pruned on the run and restored from the
  lake, on real ZFS; O12's box half, a restore's stream cut on the box
  and the daemon restarted (see Owed); Z24 over libzfs (run.sh); the
  O8 cells of build.sh's P24.

## Gotchas for the next issues

- restore_place reads the placeholders from the active version's
  layout: a placeholder the restored version has and the active does
  not (a dataset the recipe dropped since, or the foundation's tree
  changed between the two versions) stays noauto and is mounted,
  hiding the directories below it. A placeholder's fact is lost on the
  lake, where every copy is noauto. If that comes up, the beam could
  copy canmount=off to the lake's copies, or the placeholder fact
  become a shtetl:* property.
- Snapshot names are by the second: the restore's final save and
  update snapshot are named <date>-save and <date>-update, and a
  promoted www holds the older versions' saves by name. In a fast test
  they meet one taken the same second ("taken"); check_hroll sleeps a
  second where they would. In use they are hours apart.
- A version the lake keeps whose foundation version the run's copy
  lost before O8 (a run pruned by the old rule) would be sent whole,
  a version that is a clone of none, which the queue never rolls (O17,
  deferred: the box's run is made anew for m5-box).
- The restored version's old snapshots carry no shtetl:kind on the run,
  and the beam then lets go of them on the lake: only its update
  snapshots are kinds. Nothing reads a save's kind but the arrival of
  a run version's newest snapshot.
- Restoring a version twice in one second would take its update
  snapshot's name twice; ZFS refuses the second.
- roll_next reads both spaces' containers at every ask of the queue:
  cheap for a host's few houses. (m5-revert: no more; it reads the
  run's copy alone.)

## Owed

- The box (m5-box): O16; O12's box half; Z24 over libzfs.
- A cut stream on the box may not keep its receive properties. Z19's
  box note says a cut whole receive did not keep -o canmount=noauto;
  only the resume set it. a5867c1 says a cut stream leaves nothing the
  house's start cannot attribute; that holds in the fake, which sets
  the properties before it cuts. If the box drops -o shtetl:house the
  same way, a crash mid-stream leaves <run>/containers/V with no
  shtetl:house: sh_houses_start skips it, the prune and the beam
  ignore it, and a retry of that restore is refused on it ("exists" or
  "a receive to resume"). sh_zfs_resume passes no properties either.
  The fix to take if the box shows it: the restore's state in ZFS on
  the house's side, e.g. a property on the active version naming the
  version being restored (set before the beam is asked, let go at the
  switch or the undoing), so the start can abort the receive and
  destroy the partial version whatever its own properties say.
- Nothing for Q-R1 and Q-R2, ruled 2026-11-29 (plan 18); Q-R1's
  change is m5-revert's.

## Commits

2b6e26a (matrix), a5867c1 (sh_zfs_send's properties), e137fae (the
prune's order and O8), 112ff7a (the beam's restore), 349ca32 (the
house and the verb), and this worklog's with the plan, the questions
and the tracker.
