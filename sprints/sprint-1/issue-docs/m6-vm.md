# m6-vm: the systems' run on a VM, across five boots

## What was built

1. tests/box/sysvm.sh makes the VM shtetl-sys on KIDON, as devvm.sh
   makes shtetl-dev, under its own name, MAC and address
   (192.168.1.51/24). devvm.sh takes its name and MAC from DEV_NAME
   and DEV_MAC.
2. Both VMs share one bridge, shtetl0, since an interface is a member
   of one bridge at most. The first VM's run makes it and adds the
   NIC, each VM adds its own tap, and the bridge is left made
   (7be94d4). sysvm.sh's first run had been refused, re0 being a
   member of shtetl-dev's bridge already.
3. tests/vm/run.sh runs the systems on shtetl-sys in five stages, one
   per boot (3957cc4). Each stage reads its number from s2vm:stage on
   zroot/s2vm and appends its lines to one log in tests/vm/results.
   - Stage 1, on the image's root: the four spaces in zroot/s2vm, the
     daemon started, box rolled, the system s2sys created on it (SY1,
     SY2) and `shtetl activate s2sys` asked (OS4).
   - Stage 2, on s2sys's first version: the boot and the outer space it
     came through checked (OS4, OS11 to OS14, OS20), a marker written,
     box's packages rolled, and s2sys rolled through outer space (OS1).
   - Stage 3, on the second version: the new version, the replayed
     marker, the save and the outerspace snapshot's prune checked (OS1,
     OS14, OS19); then a step that fails added to s2sys's recipe, and a
     roll asked (OS8).
   - Stage 4, still on the second version: the stall, the notifier and
     the failed version taken away checked (OS8); bootfs set back to the
     image's root, and a reboot.
   - Stage 5, on the image's root: the versions unmounted (OS12, SY5),
     and the run's count.
4. A wait in run.sh for a foundation's line in the status spun forever
   when box's first roll failed, since a failed first roll leaves no
   line. It now ends there (a25ae95).
5. tests/vm/README.md says what the machine needs, what each stage
   does and checks, and how to get back by the console.

## Decisions

- The four spaces are in zroot/s2vm, on the pool the machine boots
  from, since the loader boots a system only from that pool. PROPOSAL.
- box is built on shtetl-sys from releng/15.1 of git.freebsd.org.
- pkg, libucl and sudo are in box's packages, so that s2sys's recipe
  holds only what is this machine's. A system needs pkg because
  shtetl runs it for a foundation's packages (finding 6). PROPOSAL.
- s2sys's recipe copies the machine's settings into each version, so
  that each version boots as shtetl-sys: rc.conf, loader.conf, fstab,
  hostid, resolv.conf, the users, sshd's settings and host keys, and
  sudoers. It installs shtetl, zfs_rebase with its picker, and the
  hook (Q-Y4). PROPOSAL.
- The hook is an rc script, s2vmouter, in the image's root and in each
  version. It writes what it finds in outer space to
  /var/log/s2vm-outer.log, so that the next stage can check it.
- The failing roll is made by a commands piece that exits 1.
- outer.wait is 600 seconds. A start that fails in outer space leaves
  ten minutes to look around over ssh before the reboot. PROPOSAL.
- The run goes back to the image's root at its end by setting bootfs
  by hand, since the image's root is no house's. PROPOSAL.

## Findings

1. The first attempt's fetch of releng/15.1 was refused by
   git.freebsd.org with HTTP 504 after five minutes, while the server
   packed the branch's whole history. The second attempt fetched it in
   three minutes. The run keeps the default remote, and GITURL can
   point at GitHub's mirror if it happens again.
2. After that failed first fetch, the roll's reset of the build
   checkout to HEAD failed as well, since the checkout had no commit
   yet, and box.log said "zbuild not reset". Nothing is blocked by it,
   since the next roll begins with git init and a fetch. I left it.
3. The second attempt's activation failed at outer space's entry,
   before any reroot: "zroot/ROOT/default@...-outerspace: Interrupted
   system call". libzfs's zpool_create enables no feature, unlike
   zpool(8)'s create, so outer space's pool on the memory disk refused
   the root's stream with ENOTSUP (dmu_recv.c). A probe on shtetl-sys
   showed it by hand: zfs receive into a pool made with -d said "pool
   must be upgraded to receive this stream". Fixed in m6-outer-space
   (576d24c), with a Z26 row that fails over libzfs on the old code and
   passes on the fix.
