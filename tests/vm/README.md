# The VM run: systems booted through outer space (m6-vm)

tests/vm/run.sh runs M6 on shtetl-sys, the VM that tests/box/sysvm.sh
makes (tests/box/README.md). Its zroot holds shtetl's spaces, since a
system's versions must be on the pool the loader boots. The run makes
a system, s2sys, on the foundation box, and activates it from the
image's own root, zroot/ROOT/default, which no house owns. It then
rolls s2sys through outer space onto box's next version, and rolls it
once more with a commands piece that fails, so that the machine comes
back up on the version it had. The cells it checks are the ones in
tests/MATRIX.md whose disposition names m6-vm.

What the machine needs first, set up over ssh as for shtetl-dev:

- /usr/src from the release's src.txz, for make freebsd's OpenZFS
  headers;
- the shtetl checkout under /home, which every root the run boots
  mounts, since the log must outlive them;
- zfs_rebase and zfs_rebase-picker in /usr/local/sbin, since each of
  s2sys's versions is given a copy of them.

Then, from the checkout:

    make freebsd
    sudo sh tests/vm/run.sh

Each act that reboots ends the process that asked it, so the run has
five stages. Each time it is run, the script finds the next stage from
ZFS (s2vm:stage on zroot/s2vm), runs it in the background, and says
where its log is. Once the machine is up again, run it again.

1. On the image's root, it makes the spaces in zroot, or takes away
   what the last run made but zbuild. It writes zconfig anew, installs
   shtetl, and starts it with service(8), as rc starts it. It rolls
   box, which takes hours the first time, creates s2sys on it, and asks
   `shtetl activate s2sys`.
2. On s2sys's first version, it checks the reboots, writes a file in
   the version, has box pkg-rolled, and asks `shtetl roll s2sys`.
3. On the second version, it checks the reboots again and that the
   file was carried over. It gives s2sys's recipe a piece that fails,
   has box pkg-rolled, and asks `shtetl roll s2sys` again.
4. Back on the second version, it checks the failure. Then it sets
   bootfs back to the image's root, as a person would, and reboots.
5. On the image's root, it ends the run.

A stage that finds the machine on another root than it wants, or an
act refused, ends the run there. The next run begins at stage 1, which
wants the image's root booted and bootfs set to it.

The log is tests/vm/results/<UTC time of stage 1>.log. Each stage's
lines follow the last stage's, and the run's last line is "== N ok, M
failed". Outer space has no stage of its own. An rc script that the
run installs, s2vmouter, is copied with each root, and in outer space
it writes the mounts, the record and vfs.root.mountfrom to
/var/log/s2vm-outer.log, which the next stage reads. shtetl.conf gives
`outer.wait = 600`, so that where shtetl cannot start in outer space,
there are ten minutes to look around over ssh before the machine
reboots onto the version it had.

The system's recipe, systems/s2sys.conf, gives a version what this
machine needs to boot as itself and run shtetl, as ruled on
2026-12-24 (Q-Y4). Its commands-external pieces copy the machine's
rc.conf, loader.conf, fstab, hostid, resolv.conf, users, ssh keys and
sudoers from the root it runs, and install shtetl, zfs_rebase and
s2vmouter. box's recipe is the M3 foundation's, with pkg, libucl and
sudo among its packages. A system needs pkg because shtetl runs it
for a foundation's packages. On a root without it, pkg(7) installs it
onto the running root at the first package step, and the next roll's
replay meets that change to pkg's database as a conflict, as the run
of 2026-12-25 found.

If a version does not come up, the console is on the box, `sudo sh
tests/box/sysvm.sh console`. Booting zroot/ROOT/default from the
loader and setting bootfs back to it puts the machine where stage 1
wants it.

`sudo sh tests/vm/run.sh --clean` takes away everything the runs made,
zbuild too, with the image's root booted.
