/*
 * What shtetl asks of the host besides ZFS (m6-outer-space, plan 7.3):
 * the dataset it runs at /, a memory disk, init's reroot and reboot,
 * and whether a jail runs. Two things implement it, chosen at the
 * link: src/fbsd/host.c
 * on FreeBSD, and tests/hostfake.c for the tests, which logs each act
 * to $FAKE_LOG as the programs of tests/bin log theirs. Every act
 * returns 0, or -1 with the refusal reported to E.
 */

#ifndef	SH_HOST_H
#define	SH_HOST_H

#include <stddef.h>
#include <stdint.h>

#include "core/err.h"

/*
 * The dataset mounted at /, the source statfs(2) gives for it, into
 * DS: 0; 1 where / is not ZFS's.
 */
int sh_host_root(char *ds, size_t len, struct sh_err *e);

/*
 * A memory disk of BYTES backed by swap, as mdconfig -a -t swap makes
 * one, its unit into *UNIT: the disk /dev/md<unit>.
 */
int sh_host_md(uint64_t bytes, int *unit, struct sh_err *e);

/* The memory disk UNIT taken away. */
int sh_host_unmd(int unit, struct sh_err *e);

/*
 * init asked to reroot onto the ZFS dataset DS, as reboot -r asks it:
 * vfs.root.mountfrom set to zfs:DS, then init sent SIGEMT; refused,
 * vfs.root.mountfrom as it was.
 */
int sh_host_reroot(const char *ds, struct sh_err *e);

/* init asked to reboot, as reboot(8) asks it: SIGINT, rc.shutdown's. */
int sh_host_reboot(struct sh_err *e);

/*
 * Whether the jail NAME runs, as the kernel says (jail_getid(3),
 * t-facts-houses): 1, or 0.
 */
int sh_host_jail(const char *name);

#endif	/* SH_HOST_H */