4. That failure was named by the sender, wrongly. dmu_send.c gives a
   failed write inside its main loop as EINTR, not as the write's own
   EPIPE, and zz_stream names the sender's error whenever it is not
   EPIPE, ahead of the receiver's. So every refusal at a receive's
   start, other than the three zz_stream names itself (ENODEV, EEXIST,
   ETXTBSY), is said as the sender's "Interrupted system call". Taking
   the sender's EINTR as its EPIPE would name the receiver's reason.
   That is a new condition, so I asked, and the author agreed on
   2026-12-25. It is built in m6-outer-space (182c5ee), with a Z14 row:
   a whole stream longer than a pipe holds, sent onto no parent, is
   refused with the receiver's "No such file or directory", as the fake
   said already. Over libzfs on shtetl-dev the row failed on the old
   code (119 ok) and passes on the fix (120 ok).
5. A failed activation stalls nothing and tells no notifier. Only
   syslog and the house's log say it, and the status says the house is
   active. That is as plan 7.3 rules, where only a roll's failure
   stalls S, so I left it.
6. The third attempt's roll of s2sys through outer space stalled at
   its replay with one conflict, /var/db/pkg/local.sqlite. shtetl runs
   `pkg -c HEAD` for a foundation's packages, and s2sys's first version
   had no pkg of its own, since box's packages had been installed into
   box from outside. So at box's pkg roll, pkg(7) bootstrapped pkg
   onto the running root: pkg-2.9.2 appeared in its /usr/local, and its
   pkg database changed. The pkg roll changed box's database as well,
   and the replay met both. zfs diff of each side showed it, since the
   abort had taken the resolution away. The run's mistake was mine:
   box's recipe now has pkg among its packages (df97886). The comment
   and the README had said a system's own packages would meet box's in
   conflict, which was wrong, since a version's packages are installed
   before its snapshot.
7. The docs say nothing of what a system's recipe must give the
   machine: shtetl itself (Q-Y4), and with it pkg, libucl and
   zfs_rebase. Finding 6 is what happens without pkg. The author asked
   for it under whichever issue fits, and it is in docs/configuration.md
   section 1 under m6-boot-envs (afeae55), with an example recipe that
   shtetl reads as given.
8. The failure's path through outer space was right in every part.
   The daemon in outer space asked the roll, the replay failed, the new
   version was taken away, s2sys was stalled with "replay: exited 1",
   the notifier was told, bootfs was set back to the first version,
   and the machine came up on it.
9. Stage 3 took s2sys's active version as the one it wanted. After a
   roll that failed, it would have passed the boot and asked the next
   roll. It now ends where the active version is not the new one
   (df97886).
10. The fourth attempt's one failure was the run's own. After the
    failing roll, the status gives s2sys two lines, its stall and the
    version it has queued, box's next one, and run.sh's settled took
    both, so OS8's check read two lines where it wanted one. The stall
    line was right, s2vm-fail's, as the failure's own words show.
    settled now takes the house's state and leaves its queued line
    out.
11. Stage 4's shutdown wrote its wall message into the log, two bells
    and carriage returns among it, which the gate refuses. Its output
    now goes to /dev/null, and those bytes are taken out of the logs
    of attempts 4 and 5. Since stage 4's other lines stay as they ran,
    no run was asked again for it.

## Verification

The run passed on its fifth attempt, 50 ok and none failed, on
2026-12-25. The attempts' logs are kept on shtetl-sys in ~/attempts,
and those of attempts 2 to 5 in tests/vm/results.

1. 2026-12-24 22:50Z, at 3957cc4: stage 1 waited forever after box's
   fetch failed (findings 1 and 2), since the wait fixed in a25ae95 had
   not reached shtetl-sys. I stopped it.
2. 2026-12-25 01:14Z, at a25ae95: stage 1 gave 7 ok and 1 failed, OS4
   the reroot (finding 3), in tests/vm/results/20261225T011401Z.log.
   box was built in 53 minutes.
