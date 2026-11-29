# m5-revert: a restore is a revert

## What was built

Q-R1 as ruled on 2026-11-29 (plan 18): once a restored version is
active, every newer version of its house is destroyed on the run and
on the lake, the restored version's own data kept as it holds it and
what the newer one gained destroyed with it; the restore freezes the
house; the queue reads the run alone again. tests/MATRIX.md family O,
O2, O6, O7, O9, O11, O14 rewritten and O21 - O31 new. Built on the
mac, the box out of reach.

1. A house's line, in the prune (prune.c line(), past(), stands()).
   A house's versions are a line, each on a later foundation version
   than the one before it, and its active version, the newest complete
   one on the run by the O7 order (the createtxg of its newest create
   or update snapshot), is the line's end. A restore's update snapshot
   makes an older version the end. Where a version stands is the
   createtxg, on the run's copy, of the foundation version it is a
   clone of, found by its origin's guid: one order for both spaces,
   since the two pools count their txgs apart. At the start of the
   houses' pass, before the keeps, every version of a house standing
   past the end goes, whatever run.keep and lake.keep say:
   - the latest first, each by house_prune, the prune's one way of
     taking a house version: every filesystem of its space that is a
     clone of one of its snapshots promoted, then it destroyed,
     children first, "# prune NAME" in beam.log. After a lake-only
     restore the restored version's own data (www) is a clone of the
     newer version's, promoted into it when the restored one was
     pruned (O1); taking the latest first means the restored one's is
     what gets promoted, and nothing about to go is promoted for
     nothing;
   - on the run first, complete versions only: one not complete is a
     roll's or a restore's under way, and a roll's new version, onto
     the next foundation version, stands past the end until its update
     snapshot makes it the end;
   - then on the lake, complete or not (a version the beam had not
     finished sending is not complete there, and would otherwise stay
     for ever, holding the name a later roll makes again), once the
     run holds no version of the name, or the beam would send it back;
   - a refusal, a promote's or a destroy's, stops that house's line in
     that space: said as any refusal of the prune's is (P20), "beam:
     prune: why", and taken up by the next prune from what ZFS shows.
     A run version refused keeps its lake copy, so the beam has nothing
     to send back;
   - an active version that stands nowhere, a clone of nothing the
     run's copy holds (O17's state, unreachable since O8), has no line,
     and nothing is judged by it.
   The keeps then count what the line left (beyond() skips what is
   gone), and versions() now returns a house's versions complete or not
   (pv_txg 0 for one not complete), the keeps skipping those as before.
2. The freeze (house.c restore_update): before the restored version's
   update snapshot, shtetl:stall "frozen" on it, so the switch carries
   it; in memory once the snapshot is taken. "house H stalled frozen"
   after the restore and after a restart; the queue never takes it;
   shtetl roll H lifts it as any stall. A failure before the switch
   leaves the old version's stall as it was.
3. The queue (house.c roll_next): back to the rule before m5-restore,
   read from the run alone: the oldest arrived foundation version on
   the run's copy newer than the active version's origin, by createtxg,
   that the house's ver allows. had(), which read both spaces' versions
   of the house, is gone. After a revert that is the foundation version
   the destroyed version was on, which the run's copy keeps as a later
   one (O8: required and forward), and the roll is a fresh build from
   the restored version's saves under the destroyed version's name.
4. The roll's undo (house.c roll_undo): the new version is destroyed
   where it is not complete. Before its update snapshot a roll's own
   version never is, so for the roll's own this is what it was; a
   complete version at the new version's name is never the roll's but
   one a revert left for the prune (O28, below).

## Decisions beyond the ruling

- PROPOSAL: where the destroy lives: in the prune, as a rule of what
  a space keeps, not in the restore's job. Three reasons. The prune
  runs at the end of a convergence, the one point at which no stream
  of the beam is in flight: a destroy by the house's job could meet a
  send of the same version's snapshots, which the beam may start in
  any convergence while the job waits on the jail's stop, and a
  destroy of a snapshot being sent is refused, or breaks the send. It
  is read from ZFS alone at every convergence: a crash after the
  switch, or between the run's destroys and the lake's, and a refusal
  anywhere, leave a state the next prune finishes from, with nothing
  kept beside ZFS (no marker, no record): the start keeps the restored
  version active by its update snapshot, frozen, the newer versions
  complete and put back unmounted, and the daemon's first convergence
  prunes them. And the lake is the prune's to destroy on in any case.
  The house actor still prunes nothing (8.2).
- PROPOSAL: "newer" is by foundation version: a version past the end
  is one on a later foundation version than the active one's, found by
  the createtxg of the run's copy's snapshot of its origin's guid. The
  O7 order makes the restored version the newest, so it cannot say
  which ones it went back from; the foundation version can, since a
  house only ever rolls forward. Before any revert the two orders
  agree, so the rule takes nothing. Both spaces are placed by the
  run's copy's createtxgs: the lake's own count apart from the run's
  (mutation 9, below).
