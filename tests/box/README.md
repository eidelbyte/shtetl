# The box

shtetl's cells that need FreeBSD and real pools, run on the box:

    git pull
    make freebsd
    sudo sh tests/box/run.sh

It makes its pools on swap-backed memory disks under an altroot, as
the probes do (probes/lib.sh), and destroys them after. It will not
start while a pool of its names exists; `sudo sh tests/box/run.sh
--clean` removes what a crash left.

The log is tests/box/results/<UTC time>.log. Its first line
names the commit it ran at, and its last says "== N ok, M failed".
The script commits and pushes it as the person behind sudo; `SEND=no`
keeps it local. What it sends names neither the box nor its person
(probes/README.md).

What runs:

- make check-freebsd, as the person behind sudo: every unit test on
  this libc and the textproc/libucl port, each program an ok or FAIL
  line of the log.
- family Z (tests/MATRIX.md): build/box_zcheck, tests/zcells.c's
  cells over libzfs, the same cells make check runs over the fake.
- family A: ./shtetl daemon started over a lake pool holding what a
  crash leaves (a version with a file written after it, a first build
  with no version, a stalled foundation), asked for its status, and
  stopped with SIGTERM. It needs a box with no shtetl space marked and
  no shtetl daemon running, and says so otherwise.

M3 and M4 on the box, a real foundation rolled by the daemon (family
R), beamed and pruned (B28, P24), and M5's first container, its jail,
a save and a pkg upgrade (H17, N14, N15, N17, V10):

    git pull
    make freebsd
    sudo sh tests/box/build.sh

It installs shtetl (make install) and starts it with service(8), as rc
would, on the pool s2box: a sparse file in IMGDIR (/var/tmp), imported
with an altroot beside it for the run and exported after, so it is
gone from the box between runs and run.sh never meets its spaces. The
pool keeps zbuild's checkout and the obj cache from run to run, so
only the first build takes hours; each run destroys what the last
made, the foundation box, its copy on the run, the house stand-ins and
the containers s2web and s2app, and writes zconfig anew, the run keeping 1
version of a house and the lake 2. It asks shtetl roll and shtetl pkg
as a person does, waits on shtetl status, and reads what came of each
from ZFS and the head. Between the rolls it does what M5's houses
will: box pulled to the run by hand at its first version, and
versions S1 - S3 of a house stand-in cloned on box's copy, one with
8 MiB in it, whose stream to the lake it cuts; the daemon's beam
carries the rest and resumes the cut, and its prune keeps what each
space needs. After the rolls it asks shtetl create s2web --on box,
and reads the jail the daemon made: its path and devfs, jexec and
pkg -j into it; it asks shtetl save s2web and shtetl pkg s2web, which
upgrades the container's own package, jq, and reads both snapshots
and the save on the lake; it stops and starts the daemon around the
running jail, and removes the jail from its block. Then it makes
s2app, with no package of its own, on the same version, pkg-rolls box
and lets the beam carry the new version to the run, and asks shtetl
roll s2app twice: with a command piece that fails in the chroot, which
must leave s2app stalled on its old version, the new one destroyed and
its devfs released; then without it, which must carry what the
container wrote onto the new version by the real zfs_rebase, installed
where the daemon's PATH finds it. Then it pkg-rolls box once more,
and s2app must roll onto the new version by itself, the daemon asking
it when the beam's convergence ends.

Then M5's box run (m5-box). s2app's create wrote 3 GiB and a line of
master.passwd, so a stream of its versions is long and its etc can
conflict. A revert: s2app's second version, which the lake alone holds
by then, restored with shtetl restore, the daemon stopped while the
restore's first stream is under way and started again, which must take
the partial version away; then restored again, which must freeze s2app
on it and, at the convergence, destroy the third version on the run and
then the lake, keeping what the second's www held; then shtetl roll
s2app, a fresh build. Then two update rolls of box, each changing a
line of master.passwd by a command piece: s2app rolled onto the first
by itself, master.passwd merged and pwd.db remade by pwd_mkdb, its
derivation; frozen through the second; then rolled onto it from a tmux
pane of a server of its own, the person's terminal, where the picker
opens at the root's conflicts gate. The daemon is stopped there and
started again, and the queue's roll must stall on the same conflict;
then rolled from the pane again, the picker answered with f and w, and
the pane read for zfs_rebase's advice, which must not be there. Each of
s2app's rolls is timed, the time its jail was down. The other rolls
are asked from no terminal, so none of them waits on a person.

Real jails run on the box for that
time; they and their blocks in /etc/jail.conf.d are taken away before
the pool is exported, on every way out. The log is
tests/box/results/build-<UTC time>.log, sent as run.sh's is, with the
run's lines of /var/log/daemon.log and of beam.log at its end. BRANCH,
GITURL, IMGDIR and SIZE change what it builds and where; `sudo sh
tests/box/build.sh --clean` takes the pool and its file away, the
kept build with them.

By hand, once (tests/MATRIX.md D18), the rc script:

    sudo make install
    sudo service shtetl onestart
    sudo shtetl status
    sudo service shtetl onestatus
    sudo service shtetl onestop

