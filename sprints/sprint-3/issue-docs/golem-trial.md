# golem tried on shtetl-sys

golem's real recipe, from shtetl-recipes, made and booted on the VM
before it goes on the metal. A second recipe, `golemvm`, imports it and
adds only the VM's network card and a way back to the VM's own system.
It is not kept.

## What was done, on 2026-12-28

1. On the VM's 15.1, `shtetl roll base`: FreeBSD 15.2 with the seven
   boot patches, in an hour and a half.
2. `shtetl create golemvm --on base`, its two answers from a pipe. A
   15.2 system made on a 15.1 kernel, as KIDON will make it.
3. `shtetl activate golemvm`. 38 seconds later root was logged in over
   ssh, with the key given to the quiz. The patched loader started it,
   from the EFI partition, which golem's fstab does not name: shtetl
   mounts it itself. ntpd, sshd, pkg and git run.
4. On golem, `shtetl create workspace --on base`: a container with its
   own address, no IPv6, its user, key, shell and doas.
5. On golem, `shtetl roll base`: three minutes, since nothing had
   changed. The workspace moved onto it by itself.
6. `shtetl roll golemvm`: through outer space and up again in 37
   seconds, on the new version, a file written by hand still there.

## Changed for it

- common/host gives an fstab with nothing in it. Without the file, rc
  complains at every start.
- The workspace turns IPv6 off. Else its sshd would answer on the
  machine's own IPv6 addresses wherever the machine's did not.

## To know on the metal

- The machine that makes golem needs shtetl's checkout, built, at
  /root/shtetl, and zfs_rebase with its picker in /usr/local/sbin.
- golem has no checkout of shtetl. Its updates carry the shtetl that is
  installed along; a newer one is cloned, built and installed by hand.
- A container whose address cannot reach a name server answers ssh
  slowly, after half a minute: sshd looks the client's name up first.
  The trial's address, 10.99.0.2, had no way back from the LAN.
- shtetl.conf on golem: `jail { interface: rge0 }`, for the workspace.

## Not tried

- rge0, the encrypted disks and the loader on its own stick: the VM has
  none of them. The loader patches were tried with geli on whole disks
  before, on this VM.