- PROPOSAL: the lake's copies past the end go complete or not: a copy
  the beam had not finished, left on the lake once the run's version
  is gone, would never complete and never be pruned (the keeps count
  arrived copies only), and would hold the name of the next roll's
  version there.
- Order between the spaces: the run first, as the dispatch asked, so
  the beam never sends a version back to a lake that just lost it; a
  lake copy goes only once the run holds no version of its name,
  which is also the keeps' rule for the lake. The cost is O31, below.
- PROPOSAL: a stall the house had before the restore is replaced by
  "frozen" (O11). A roll's stall was of a roll from the version the
  revert goes back from; a freeze is the same freeze; either way the
  house now waits for shtetl roll H, and "frozen" says why. m5-restore
  carried the old stall over.
- PROPOSAL: the freeze is set before the update snapshot, as
  m5-restore set a carried stall: a crash between the two cannot leave
  the house switched and not frozen. A refusal of the set is a step
  failing before the switch (O13's new case). A run-held version whose
  update snapshot is then refused keeps "frozen" on it as a previous
  version, where nothing reads it (Gotchas).
- PROPOSAL: a roll asked by hand between the switch and the
  convergence's prune (O28) finds its version's name held by the
  version the prune is to take: zfs_rebase refuses it ("replay: exited
  3" in the fake), the house stalls, its jail started again, and the
  undo, destroying only a version not complete, leaves the held one
  whole for the prune; rolled again after the prune it is a fresh
  build. Without the undo's change the undo destroyed that version
  with no promote: whole where the restored version's data was not a
  clone of it, and part way, the restored version's older www
  snapshots with it, where it was. Not built: keeping the restore
  "restoring" until its convergence's prune is over, which would close
  this window in the common case but needs a new ask of the beam, told
  after the prune, and would still leave it open after a crash.
- Deferred, asked (open-questions.md Q-R3, O31): a refusal on the lake
  after the run's destroy, and then shtetl roll H by hand before the
  next prune. The new version takes the name the lake's old copy still
  holds, on the same foundation version, so the line no longer reaches
  that copy, and every stream of the beam to it fails: Q-B1's stall.
  It needs a person's hold or clone on the lake. Ruled the same day
  (plan 18, Q-R3): left to the person, as Q-B1's stalls are ("that's
  not something we're going to solve").
- The queue is m5-queue's rule again, restored as it was before
  349ca32, not rewritten.
- The marker of m5-owned plays no part: the swap lets it go before the
  revert's destroys can come, and the revert's resumption reads the
  line from ZFS, not the marker.
- Plan 9's table gives the house actor "restore" among what it takes,
  which m5-restore left out.

## Verification

- Matrix first (d510128): family O's header and rows, family P's
  rules, family W's undo; Q-R3 asked.
- make check (21 programs), gate, xcheck-freebsd before each commit.
- check_prune: O6, O21, O23 (a run-held restore: V3 and V2 pruned, the
  latest first, in both spaces, whatever the keeps, V3's copy not
  arrived; V1's www as it was; g's later versions kept on the run's
  copy; then a roll's version under way kept); O7 (the order, A gone
  from the lake too); O22 (a lake-only restore: V1's www promoted off
  V2's, holding u1, s1 and its own r, V2's u2 and s2 gone); O23 (every
  lake createtxg older than the run's: placed by the run's); O24 (a
  promote refused, a destroy refused on the run, one on the lake, each
  taken up by the next prune, no lake copy pruned while the run holds
  its name); O25 (the run's part done by hand, the lake's left); O29
  (an active version a clone of nothing: no line).
- check_hroll, the convergence's prune run by the test (pruned(), the
  run keeping 2, the lake 5): O2, O9, O26 (a run-held restore: frozen,
  NEW kept for the prune); O7, O25 (a start before the prune: OLD
  active, frozen, NEW put back); O14, O26 (the queue takes nothing);
  O28 (a roll by hand before the prune: refused by zfs_rebase, NEW
  whole, the marker let go); O21, O23 (the prune: NEW pruned, then its
  copy on the lake); O27, O14 (shtetl roll: a fresh build onto V2,
  --result NEW's name, with a copy of web's on V2 put back on the lake
  changing nothing); O1, O22 (a lake-only restore: OLD's www and
  srv/db promoted off NEW's, four snapshots each, NEW gone); O11 (a
  roll's stall replaced; a failed restore leaving it); O13, O26 (the
  freeze refused: nothing switched, at the next start either).
- Mutations, each by hand, the test run with CHECK made to go on past
  a failure, the file put back from git:
  1. prune: the newer version destroyed by its tree alone, no promote:
     caught, O22 (the destroy refused, the restored www a clone);
  2. prune: the lake before the run, the run's name not waited for:
     caught, O6 (the order), O24 (a lake copy pruned while the run
     refused its version, twice);
  3. prune: the end itself taken as past it: caught at once, P1;
  4. prune: the newer version's clones destroyed with it, as zfs
     destroy -R would, the restored version's own data lost: caught,
     O22, O24;
  5. prune: the lake's copies judged only where complete: caught, O6
     (V3's copy left);
  6. prune: the run's versions judged complete or not: caught, O21
     (the roll's version under way destroyed);
  7. prune: no guard for an active version standing nowhere: caught,
     O29;
  8. prune: the earliest first: caught, O6 (the order), O24 (the
     promote refused on V2 kept V3 too);
  9. prune: each space's copies placed by its own createtxgs: survived
     every test, the fake giving both pools one counter; caught once
     7b0682d's test made every lake createtxg older than the run's;
  10. prune: the run's name not waited for on the lake, the run still
      first: caught, O24;
  11. prune: no stop at a refusal: caught, O24 (in the fake the retry
      of a one-shot refusal succeeds; on the box a refusal that stands
      would spin the prune);
  12. house: m5-restore's queue rule back (had()): caught, O28 (the
      roll before the prune "up to date"), O27 (the lake's copy on V2
      made the roll after it "up to date");
  13. house: no freeze: caught, O9, O14, O25, O26 and more;
  14. house: frozen in memory only: caught, O9 (the property) and
      every restart after a restore;
  15. house: a stall the house had kept, not replaced: caught, O11;
  16. house: the undo destroying a complete version at its name:
      caught, O28;
  17. house: the freeze set after the update snapshot: survived every
      test; caught once 6a83591's test refused the freeze's set.
- Owed to the box (m5-box): O30, see Owed.

## Gotchas for the next issues

- The line is by foundation version. A house that ever moved to
  another foundation (no verb does yet) would have versions whose
  createtxgs on two copies are compared as one order; a verb that
  changes a house's foundation needs the line to say what "later"
  means across them.
- The prune's model is read once, and a promote changes origins it
  does not re-read: after the line promotes the restored version's www
  its pf_origin still names the destroyed version's snapshot. Nothing
  later in the same prune reads it to any effect (the keeps' promotes
  look for clones of an older version; required() finds no foundation
  guid there). A rule added after the line that follows origins should
  read them again or update them.
- The undo's "complete" test is what keeps a roll from destroying a
  version it did not make. A roll's new version must never become
  complete before its update snapshot is taken last (7.2 step 7).
- A run-held restored version whose update snapshot is refused keeps
  shtetl:stall "frozen" as a previous version. Nothing reads a stall
  but on the active version, and it can become active again only by a
  restore, which sets "frozen" anyway.
- check_hroll names snapshots by the second: the O28 roll and the O27
  one each sleep a second so their final saves do not take the name
  of the save before.
- After a revert the run's copy of the foundation keeps the destroyed
  versions' foundation versions, as later ones; the next roll needs
  the first of them.

## Owed

- The box (m5-box), O30: a real revert on real ZFS. What
  tests/box/build.sh would need, after hroll()'s Q19 (s2app on box's
  third version, the run keeping 1 and the lake 2, so the lake alone
  holds s2app's second version):
  1. something written in the jail after Q19's roll (jexec s2app sh -c
     'echo after > /root/after'), and its saved;
  2. shtetl restore s2app <its second version's name>, a lake-only
     restore, then "house s2app stalled frozen", shtetl:stall frozen on
     that version's root, the jail running on it, /root/w16 there and
     /root/after not;
  3. after the convergence: the third version gone from the run and
     then from the lake (has $RC/V and has $LC/V no, beam.log's "#
     prune" line for the run's before the lake's), the lake's copy of
     the second version arrived at the restore's update snapshot, box's
     third version kept on the run's copy, syslog quiet;
  4. shtetl roll s2app </dev/null: "house s2app active <the third
     version's name>", its root a clone of box's copy at the third
     version, /root/after not there (a fresh build from the second
     version's saves), /root/w16 there; the next convergence carries it
     to the lake as a new copy and prunes the second from the run;
  5. for O22 on the box, a container with a dataset of its own
     (datasets { www {} }), which s2app has not: after its restore, its
     www's origin "-" once the prune promoted it, its snapshots to the
     restored version's final save and its own after, and nothing the
     newer version's www gained. Either s2app's recipe gains a www from
     the start, which changes W16's and Q19's cells, or a third
     container rolls twice beside it;
  6. optional, O28: shtetl roll s2app at once after the restore,
     before its convergence is over, refused, the third version left
     for the prune; timing it on the box is not sure.
  What only the box shows: lzc_destroy of a lake copy with a receive
  to resume on it (zfs_ioc_destroy takes a %recv child away first,
  read, not seen), the two pools' createtxgs counted apart (the fake
  shares one counter; 7b0682d's test makes them disagree), and the
  real zfs promote of the restored www.

## Commits

77c4b36 (matrix and Q-R3), 79bf34a (the prune's line), 7606041 (the
line placed by the run's createtxgs, a test), 7235064 (the house: the
freeze, the queue, the undo), 0a3f4ee (the freeze's order, a test),
and 80aa575, this worklog's, with the plan, m5-restore's worklog,
m5-owned's gotcha, docs/configuration.md and the tracker: d510128,
573b27c, 7b0682d, 5a353ce, 6a83591 and 45f9490 before they were
rebased onto the box's commits of the same day.