status prints the spaces this box has marked (none is fine); onestatus
names the pid in /var/run/shtetl.pid; after onestop both
/var/run/shtetl.sock and the process are gone. `sudo rm
/usr/local/sbin/shtetl /usr/local/etc/rc.d/shtetl` takes it away again.

`make freebsd` links the textproc/libucl port (`pkg install libucl`),
since base's libucl is private, and `make check-freebsd` runs every
unit test with it, the configuration language's against that libucl.
It needs a FreeBSD source tree for the OpenZFS headers,
/usr/src unless FREEBSD_SRC says otherwise. On the mac, `make xcheck`
(with FREEBSD_SRC set) compiles the FreeBSD sources against such a
tree for a syntax check before the box sees them.

## The dev VM: the box tests driven over ssh

tests/box/devvm.sh makes shtetl-dev, a VM on the box for driving these
tests from another machine over ssh without a person at the box:
FreeBSD's own ZFS VM image of the box's release under bhyve, as
probes/vm.sh makes its scratch VM, but bridged to the box's network,
with sshd taking keys only and one user, claude, with sudo and no
password. Inside it root is the VM's own, with pools, memory disks and
jails of its own, which is what run.sh and build.sh need; the box's
pools and jails are out of its reach. 16G of memory, 4 CPUs and a
160G sparse disk by default (build.sh's pool file is 80G of it).

On the machine that will drive it, a key of its own:

    ssh-keygen -t ed25519 -N '' -C claude@shtetl-dev -f ~/.ssh/shtetl-dev
    scp ~/.ssh/shtetl-dev.pub box:/tmp/

On the box, once, the UEFI firmware, then the VM made and booted; a
free address on the box's network outside its DHCP range, or DEV_ADDR
left out for DHCP:

    sudo pkg install bhyve-firmware
    sudo env DEV_ADDR=192.168.1.50/24 sh tests/box/devvm.sh make /tmp/shtetl-dev.pub
    sudo sh tests/box/devvm.sh run

run leaves its console on the terminal. The first boot grows the disk
to its size; then root logs in there with no password (only there:
sshd takes neither root nor passwords), `ifconfig vtnet0` shows the
address where DHCP gave it, and ~. leaves the console with the VM
running on. From the driving machine:

    ssh -i ~/.ssh/shtetl-dev claude@192.168.1.50 sudo zpool list

lists the VM's own zroot. What the tests need is set up from there over
ssh: /usr/src from the release's src.txz (make freebsd's OpenZFS
headers), the shtetl and zfs_rebase_tool checkouts pushed to it, and
zfs_rebase built and installed with its picker; run.sh and build.sh
then run in it with SEND=no, their logs copied back and committed from
the driving machine, since the VM holds no key to push with. tmux is
there for the attended roll's picker. The VM's tap joins the bridge
shtetl0, which the first VM booted on the box makes with the box's
interface in it and leaves made, since an interface is a member of one
bridge at most and shtetl-sys shares it. A wireless interface cannot
be bridged: NIC names another. `sudo sh tests/box/devvm.sh stop` powers
it off; `destroy`, then `make`, makes it anew.

The VM does not come back by itself when the box restarts.

    sudo sh tests/box/devvm.sh up

boots it as run does but in the background, and returns once its sshd
answers on DEV_ADDR (192.168.1.50 where unset), or says why not. What
the restart left of the last boot, a stale pid file and the name of a
tap that is gone, is cleared first, and it refuses to
boot while the VM's disk is open on the box (its pool imported, or the
disk attached as a memory disk). To have it come back by itself, one
line in /etc/crontab, devvm.sh by its whole path:

    @reboot  root  sh /path/to/shtetl/tests/box/devvm.sh up

## The systems' VM: m6-vm

m6-vm reboots its machine many times, into a system's versions through
outer space and for real, and a roll that fails must come back up on
the old version. Its machine's zroot becomes a shtetl run, since a
system's versions must live on the pool the loader boots. So it is a
VM of its own, shtetl-sys, and shtetl-dev stays the box.
tests/box/sysvm.sh makes and runs it as devvm.sh makes and runs
shtetl-dev: the same image, firmware, memory, disk, user and packages,
under its own name, MAC and address, 192.168.1.51/24 where DEV_ADDR
gives none. Its console is where the loader lists the boot
environments, to boot an older version by hand. On the box, with the
same key as shtetl-dev's:

    sudo sh tests/box/sysvm.sh make /tmp/shtetl-dev.pub
    sudo sh tests/box/sysvm.sh run

and from the driving machine, once its first boot has grown its disk:

    ssh -i ~/.ssh/shtetl-dev claude@192.168.1.51 sudo zpool list

The rest is set up over ssh as for shtetl-dev, and the run itself is
tests/vm/run.sh (tests/vm/README.md). Both VMs take 16G of memory by
default; VM_MEM=8G, which P4's outer space fitted in, makes it smaller
where the box has too little to spare.
