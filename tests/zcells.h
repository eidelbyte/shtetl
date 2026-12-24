/*
 * Family Z of tests/MATRIX.md: the cells of the ZFS layer, written once
 * and run twice, over the fake by tests/check_zfs.c in make check and
 * over libzfs on real pools by tests/box/zcheck.c, so that the fake
 * cannot disagree with the box unseen. A refusal is read by its words,
 * "NAME: why", as a person would read it.
 */

#ifndef	SH_ZCELLS_H
#define	SH_ZCELLS_H

#include <stdio.h>

/*
 * The driver's: WORD written into the mounted filesystem DS, as a
 * file; and whether DS holds it, 1 or 0. Either -1 when DS is not
 * mounted.
 */
extern int (*zc_put)(const char *ds, const char *word);
extern int (*zc_has)(const char *ds, const char *word);

/*
 * The driver's, for the streams: enough data written into the mounted
 * filesystem DS that a stream of it can be cut; and the stream of SNAP
 * (from FROM, onto a clone of ORIGIN, as sh_zfs_send takes them) cut
 * part way into TO, left to resume. 0, or -1.
 */
extern int (*zc_fill)(const char *ds);
extern int (*zc_cut)(const char *snap, const char *from, const char *to,
    const char *origin);

/*
 * The driver's: the property PROP as set on DS itself, native or
 * user, or NULL; looked at apart from the layer, which reads no native
 * property it does not need.
 */
extern const char *(*zc_local)(const char *ds, const char *prop);

/*
 * The driver's, for the pools: a pool's name, ZC_POOL, no pool of the
 * system's, and the device, ZC_DEV, the cells make it on and destroy
 * again; the fake makes it on nothing.
 */
extern const char *zc_pool;
extern const char *zc_dev;

/*
 * The cells, under TOP, an empty filesystem with no mountpoint of its
 * own to inherit, each printed to OUT as "ok   Zn what" or "FAIL Zn
 * what". Nothing else on the system may set the user property
 * shtetl:zcheck. Returns how many failed.
 */
int zcells(FILE *out, const char *top);

#endif	/* SH_ZCELLS_H */