3. 2026-12-25 02:59Z, at 576d24c: stages 1 and 2 gave 20 ok and none
   failed, in tests/vm/results/20261225T025900Z.log. box was built in
   54 minutes. The activation went through outer space, and the machine
   came up on s2sys's first version at 03:56Z, outer space's record and
   copy as they should be (OS4, OS8, OS11, OS12, OS14, OS20, SY1).
   Stage 2's roll stalled in outer space (finding 6), and the machine
   came back up on the first version. I did not run stage 3, so the
   log has no count of its own.
4. 2026-12-25 04:19Z, at df97886: all five stages ran, 49 ok and 1
   failed, in tests/vm/results/20261225T041941Z.log. box was built in
   54 minutes, and stages 2 to 5 took six minutes together.
   - The activation went through outer space and the machine came up
     on s2sys's first version at 05:14Z.
   - Stage 2's roll went through outer space, its replay clean, and
     the machine came up on the second version at 05:16Z, made on
     box's next version, with the marker carried over and the
     outerspace snapshot pruned from both spaces (OS1, OS11, OS14,
     OS19, SY12).
   - Stage 3's roll, with a piece that fails, stalled s2sys in outer
     space, took the new version away, told the notifier, and the
     machine came back up on the second version at 05:18Z (OS8).
   - Stage 5 found the machine back on the image's root and s2sys's
     versions unmounted (OS12, SY5).
   The one failure was OS8's check of the stall line, the run's own
   fault (finding 10).
5. 2026-12-25 05:21Z, at 70737c7: all five stages ran, 50 ok and none
   failed, in tests/vm/results/20261225T052154Z.log. box was built in
   54 minutes, and stages 2 to 5 took eight minutes together. The
   activation went through outer space, and the machine came up on
   s2sys's first version at 06:17Z. The roll came up on the second
   version at 06:21Z, and the failing roll stalled s2sys and came back
   up on it at 06:23Z. Stage 5 found the machine on the image's root at
   06:24Z. The cells run are SY1, SY2, SY5 and SY12, and OS1, OS4,
   OS8, OS11, OS12, OS14, OS19 and OS20.

OS13, a crash or a power loss in outer space, is m6-vm's by reading,
since the run cuts no power. I read it in the code at 70737c7.
- bootfs is set in one place, outer_next in daemon.c, once the act is
  over (OS8). A machine cut before then boots bootfs as it was: for a
  roll, S's active version; for an activation, the root the host ran,
  which SY2 found left alone.
- The reroot's vfs.root.mountfrom is set by kenv(2) in sh_host_reroot
  (host.c), in the kernel's memory, and the loader sets it afresh.
- The memory pool is made with cachefile=none on a swap-backed disk,
  so no boot imports it, and the record on its root goes with it.
  sh_outer_find reads the record at `/` alone, so the daemon that
  starts on the disk pool's version finds none and starts as usual.
- The act in outer space is the roll or restore of a system the host
  does not run (SY9, SY13), the same code whose cuts families W and O
  check in tests/check_hroll.c (W13 and H14, a cut swap), on the
  disk pool where the next start finds what it left.
- The outerspace snapshot a cut leaves on the disk pool's version is
  left out of the replay and pruned once a save follows (OS19).

## Commits

- 6a8186a m6-vm: tests/box/sysvm.sh, the VM that m6-vm reboots
- 7be94d4 m6-vm: one bridge, shtetl0, that both VMs share
- 3957cc4 m6-vm: tests/vm/run.sh, the systems' run across five boots
- a25ae95 m6-vm: run.sh's wait ends where box's first roll leaves no
  line
- 576d24c m6-outer-space: outer space's pool made with every feature
  (finding 3)
- df97886 m6-vm: pkg among box's packages, and stage 3 ends on a
  failed roll
- 182c5ee m6-outer-space: a receiver's refusal named, not the sender's
  EINTR (finding 4)
- afeae55 m6-boot-envs: what a system's recipe gives the machine, in
  the docs (finding 7)
- 70737c7 m6-vm: settled takes a house's state, not its queued line
- 386a0b7 m6-vm: shutdown's wall message kept out of the run's log
- the run's logs, attempts 2 to 5: tests/vm/results, the last 50 ok
  and none failed at 70737c7
