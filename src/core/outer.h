/*
 * Outer space (m6-outer-space; plan 7.3, ruled 2026-10-15, probe P4;
 * ruled 2026-12-24, Q-O1 to Q-O5): the system the host runs stopped by
 * a reroot onto a copy of its root held in memory, where an act asked
 * of it runs as on a system the host does not run, then a real reboot
 * into whatever bootfs names. The copy is the pool SH_OUTER_POOL, on a
 * swap-backed memory disk with no cache file, so that nothing of it
 * outlives the reboot; its root, SH_OUTER_ROOT, holds the act's
 * record, which the daemon that starts there reads (sh_outer_find).
 */

#ifndef	SH_OUTER_H
#define	SH_OUTER_H

#include "core/err.h"
#include "core/zfs.h"

#define	SH_OUTER_POOL	"shtetl-outer"
#define	SH_OUTER_ROOT	SH_OUTER_POOL "/root"

/* The record of outer space's act, each value "" where none is set. */
struct sh_outer {
	char	*so_act;	/* shtetl:act: roll, restore or activate */
	char	*so_house;	/* shtetl:act-house, the house asked */
	char	*so_version;	/* shtetl:act-version, a restore's */
	char	*so_from;	/* shtetl:act-from, the dataset copied */
};

/*
 * Outer space entered for the act ACT of the house HOUSE, VERSION a
 * restore's, else NULL: the tree of the dataset at /, it and every
 * filesystem below it, snapshotted at once, <date>-outerspace with
 * shtetl:kind outerspace (Q-O5); a swap-backed memory disk of twice
 * the tree's referenced bytes, rounded up to a GiB; SH_OUTER_POOL made
 * on it, its root canmount=off; each filesystem of the tree sent whole
 * to its place below SH_OUTER_ROOT, canmount noauto as every copy is,
 * or off where its own is off, so that rc.d/zfsbe mounts the copy as
 * it mounts any boot environment; the record set on SH_OUTER_ROOT, with
 * shtetl:act-from the dataset copied; then init asked to reroot onto
 * SH_OUTER_ROOT. The snapshot is kept on a house's root, which the beam
 * carries and the prune takes once a save follows it; on a root no
 * house owns, with no shtetl:house, it is destroyed once the copy is
 * made or has failed. A step refused takes away the pool and the disk
 * it made. Refused, said to E: "/: not ZFS's"; what ZFS and the host
 * say. Long: a forked step's.
 */
int sh_outer_enter(struct sh_zfs *z, const char *act, const char *house,
    const char *version, struct sh_err *e);

/*
 * Whether the host runs in outer space: 0, the record read into *O
 * from the dataset at /; 1 where / is not ZFS's or holds no shtetl:act.
 * Refused, said to E: what ZFS says.
 */
int sh_outer_find(struct sh_zfs *z, struct sh_outer *o, struct sh_err *e);
void sh_outer_free(struct sh_outer *o);

#endif	/* SH_OUTER_H */
