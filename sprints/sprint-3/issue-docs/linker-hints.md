# linker.hints is the newest of the kernel's files

golem's first starts on the metal, 2027-01-01, said "KLD
'/boot/kernel/ng_hci.ko' is newer than the linker.hints file", and the
same of ng_btsocket.ko.

## Why

installkernel fills a scratch directory and runs kldxref(8) there last,
so its hints are the newest file. The sync into the head copies file by
file in the directory's order and keeps no times, so a module copied
after the hints is newer than they are. What the hints say is right, and
the kernel only warns (sys/kern/kern_linker.c, linker_hints_lookup).

Keeping the files' times would not do. On an update hints that are alike
are left as they were, with the time of an earlier roll, and a module
that changed is newer whatever time it keeps.

## What was changed

- install.c: after the sync, boot/kernel/linker.hints is given the time
  it is then, whether it was copied or left. A kernel with no hints has
  nothing to do.
- install.h said a copy keeps its times, which it never did.

A head made before this is right from its next roll on, and what was
made from it from its own next one.

## Verified

On the Mac: make check, the gate, the FreeBSD cross-check; K20, which
fails without the change. Owed: a roll on FreeBSD, and a start on what
it made with no such warning.
