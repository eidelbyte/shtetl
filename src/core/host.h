/*
 * What shtetl asks of the host besides ZFS (m6-outer-space, plan 7.3):
 * the dataset it runs at /, a memory disk, init's reroot and reboot,
 * whether a jail runs, and the firmware's variables and the partition
 * it starts loaders from (t-loader). Two things implement it, chosen at
 * the link: src/fbsd/host.c on FreeBSD, and tests/hostfake.c for the
 * tests, which logs each act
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

#define	SH_EFI_MAX	4096	/* a variable's bytes, at most */

/* The EFI system partition the machine was started from. */
struct sh_esp {
	char	es_dev[256];	/* its provider, "nda0p1" */
	char	es_at[1024];	/* where it is mounted */
	char	es_file[1024];	/* the loader started, "/EFI/x.efi" on it */
	int	es_ours;	/* mounted by sh_host_esp */
};

/*
 * The partition and file FreeBSD's loader says it was started from, into
 * *P, mounted at /boot/efi where it is mounted nowhere: 0; 1 where no
 * such loader started the machine, or not under UEFI.
 */
int sh_host_esp(struct sh_esp *p, struct sh_err *e);

/* P unmounted where sh_host_esp mounted it. */
void sh_host_esp_done(const struct sh_esp *p, struct sh_err *e);

/*
 * The firmware's variable NAME, one of UEFI's own, into BUF, its bytes
 * into *LEN, BUF's size before: 0; 1 where there is none.
 */
int sh_host_efi_get(const char *name, void *buf, size_t *len,
    struct sh_err *e);

/* The variable NAME set to the LEN bytes of BUF, kept over a reset. */
int sh_host_efi_set(const char *name, const void *buf, size_t len,
    struct sh_err *e);

/*
 * The UEFI device path of the file FILE, "/EFI/x.efi", on P, into BUF,
 * its bytes into *LEN, BUF's size before.
 */
int sh_host_efi_path(const struct sh_esp *p, const char *file, void *buf,
    size_t *len, struct sh_err *e);

#endif	/* SH_HOST_H */
