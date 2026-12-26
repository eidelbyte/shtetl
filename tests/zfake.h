/*
 * The fake ZFS of the tests: tests/zfake.c implements src/core/zfs.h
 * over pools and filesystems held in memory, refusing in the order the
 * real layer does and in its words (tests/zcells.c holds the two to
 * the same cells), with these calls to set it up and look inside. The
 * memory is shared with the children a test forks, as the kernel's
 * state is.
 */

#ifndef	SH_ZFAKE_H
#define	SH_ZFAKE_H

#include <stdint.h>

/* Everything forgotten. */
void zfake_reset(void);

/* A pool, and its root filesystem of the same name. */
void zfake_pool(const char *pool);

/*
 * The next call of the interface named WHAT ("rollback", "user", ...)
 * fails; zfake_fail_nth, the Nth from now, counting from 1.
 */
void zfake_fail(const char *what);
void zfake_fail_nth(const char *what, int nth);

/*
 * The next stream sh_zfs_send or sh_zfs_resume receives breaks off
 * part way: refused, and left on its target to resume, as a stream cut
 * in a pipe leaves it; zfake_cut_nth, the Nth from now.
 */
void zfake_cut(void);
void zfake_cut_nth(int nth);

/*
 * The pool POOL exported, as far as the calls can tell: nothing in it
 * is there; zfake_import, back as it was.
 */
void zfake_export(const char *pool);
void zfake_import(void);

/*
 * The filesystem DS booted, as the loader and rc.d/zfsbe mount a boot
 * environment (m6-boot-envs): DS mounted at /, and each filesystem
 * below it that is not canmount=off at its path below DS, from /; the
 * files there the host's, none of them the fake's.
 */
void zfake_boot(const char *ds);

/*
 * The filesystem DS made to refer to N bytes, as sh_zfs_sizes reads
 * them; 96 KiB until it is, what an empty one refers to on the box. A
 * filesystem uses what it and those below it refer to, and has left
 * what its pool has free.
 */
void zfake_refer(const char *ds, uint64_t n);

/*
 * The pool POOL's health, size and allocated bytes, as sh_zpool_of
 * reads them, its free what the size leaves: ONLINE, 1 GiB and none
 * until set.
 */
void zfake_pool_space(const char *pool, const char *health, uint64_t size,
    uint64_t alloc);

/*
 * PATH made POOL's last disk, part of its top-level vdev TOP of TYPE;
 * a pool zfake_pool makes has none, one sh_zpool_create makes its
 * device, a disk.
 */
void zfake_pool_disk(const char *pool, int top, const char *type,
    const char *path);

/* The filesystem sh_zpool_bootfs set last, or "". */
const char *zfake_bootfs(void);

/* PROP as set on the filesystem DS itself, native or user; or NULL. */
const char *zfake_local(const char *ds, const char *prop);

/*
 * The fake's data: WORD written into the mounted filesystem DS, as a
 * file would be, and whether DS holds it. A snapshot keeps the words
 * DS held; a rollback puts them back. 0, or -1 when DS is not mounted.
 */
int zfake_put(const char *ds, const char *word);
int zfake_has(const char *ds, const char *word);

/*
 * From now on, for every test after it, the files in a mounted
 * filesystem's directory kept as ZFS keeps them for what reads them: a
 * snapshot of it copies them, not those of a filesystem mounted inside
 * it, into MOUNT/.zfs/snapshot/SNAP; a mountpoint set that moves it
 * moves its directory; unmounted, they are put away in the directory
 * STORE, gone from where it was mounted, and mounted, brought back; a
 * filesystem destroyed takes its away for good. Off until asked: a
 * foundation's tests walk trees in which ZFS hides .zfs. The box holds
 * the real ones (I12, I14, Z20).
 */
void zfake_files(const char *store);

/* The snapshot SNAP's creation made SECONDS earlier. */
void zfake_age(const char *snap, int64_t seconds);

#endif	/* SH_ZFAKE_H */
