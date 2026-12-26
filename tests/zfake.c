/*
 * The fake ZFS of the tests (tests/zfake.h). Small and fixed in size:
 * a test makes a few pools and a few dozen filesystems. Filesystems are
 * walked in the order they were made, which is depth first as long as
 * a parent is made before its children, as ZFS requires.
 *
 * Its state is in memory shared with every child the test forks, as
 * ZFS's is in the kernel: what a forked call changes, as a daemon's
 * forked send does, every process sees.
 */

#include <sys/mman.h>
#include <sys/stat.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "core/err.h"
#include "core/zfs.h"
#include "zfake.h"

#define	ZF_DS		128
#define	ZF_SNAPS	256
#define	ZF_PROPS	16
#define	ZF_WORDS	8
#define	ZF_NAME		256
#define	ZF_DISKS	4

struct zf_prop {
	char	zp_name[ZF_NAME];
	char	zp_val[ZF_NAME];
};

/* A filesystem or a snapshot: its properties and what it holds. */
struct zf_obj {
	char		zo_name[ZF_NAME];
	struct zf_prop	zo_props[ZF_PROPS];
	int		zo_nprops;
	char		zo_words[ZF_WORDS][32];
	int		zo_nwords;
	char		zo_at[ZF_NAME];	/* a filesystem: mounted there, or "" */
	uint64_t	zo_guid;	/* a snapshot's, or its source's */
	uint64_t	zo_txg;		/* a snapshot's createtxg */
	int64_t		zo_ctime;	/* a snapshot's creation, or source's */
	char		zo_origin[ZF_NAME];	/* a clone's snapshot, or "" */
	/* a filesystem's receive to resume: what it was sent, or "" */
	char		zo_rsnap[ZF_NAME];
	uint64_t	zo_rguid;
	char		zo_rfrom[ZF_NAME];
	uint64_t	zo_rfguid;
	int		zo_made;	/* made by that stream */
	uint64_t	zo_refer;	/* a filesystem's referenced, or 0 */
	int		zo_host;	/* booted: its files the host's */
	/* a pool's root: the pool's own facts */
	char		zo_health[16];
	uint64_t	zo_size;
	uint64_t	zo_alloc;
	int		zo_ndisks;
	int		zo_top[ZF_DISKS];
	char		zo_type[ZF_DISKS][16];
	char		zo_path[ZF_DISKS][64];
};

struct sh_zfs {
	int	zz_unused;
};

static struct zf_state {
	struct zf_obj	zs_ds[ZF_DS];
	int		zs_n;
	struct zf_obj	zs_snaps[ZF_SNAPS];	/* oldest first */
	int		zs_nsnaps;
	char		zs_failing[32];
	int		zs_failin;	/* calls of zs_failing still to pass */
	uint64_t	zs_txg;		/* the last createtxg given */
	int		zs_cutting;	/* streams to the one that breaks */
	char		zs_gone[ZF_NAME];	/* a pool exported, or "" */
	uint64_t	zs_guids;	/* the guids given */
	char		zs_bootfs[ZF_NAME];	/* sh_zpool_bootfs's last */
} *zf;
static struct sh_zfs zf_handle;
static int zf_files;		/* zfake_files */
static char zf_store[512];	/* its directory, unmounted files there */
static int zf_gone;		/* the store's retired, counted */

static void
zf_die(const char *what, const char *arg)
{
	(void) printf("zfake: %s: %s\n", what, arg);
	exit(1);
}

/* Whether NAME is in the pool exported. */
static int
zf_away(const char *name)
{
	size_t n = strcspn(name, "/@");

	return (zf->zs_gone[0] != '\0' && strlen(zf->zs_gone) == n &&
	    strncmp(name, zf->zs_gone, n) == 0);
}

static struct zf_obj *
zf_find(struct zf_obj *set, int n, const char *name)
{
	int i;

	for (i = 0; i < n; i++) {
		if (strcmp(set[i].zo_name, name) == 0 && !zf_away(name))
			return (&set[i]);
	}
	return (NULL);
}

static struct zf_obj *
zf_fs(const char *ds)
{
	return (zf_find(zf->zs_ds, zf->zs_n, ds));
}

static struct zf_obj *
zf_snap(const char *name)
{
	return (zf_find(zf->zs_snaps, zf->zs_nsnaps, name));
}

static const char *
zf_prop(const struct zf_obj *o, const char *name)
{
	int i;

	for (i = 0; i < o->zo_nprops; i++) {
		if (strcmp(o->zo_props[i].zp_name, name) == 0)
			return (o->zo_props[i].zp_val);
	}
	return (NULL);
}

static void
zf_put(struct zf_obj *o, const char *name, const char *val)
{
	if (o->zo_nprops == ZF_PROPS)
		zf_die("too many properties", o->zo_name);
	(void) snprintf(o->zo_props[o->zo_nprops].zp_name, ZF_NAME, "%s",
	    name);
	(void) snprintf(o->zo_props[o->zo_nprops++].zp_val, ZF_NAME, "%s",
	    val);
}

/* DS's parent into BUF: 1; 0 for a pool's root. */
static int
zf_parent(const char *ds, char *buf)
{
	const char *slash = strrchr(ds, '/');

	if (slash == NULL)
		return (0);
	(void) snprintf(buf, ZF_NAME, "%.*s", (int)(slash - ds), ds);
	return (1);
}

/* Whether this call of WHAT is the one set to fail; it fails once. */
static int
zf_fails(const char *what, struct sh_err *e)
{
	if (strcmp(zf->zs_failing, what) != 0 || --zf->zs_failin > 0)
		return (0);
	zf->zs_failing[0] = '\0';
	sh_errf(e, "zfake: %s failed as asked", what);
	return (1);
}

/* The state mapped, once, by the first open or reset. */
static void
zf_map(void)
{
	if (zf == NULL && (zf = mmap(NULL, sizeof (*zf), PROT_READ |
	    PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0)) == MAP_FAILED)
		zf_die("mmap", strerror(errno));
}

void
zfake_reset(void)
{
	zf_map();
	zf->zs_n = 0;
	zf->zs_nsnaps = 0;
	zf->zs_txg = 0;
	zf->zs_cutting = 0;
	zf->zs_gone[0] = '\0';
	zf->zs_failing[0] = '\0';
	zf->zs_bootfs[0] = '\0';
}

void
zfake_pool(const char *pool)
{
	struct zf_obj *d = &zf->zs_ds[zf->zs_n];

	if (zf->zs_n == ZF_DS || zf_fs(pool) != NULL)
		zf_die("cannot make pool", pool);
	(void) memset(d, 0, sizeof (*d));
	(void) snprintf(d->zo_name, ZF_NAME, "%s", pool);
	(void) snprintf(d->zo_health, sizeof (d->zo_health), "ONLINE");
	d->zo_size = (uint64_t)1 << 30;
	zf->zs_n++;
}

/* The root of the pool NAME, a filesystem's, is in. */
static struct zf_obj *
zf_pool(const char *name)
{
	char root[ZF_NAME];
	struct zf_obj *d;

	(void) snprintf(root, sizeof (root), "%.*s", (int)strcspn(name, "/"),
	    name);
	if ((d = zf_fs(root)) == NULL)
		zf_die("no such pool", name);
	return (d);
}

void
zfake_pool_space(const char *pool, const char *health, uint64_t size,
    uint64_t alloc)
{
	struct zf_obj *d = zf_pool(pool);

	(void) snprintf(d->zo_health, sizeof (d->zo_health), "%s", health);
	d->zo_size = size;
	d->zo_alloc = alloc;
}

void
zfake_pool_disk(const char *pool, int top, const char *type,
    const char *path)
{
	struct zf_obj *d = zf_pool(pool);

	if (d->zo_ndisks == ZF_DISKS)
		zf_die("too many disks", pool);
	d->zo_top[d->zo_ndisks] = top;
	(void) snprintf(d->zo_type[d->zo_ndisks], 16, "%s", type);
	(void) snprintf(d->zo_path[d->zo_ndisks++], 64, "%s", path);
}

void
zfake_fail(const char *what)
{
	zfake_fail_nth(what, 1);
}

void
zfake_fail_nth(const char *what, int nth)
{
	(void) snprintf(zf->zs_failing, sizeof (zf->zs_failing), "%s", what);
	zf->zs_failin = nth;
}

/*
 * DS's mountpoint into BUF, as ZFS has it: set on DS, or inherited from
 * the nearest ancestor that sets one, the path below that ancestor
 * added unless it is none or legacy; or the default, "/" and DS.
 */
static void
zf_mountpoint(const char *ds, char *buf)
{
	char cur[ZF_NAME], up[ZF_NAME];
	const char *v;

	(void) snprintf(cur, sizeof (cur), "%s", ds);
	for (;;) {
		if ((v = zf_prop(zf_fs(cur), "mountpoint")) != NULL)
			break;
		if (!zf_parent(cur, up)) {
			(void) snprintf(buf, ZF_NAME, "/%s", ds);
			return;
		}
		(void) snprintf(cur, sizeof (cur), "%s", up);
	}
	if (v[0] != '/')
		(void) snprintf(buf, ZF_NAME, "%s", v);
	else
		(void) snprintf(buf, ZF_NAME, "%s%s", strcmp(v, "/") == 0 ?
		    "" : v, ds + strlen(cur));
}

const char *
zfake_local(const char *ds, const char *prop)
{
	const struct zf_obj *d = zf_fs(ds);

	return (d != NULL ? zf_prop(d, prop) : NULL);
}

int
zfake_put(const char *ds, const char *word)
{
	struct zf_obj *d = zf_fs(ds);
	int i;

	if (d == NULL || d->zo_at[0] == '\0')
		return (-1);
	for (i = 0; i < d->zo_nwords; i++) {
		if (strcmp(d->zo_words[i], word) == 0)
			return (0);
	}
	if (d->zo_nwords == ZF_WORDS)
		zf_die("too many words", ds);
	(void) snprintf(d->zo_words[d->zo_nwords++], 32, "%s", word);
	return (0);
}

int
zfake_has(const char *ds, const char *word)
{
	struct zf_obj *d = zf_fs(ds);
	int i;

	if (d == NULL || d->zo_at[0] == '\0')
		return (-1);
	for (i = 0; i < d->zo_nwords; i++) {
		if (strcmp(d->zo_words[i], word) == 0)
			return (1);
	}
	return (0);
}

int
sh_zfs_open(struct sh_zfs **zp, struct sh_err *e)
{
	zf_map();
	if (zf_fails("open", e))
		return (-1);
	*zp = &zf_handle;
	return (0);
}

void
sh_zfs_close(struct sh_zfs *z)
{
	(void) z;
}

int
sh_zfs_local(struct sh_zfs *z, const char *prop,
    int (*fn)(void *, const char *, const char *), void *arg,
    struct sh_err *e)
{
	const char *v;
	int i, r;

	(void) z;
	if (zf_fails("local", e))
		return (-1);
	for (i = 0; i < zf->zs_n; i++) {
		if (!zf_away(zf->zs_ds[i].zo_name) &&
		    (v = zf_prop(&zf->zs_ds[i], prop)) != NULL &&
		    (r = fn(arg, zf->zs_ds[i].zo_name, v)) != 0)
			return (r);
	}
	return (0);
}

int
sh_zfs_user(struct sh_zfs *z, const char *name, const char *prop,
    char *val, size_t len, struct sh_err *e)
{
	const struct zf_obj *o;
	char cur[ZF_NAME], up[ZF_NAME];
	const char *v;

	(void) z;
	if (zf_fails("user", e))
		return (-1);
	if (strchr(name, '@') != NULL ? (o = zf_snap(name)) == NULL :
	    (o = zf_fs(name)) == NULL) {
		sh_errf(e, "zfake: %s: no such %s", name,
		    strchr(name, '@') != NULL ? "snapshot" : "filesystem");
		return (-1);
	}
	/* a native property is none of the user properties libzfs gives */
	if (strchr(prop, ':') == NULL)
		return (1);
	/* its own; else its filesystem's, and up from there */
	if ((v = zf_prop(o, prop)) == NULL) {
		(void) snprintf(cur, sizeof (cur), "%.*s",
		    (int)strcspn(name, "@"), name);
		while ((v = zf_prop(zf_fs(cur), prop)) == NULL) {
			if (!zf_parent(cur, up))
				return (1);
			(void) snprintf(cur, sizeof (cur), "%s", up);
		}
	}
	(void) snprintf(val, len, "%s", v);
	return (0);
}

/* The property NAME of O set there no more. */
static void
zf_drop(struct zf_obj *o, const char *name)
{
	int i;

	for (i = 0; i < o->zo_nprops; i++) {
		if (strcmp(o->zo_props[i].zp_name, name) == 0) {
			o->zo_props[i] = o->zo_props[--o->zo_nprops];
			return;
		}
	}
}

/* NAME, a snapshot when it has an @, or NULL with why said. */
static struct zf_obj *
zf_named(const char *name, struct sh_err *e)
{
	int snap = strchr(name, '@') != NULL;
	struct zf_obj *o = snap ? zf_snap(name) : zf_fs(name);

	if (o == NULL)
		sh_errf(e, "zfake: %s: no such %s", name, snap ? "snapshot" :
		    "filesystem");
	return (o);
}

static void zf_mkdirs(const char *);

/* Where the filesystem DS's files are while it is unmounted, into BUF. */
static void
zf_stored(const char *ds, char *buf, size_t len)
{
	size_t i, n;

	n = (size_t)snprintf(buf, len, "%s/", zf_store);
	for (i = 0; ds[i] != '\0' && n + i + 1 < len; i++)
		buf[n + i] = ds[i] == '/' ? '%' : ds[i];
	buf[n + i] = '\0';
}

/*
 * Whether D's files are the fake's to keep: never a booted one's, the
 * host's own, which a snapshot would copy whole and an unmount move.
 */
static int
zf_keeps(const struct zf_obj *d)
{
	return (zf_files && !d->zo_host);
}

/* D mounted at MP: its files there, from the store where they were. */
static void
zf_attach(struct zf_obj *d, const char *mp)
{
	char st[1024];

	zf_mkdirs(mp);
	if (zf_keeps(d) && d->zo_at[0] == '\0') {
		zf_stored(d->zo_name, st, sizeof (st));
		(void) rename(st, mp);
	}
	(void) snprintf(d->zo_at, ZF_NAME, "%s", mp);
}

/* D unmounted: its files away in the store, at its mountpoint no more. */
static void
zf_detach(struct zf_obj *d)
{
	char st[1024];

	if (zf_keeps(d) && d->zo_at[0] != '\0') {
		(void) mkdir(zf_store, 0755);
		zf_stored(d->zo_name, st, sizeof (st));
		(void) rename(d->zo_at, st);
	}
	d->zo_at[0] = '\0';
}

/* The two native properties the callers read: as libzfs gives them. */
int
sh_zfs_native(struct sh_zfs *z, const char *name, const char *prop,
    char *val, size_t len, struct sh_err *e)
{
	const struct zf_obj *d;
	char mp[ZF_NAME];
	const char *v;

	(void) z;
	if (strcmp(prop, "canmount") != 0 && strcmp(prop, "mountpoint") != 0) {
		sh_errf(e, "zfake: %s: no such property", prop);
		return (-1);
	}
	if (zf_fails("native", e))
		return (-1);
	if ((d = zf_fs(name)) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", name);
		return (-1);
	}
	if (strcmp(prop, "mountpoint") == 0) {
		zf_mountpoint(name, mp);
		v = mp;
	} else if ((v = zf_prop(d, "canmount")) == NULL) {
		v = "on";
	}
	(void) snprintf(val, len, "%s", v);
	return (0);
}

/*
 * The filesystems that take DS's mountpoint, DS and those below it
 * inheriting it, mounted again where they were, and where canmount is
 * on, as libzfs's changelist_postfix mounts them.
 */
static void
zf_remount(const char *ds)
{
	char mp[ZF_NAME], cur[ZF_NAME], up[ZF_NAME];
	struct zf_obj *d;
	const char *cm;
	size_t n = strlen(ds);
	int i;

	for (i = 0; i < zf->zs_n; i++) {
		d = &zf->zs_ds[i];
		if (strncmp(d->zo_name, ds, n) != 0 ||
		    (d->zo_name[n] != '\0' && d->zo_name[n] != '/'))
			continue;
		/* the nearest that sets a mountpoint must be DS */
		(void) snprintf(cur, sizeof (cur), "%s", d->zo_name);
		while (zf_prop(zf_fs(cur), "mountpoint") == NULL &&
		    zf_parent(cur, up))
			(void) snprintf(cur, sizeof (cur), "%s", up);
		if (strcmp(cur, ds) != 0)
			continue;
		zf_mountpoint(d->zo_name, mp);
		cm = zf_prop(d, "canmount");
		if (mp[0] == '/' && (d->zo_at[0] != '\0' || cm == NULL ||
		    strcmp(cm, "on") == 0) && (cm == NULL ||
		    strcmp(cm, "off") != 0)) {
			zf_mkdirs(mp);
			/* its files with it, unless they moved with a parent */
			if (zf_keeps(d) && d->zo_at[0] != '\0' &&
			    strcmp(d->zo_at, mp) != 0 &&
			    access(d->zo_at, F_OK) == 0)
				(void) rename(d->zo_at, mp);
			if (d->zo_at[0] == '\0')
				zf_attach(d, mp);
			(void) snprintf(d->zo_at, ZF_NAME, "%s", mp);
		} else {
			zf_detach(d);
		}
	}
}

int
sh_zfs_set(struct sh_zfs *z, const char *name, const char *prop,
    const char *value, struct sh_err *e)
{
	struct zf_obj *o;

	(void) z;
	if (zf_fails("set", e) || (o = zf_named(name, e)) == NULL)
		return (-1);
	zf_drop(o, prop);
	zf_put(o, prop, value);
	if (strcmp(prop, "mountpoint") == 0)
		zf_remount(name);
	return (0);
}

int
sh_zfs_inherit(struct sh_zfs *z, const char *name, const char *prop,
    struct sh_err *e)
{
	struct zf_obj *o;

	(void) z;
	if (zf_fails("inherit", e) || (o = zf_named(name, e)) == NULL)
		return (-1);
	zf_drop(o, prop);
	return (0);
}

/* A user property's name has a colon; a native one's none. */
int
sh_zfs_props(struct sh_zfs *z, const char *name,
    int (*fn)(void *, const char *, const char *), void *arg,
    struct sh_err *e)
{
	const struct zf_obj *o;
	int i, r;

	(void) z;
	if (zf_fails("props", e) || (o = zf_named(name, e)) == NULL)
		return (-1);
	for (i = 0; i < o->zo_nprops; i++) {
		if (strchr(o->zo_props[i].zp_name, ':') != NULL &&
		    (r = fn(arg, o->zo_props[i].zp_name,
		    o->zo_props[i].zp_val)) != 0)
			return (r);
	}
	return (0);
}

int
sh_zfs_children(struct sh_zfs *z, const char *ds,
    int (*fn)(void *, const char *), void *arg, struct sh_err *e)
{
	char parent[ZF_NAME];
	int i, r;

	(void) z;
	if (zf_fails("children", e))
		return (-1);
	if (zf_fs(ds) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	for (i = 0; i < zf->zs_n; i++) {
		if (zf_parent(zf->zs_ds[i].zo_name, parent) &&
		    strcmp(parent, ds) == 0 &&
		    (r = fn(arg, zf->zs_ds[i].zo_name)) != 0)
			return (r);
	}
	return (0);
}

/* A guid no snapshot has had. */
static uint64_t
zf_guid(void)
{
	return (0x9e3779b97f4a7c15ULL * ++zf->zs_guids);
}

/* As zfs_create and zfs_clone look: the parent first, then the name. */
static struct zf_obj *
zf_mkfs(const char *ds, const struct sh_zprop *props, size_t nprops,
    struct sh_err *e)
{
	char parent[ZF_NAME];
	struct zf_obj *d;
	size_t i;

	if (!zf_parent(ds, parent) || zf_fs(parent) == NULL) {
		sh_errf(e, "zfake: %s: no parent", ds);
		return (NULL);
	}
	if (zf_fs(ds) != NULL) {
		sh_errf(e, "zfake: %s: exists", ds);
		return (NULL);
	}
	if (zf->zs_n == ZF_DS)
		zf_die("too many filesystems", ds);
	d = &zf->zs_ds[zf->zs_n++];
	(void) memset(d, 0, sizeof (*d));
	(void) snprintf(d->zo_name, ZF_NAME, "%s", ds);
	for (i = 0; i < nprops; i++)
		zf_put(d, props[i].zp_name, props[i].zp_value);
	return (d);
}

int
sh_zfs_create(struct sh_zfs *z, const char *ds,
    const struct sh_zprop *props, size_t nprops, struct sh_err *e)
{
	(void) z;
	if (zf_fails("create", e))
		return (-1);
	return (zf_mkfs(ds, props, nprops, e) != NULL ? 0 : -1);
}

/*
 * Why NAME cannot be taken, or NULL: its shape and a name twice first,
 * before anything is asked, then what ZFS looks at.
 */
static const char *
zf_why(const char *const *names, size_t i, int asked)
{
	char ds[ZF_NAME];
	const char *at = strchr(names[i], '@');
	size_t j;

	if (!asked) {
		if (at == NULL || at == names[i] || at[1] == '\0' ||
		    strchr(at + 1, '@') != NULL || strchr(at + 1, '/') != NULL)
			return ("not a snapshot's name");
		for (j = 0; j < i; j++) {
			if (strcmp(names[j], names[i]) == 0)
				return ("named twice");
		}
		return (NULL);
	}
	(void) snprintf(ds, sizeof (ds), "%.*s", (int)(at - names[i]),
	    names[i]);
	if (zf_fs(ds) == NULL)
		return ("no such filesystem");
	if (zf_snap(names[i]) != NULL)
		return ("taken");
	return (NULL);
}

void
zfake_files(const char *store)
{
	zf_files = 1;
	(void) snprintf(zf_store, sizeof (zf_store), "%s", store);
}

/* Whether a filesystem of the fake is mounted at PATH. */
static int
zf_mount_at(const char *path)
{
	int i;

	for (i = 0; i < zf->zs_n; i++) {
		if (strcmp(zf->zs_ds[i].zo_at, path) == 0)
			return (1);
	}
	return (0);
}

/*
 * The files of the directory SRC copied into DST, as a snapshot of the
 * filesystem mounted at SRC shows them: not .zfs, and not what another
 * filesystem mounted inside holds.
 */
static void
zf_copy(const char *src, const char *dst)
{
	char s[1024], d[1024], buf[8192];
	struct dirent *de;
	struct stat st;
	ssize_t n;
	DIR *dir;
	int in, out;

	if ((dir = opendir(src)) == NULL)
		return;
	(void) mkdir(dst, 0755);
	while ((de = readdir(dir)) != NULL) {
		if (strcmp(de->d_name, ".") == 0 ||
		    strcmp(de->d_name, "..") == 0 ||
		    strcmp(de->d_name, ".zfs") == 0)
			continue;
		(void) snprintf(s, sizeof (s), "%s/%s", src, de->d_name);
		(void) snprintf(d, sizeof (d), "%s/%s", dst, de->d_name);
		if (lstat(s, &st) != 0)
			continue;
		if (S_ISDIR(st.st_mode) && !zf_mount_at(s)) {
			zf_copy(s, d);
		} else if (S_ISLNK(st.st_mode)) {
			if ((n = readlink(s, buf, sizeof (buf) - 1)) >= 0) {
				buf[n] = '\0';
				(void) symlink(buf, d);
			}
		} else if (S_ISREG(st.st_mode)) {
			if ((in = open(s, O_RDONLY)) < 0)
				continue;
			if ((out = open(d, O_WRONLY | O_CREAT | O_TRUNC,
			    st.st_mode & 07777)) >= 0) {
				while ((n = read(in, buf, sizeof (buf))) > 0)
					(void) write(out, buf, (size_t)n);
				(void) close(out);
			}
			(void) close(in);
		}
	}
	(void) closedir(dir);
}

/* As lzc_snapshot: one transaction, so one createtxg for every one. */
int
sh_zfs_snapshot(struct sh_zfs *z, const char *const *names, size_t n,
    const struct sh_zprop *props, size_t nprops, struct sh_err *e)
{
	char view[1024];
	struct zf_obj *s;
	char ds[ZF_NAME];
	const char *why;
	uint64_t txg;
	size_t i, k;
	int asked;

	(void) z;
	if (zf_fails("snapshot", e))
		return (-1);
	for (asked = 0; asked < 2; asked++) {
		for (i = 0; i < n; i++) {
			if ((why = zf_why(names, i, asked)) != NULL) {
				sh_errf(e, "zfake: %s: %s", names[i], why);
				return (-1);
			}
		}
	}
	if (zf->zs_nsnaps + (int)n > ZF_SNAPS)
		zf_die("too many snapshots", names[0]);
	txg = ++zf->zs_txg;
	for (i = 0; i < n; i++) {
		(void) snprintf(ds, sizeof (ds), "%.*s",
		    (int)strcspn(names[i], "@"), names[i]);
		s = &zf->zs_snaps[zf->zs_nsnaps++];
		*s = *zf_fs(ds);
		(void) snprintf(s->zo_name, ZF_NAME, "%s", names[i]);
		s->zo_nprops = 0;
		s->zo_at[0] = '\0';
		s->zo_origin[0] = '\0';
		s->zo_rsnap[0] = '\0';
		s->zo_guid = zf_guid();
		s->zo_txg = txg;
		s->zo_ctime = (int64_t)time(NULL);
		for (k = 0; k < nprops; k++)
			zf_put(s, props[k].zp_name, props[k].zp_value);
		if (zf_keeps(zf_fs(ds)) && zf_fs(ds)->zo_at[0] != '\0') {
			(void) snprintf(view, sizeof (view),
			    "%s/.zfs/snapshot/%s", zf_fs(ds)->zo_at,
			    names[i] + strlen(ds) + 1);
			zf_mkdirs(view);
			zf_copy(zf_fs(ds)->zo_at, view);
		}
	}
	return (0);
}

/* Whether the snapshot S is one of DS's. */
static int
zf_of(const struct zf_obj *s, const char *ds)
{
	size_t len = strlen(ds);

	return (strncmp(s->zo_name, ds, len) == 0 && s->zo_name[len] == '@');
}

int
sh_zfs_snapshots(struct sh_zfs *z, const char *ds,
    int (*fn)(void *, const char *), void *arg, struct sh_err *e)
{
	int i, r;

	(void) z;
	if (zf_fails("snapshots", e))
		return (-1);
	if (zf_fs(ds) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	for (i = 0; i < zf->zs_nsnaps; i++) {
		if (zf_of(&zf->zs_snaps[i], ds) && (r = fn(arg,
		    strchr(zf->zs_snaps[i].zo_name, '@') + 1)) != 0)
			return (r);
	}
	return (0);
}

int
sh_zfs_rollback(struct sh_zfs *z, const char *ds, const char *snap,
    struct sh_err *e)
{
	struct zf_obj *d;
	int i;

	(void) z;
	if (zf_fails("rollback", e))
		return (-1);
	if ((d = zf_fs(ds)) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	for (i = zf->zs_nsnaps - 1; i >= 0 && !zf_of(&zf->zs_snaps[i], ds); i--)
		;
	if (i < 0 ||
	    strcmp(strchr(zf->zs_snaps[i].zo_name, '@') + 1, snap) != 0) {
		sh_errf(e, "zfake: %s@%s: not the newest snapshot", ds, snap);
		return (-1);
	}
	(void) memcpy(d->zo_words, zf->zs_snaps[i].zo_words,
	    sizeof (d->zo_words));
	d->zo_nwords = zf->zs_snaps[i].zo_nwords;
	return (0);
}

/* What dsl_destroy_head_check_impl looks at: the mount, snapshots, children. */
int
sh_zfs_destroy(struct sh_zfs *z, const char *name, struct sh_err *e)
{
	struct zf_obj *o;
	char parent[ZF_NAME];
	int i, snap = strchr(name, '@') != NULL;

	(void) z;
	if (zf_fails("destroy", e))
		return (-1);
	if ((o = snap ? zf_snap(name) : zf_fs(name)) == NULL) {
		sh_errf(e, "zfake: %s: no such dataset", name);
		return (-1);
	}
	if (snap) {
		for (i = 0; i < zf->zs_n; i++) {
			if (strcmp(zf->zs_ds[i].zo_origin, name) == 0) {
				sh_errf(e, "zfake: %s: has clones", name);
				return (-1);
			}
		}
		i = (int)(o - zf->zs_snaps);
		(void) memmove(o, o + 1, (size_t)(zf->zs_nsnaps - i - 1) *
		    sizeof (*o));
		zf->zs_nsnaps--;
		return (0);
	}
	if (o->zo_at[0] != '\0') {
		sh_errf(e, "zfake: %s: mounted", name);
		return (-1);
	}
	for (i = 0; i < zf->zs_nsnaps; i++) {
		if (zf_of(&zf->zs_snaps[i], name)) {
			sh_errf(e, "zfake: %s: has snapshots", name);
			return (-1);
		}
	}
	for (i = 0; i < zf->zs_n; i++) {
		if (zf_parent(zf->zs_ds[i].zo_name, parent) &&
		    strcmp(parent, name) == 0) {
			sh_errf(e, "zfake: %s: has children", name);
			return (-1);
		}
	}
	if (zf_files) {
		/* its files gone with it: retired, never mounted again */
		char st[1024], gone[1100];

		zf_stored(name, st, sizeof (st));
		(void) snprintf(gone, sizeof (gone), "%s/.gone%d", zf_store,
		    zf_gone++);
		(void) rename(st, gone);
	}
	i = (int)(o - zf->zs_ds);
	(void) memmove(o, o + 1, (size_t)(zf->zs_n - i - 1) * sizeof (*o));
	zf->zs_n--;
	return (0);
}

/*
 * The directories of the mountpoint MP made, as zfs mount makes them,
 * so a test may write a file into a filesystem the fake mounted. One
 * that cannot be made is left: its writer says so.
 */
static void
zf_mkdirs(const char *mp)
{
	char buf[ZF_NAME];
	size_t i;

	(void) snprintf(buf, sizeof (buf), "%s", mp);
	for (i = 1; buf[i] != '\0'; i++) {
		if (buf[i] == '/') {
			buf[i] = '\0';
			(void) mkdir(buf, 0755);
			buf[i] = '/';
		}
	}
	(void) mkdir(buf, 0755);
}

int
sh_zfs_mount(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	struct zf_obj *d;
	char mp[ZF_NAME];
	const char *cm;

	(void) z;
	if (zf_fails("mount", e))
		return (-1);
	if ((d = zf_fs(ds)) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	zf_mountpoint(ds, mp);
	cm = zf_prop(d, "canmount");
	if (mp[0] != '/') {
		sh_errf(e, "zfake: %s: no mountpoint", ds);
		return (-1);
	}
	if (cm != NULL && strcmp(cm, "off") == 0) {
		sh_errf(e, "zfake: %s: canmount is off", ds);
		return (-1);
	}
	if (d->zo_at[0] != '\0' && strcmp(d->zo_at, mp) != 0) {
		sh_errf(e, "zfake: %s: mounted at %s, not its mountpoint", ds,
		    d->zo_at);
		return (-1);
	}
	zf_attach(d, mp);
	return (0);
}

/* A filesystem with another mounted inside it is busy, as umount says. */
int
sh_zfs_unmount(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	struct zf_obj *d;
	size_t len;
	int i;

	(void) z;
	if (zf_fails("unmount", e))
		return (-1);
	if ((d = zf_fs(ds)) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	len = strlen(d->zo_at);
	for (i = 0; len > 0 && i < zf->zs_n; i++) {
		if (&zf->zs_ds[i] != d &&
		    strncmp(zf->zs_ds[i].zo_at, d->zo_at, len) == 0 &&
		    (len == 1 || zf->zs_ds[i].zo_at[len] == '/')) {
			sh_errf(e, "zfake: %s: busy", ds);
			return (-1);
		}
	}
	zf_detach(d);
	return (0);
}

int
sh_zfs_mounted(struct sh_zfs *z, const char *ds, char *path, size_t len,
    struct sh_err *e)
{
	struct zf_obj *d;

	(void) z;
	if (zf_fails("mounted", e))
		return (-1);
	if ((d = zf_fs(ds)) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	if (d->zo_at[0] == '\0')
		return (0);
	(void) snprintf(path, len, "%s", d->zo_at);
	return (1);
}

void
zfake_cut(void)
{
	zfake_cut_nth(1);
}

void
zfake_cut_nth(int nth)
{
	zf->zs_cutting = nth;
}

void
zfake_export(const char *pool)
{
	(void) snprintf(zf->zs_gone, ZF_NAME, "%s", pool);
}

void
zfake_import(void)
{
	zf->zs_gone[0] = '\0';
}

void
zfake_boot(const char *ds)
{
	struct zf_obj *d;
	const char *cm;
	size_t n = strlen(ds);
	int i;

	for (i = 0; i < zf->zs_n; i++) {
		d = &zf->zs_ds[i];
		cm = zf_prop(d, "canmount");
		if (strcmp(d->zo_name, ds) == 0) {
			(void) snprintf(d->zo_at, sizeof (d->zo_at), "/");
			d->zo_host = 1;
		} else if (strncmp(d->zo_name, ds, n) == 0 &&
		    d->zo_name[n] == '/' && (cm == NULL ||
		    strcmp(cm, "off") != 0)) {
			(void) snprintf(d->zo_at, sizeof (d->zo_at), "%s",
			    d->zo_name + n);
			d->zo_host = 1;
		}
	}
}

int
sh_zfs_snapinfo(struct sh_zfs *z, const char *name, uint64_t *guid,
    uint64_t *txg, struct sh_err *e)
{
	const struct zf_obj *s;

	(void) z;
	if (zf_fails("snapinfo", e))
		return (-1);
	if ((s = zf_snap(name)) == NULL) {
		sh_errf(e, "zfake: %s: no such snapshot", name);
		return (-1);
	}
	*guid = s->zo_guid;
	*txg = s->zo_txg;
	return (0);
}

int
sh_zfs_created(struct sh_zfs *z, const char *name, int64_t *when,
    struct sh_err *e)
{
	const struct zf_obj *s;

	(void) z;
	if (zf_fails("created", e))
		return (-1);
	if ((s = zf_snap(name)) == NULL) {
		sh_errf(e, "zfake: %s: no such snapshot", name);
		return (-1);
	}
	*when = s->zo_ctime;
	return (0);
}

void
zfake_age(const char *snap, int64_t seconds)
{
	struct zf_obj *s;

	if ((s = zf_snap(snap)) == NULL)
		zf_die("no such snapshot", snap);
	s->zo_ctime -= seconds;
}

/* The filesystem DS, or NULL with "no such filesystem" said. */
static struct zf_obj *
zf_fsof(const char *ds, struct sh_err *e)
{
	struct zf_obj *d;

	if ((d = zf_fs(ds)) == NULL)
		sh_errf(e, "zfake: %s: no such filesystem", ds);
	return (d);
}

int
sh_zfs_origin(struct sh_zfs *z, const char *ds, char *origin, size_t len,
    struct sh_err *e)
{
	const struct zf_obj *d;

	(void) z;
	if (zf_fails("origin", e) || (d = zf_fsof(ds, e)) == NULL)
		return (-1);
	if (d->zo_origin[0] == '\0')
		return (0);
	(void) snprintf(origin, len, "%s", d->zo_origin);
	return (1);
}

/* D's data that of the snapshot S. */
static void
zf_data(struct zf_obj *d, const struct zf_obj *s)
{
	(void) memcpy(d->zo_words, s->zo_words, sizeof (d->zo_words));
	d->zo_nwords = s->zo_nwords;
}

int
sh_zfs_clone(struct sh_zfs *z, const char *origin, const char *ds,
    const struct sh_zprop *props, size_t nprops, struct sh_err *e)
{
	const struct zf_obj *s;
	struct zf_obj *d;

	(void) z;
	if (zf_fails("clone", e))
		return (-1);
	if ((s = zf_snap(origin)) == NULL) {
		sh_errf(e, "zfake: %s: no such snapshot", origin);
		return (-1);
	}
	if ((d = zf_mkfs(ds, props, nprops, e)) == NULL)
		return (-1);
	zf_data(d, s);
	(void) snprintf(d->zo_origin, ZF_NAME, "%s", origin);
	return (0);
}

/*
 * As lzc_promote: the snapshots of the origin's filesystem up to the
 * one DS was cloned from become DS's, the clones of each following it,
 * and the origin's filesystem a clone of DS's; a name both have
 * refuses it before anything moves.
 */
int
sh_zfs_promote(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	struct zf_obj *d, *of;
	char ofs[ZF_NAME], was[ZF_NAME], name[ZF_NAME * 2];
	const char *at;
	uint64_t txg;
	int i, k, pass;

	(void) z;
	if (zf_fails("promote", e) || (d = zf_fsof(ds, e)) == NULL)
		return (-1);
	if (d->zo_origin[0] == '\0') {
		sh_errf(e, "zfake: %s: not a clone", ds);
		return (-1);
	}
	txg = zf_snap(d->zo_origin)->zo_txg;
	(void) snprintf(ofs, sizeof (ofs), "%.*s",
	    (int)strcspn(d->zo_origin, "@"), d->zo_origin);
	of = zf_fs(ofs);
	for (pass = 0; pass < 2; pass++) {
		for (i = 0; i < zf->zs_nsnaps; i++) {
			if (!zf_of(&zf->zs_snaps[i], ofs) ||
			    zf->zs_snaps[i].zo_txg > txg)
				continue;
			at = strchr(zf->zs_snaps[i].zo_name, '@');
			(void) snprintf(name, sizeof (name), "%s%s", ds, at);
			if (pass == 0 && zf_snap(name) != NULL) {
				sh_errf(e, "zfake: %s: %s is the origin's too",
				    ds, at + 1);
				return (-1);
			}
			if (pass == 0)
				continue;
			for (k = 0; k < zf->zs_n; k++) {
				if (strcmp(zf->zs_ds[k].zo_origin,
				    zf->zs_snaps[i].zo_name) == 0)
					(void) snprintf(zf->zs_ds[k].zo_origin,
					    ZF_NAME, "%s", name);
			}
			(void) snprintf(zf->zs_snaps[i].zo_name, ZF_NAME, "%s",
			    name);
		}
	}
	/* DS's origin followed its snapshot to DS: the two swap */
	(void) snprintf(was, sizeof (was), "%s", of->zo_origin);
	(void) snprintf(of->zo_origin, ZF_NAME, "%s", d->zo_origin);
	(void) snprintf(d->zo_origin, ZF_NAME, "%s", was);
	return (0);
}

/* The newest snapshot of the filesystem FS, or NULL. */
static const struct zf_obj *
zf_newest(const char *fs)
{
	int i;

	for (i = zf->zs_nsnaps - 1; i >= 0; i--) {
		if (zf_of(&zf->zs_snaps[i], fs))
			return (&zf->zs_snaps[i]);
	}
	return (NULL);
}

/*
 * The stream of SNAP, from FROM, received into D as TO, D made
 * canmount=noauto first, as the receive sets it before the data lands:
 * taken, the snapshot with SNAP's guid; or, cut, left to resume, what
 * was sent recorded on D as a token would record it.
 */
static int
zf_take(struct zf_obj *d, const char *snap, const char *from,
    const char *to, struct sh_err *e)
{
	const struct zf_obj *s = zf_snap(snap);
	const struct zf_obj *f = from != NULL ? zf_snap(from) : NULL;
	struct zf_obj *t;

	zf_drop(d, "canmount");
	zf_put(d, "canmount", "noauto");
	if (zf->zs_cutting > 0 && --zf->zs_cutting == 0) {
		(void) snprintf(d->zo_rsnap, ZF_NAME, "%s", snap);
		d->zo_rguid = s->zo_guid;
		(void) snprintf(d->zo_rfrom, ZF_NAME, "%s",
		    from != NULL ? from : "");
		d->zo_rfguid = f != NULL ? f->zo_guid : 0;
		sh_errf(e, "zfake: %s: the stream broken off", to);
		return (-1);
	}
	if (zf->zs_nsnaps == ZF_SNAPS)
		zf_die("too many snapshots", to);
	zf_data(d, s);
	t = &zf->zs_snaps[zf->zs_nsnaps++];
	(void) memset(t, 0, sizeof (*t));
	(void) snprintf(t->zo_name, ZF_NAME, "%s", to);
	zf_data(t, s);
	t->zo_guid = s->zo_guid;
	t->zo_ctime = s->zo_ctime;
	t->zo_txg = ++zf->zs_txg;
	d->zo_rsnap[0] = '\0';
	d->zo_made = 0;
	return (0);
}

/* As the libzfs layer looks, in its order and its words. */
int
sh_zfs_send(struct sh_zfs *z, const char *snap, const char *from,
    const char *to, const char *origin, const struct sh_zprop *props,
    size_t nprops, struct sh_err *e)
{
	const char *const named[] = { snap, from, origin };
	const char *at = strchr(to, '@');
	const struct zf_obj *b;
	char fs[ZF_NAME], parent[ZF_NAME];
	struct zf_obj *d;
	size_t i;

	(void) z;
	if (zf_fails("send", e))
		return (-1);
	for (i = 0; i < 3; i++) {
		if (named[i] != NULL && zf_snap(named[i]) == NULL) {
			sh_errf(e, "zfake: %s: no such snapshot", named[i]);
			return (-1);
		}
	}
	if (at == NULL) {
		sh_errf(e, "zfake: %s: not a snapshot's name", to);
		return (-1);
	}
	(void) snprintf(fs, sizeof (fs), "%.*s", (int)(at - to), to);
	if ((d = zf_fs(fs)) != NULL) {
		if (d->zo_rsnap[0] != '\0') {
			sh_errf(e, "zfake: %s: a receive to resume", fs);
			return (-1);
		}
		if (from == NULL || origin != NULL) {
			sh_errf(e, "zfake: %s: exists", fs);
			return (-1);
		}
	} else if (from != NULL && origin == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", fs);
		return (-1);
	}
	if (from != NULL) {
		b = origin != NULL ? zf_snap(origin) : zf_newest(fs);
		if (b == NULL || b->zo_guid != zf_snap(from)->zo_guid) {
			if (origin != NULL)
				sh_errf(e, "zfake: %s: not %s's counterpart",
				    origin, from);
			else
				sh_errf(e, "zfake: %s: newest snapshot is not "
				    "%s's counterpart", fs, from);
			return (-1);
		}
	}
	if (d == NULL) {
		if (!zf_parent(fs, parent) || zf_fs(parent) == NULL) {
			sh_errf(e, "zfake: %s: %s", to, strerror(ENOENT));
			return (-1);
		}
		d = zf_mkfs(fs, NULL, 0, e);
		d->zo_made = 1;
		if (origin != NULL)
			(void) snprintf(d->zo_origin, ZF_NAME, "%s", origin);
	}
	/* set before the data lands, as canmount is */
	for (i = 0; i < nprops; i++)
		zf_put(d, props[i].zp_name, props[i].zp_value);
	return (zf_take(d, snap, from, to, e));
}

int
sh_zfs_resumable(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	const struct zf_obj *d;

	(void) z;
	if (zf_fails("resumable", e) || (d = zf_fsof(ds, e)) == NULL)
		return (-1);
	return (d->zo_rsnap[0] != '\0');
}

/* The snapshot whose guid is GUID among FS's, or FS's origin. */
static const struct zf_obj *
zf_byguid(const char *fs, uint64_t guid)
{
	const struct zf_obj *d = zf_fs(fs), *o;
	int i;

	for (i = 0; i < zf->zs_nsnaps; i++) {
		if (zf_of(&zf->zs_snaps[i], fs) &&
		    zf->zs_snaps[i].zo_guid == guid)
			return (&zf->zs_snaps[i]);
	}
	if (d != NULL && d->zo_origin[0] != '\0' &&
	    (o = zf_snap(d->zo_origin)) != NULL && o->zo_guid == guid)
		return (o);
	return (NULL);
}

int
sh_zfs_resume(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	const struct zf_obj *s, *f = NULL;
	char snap[ZF_NAME], fs[ZF_NAME], to[ZF_NAME * 2];
	struct zf_obj *d;

	(void) z;
	if (zf_fails("resume", e) || (d = zf_fsof(ds, e)) == NULL)
		return (-1);
	if (d->zo_rsnap[0] == '\0') {
		sh_errf(e, "zfake: %s: no receive to resume", ds);
		return (-1);
	}
	(void) snprintf(snap, sizeof (snap), "%s", d->zo_rsnap);
	(void) snprintf(fs, sizeof (fs), "%.*s", (int)strcspn(snap, "@"),
	    snap);
	if ((s = zf_snap(snap)) == NULL || s->zo_guid != d->zo_rguid) {
		sh_errf(e, "zfake: %s: no such snapshot", snap);
		return (-1);
	}
	if (d->zo_rfguid != 0 && (f = zf_byguid(fs, d->zo_rfguid)) == NULL) {
		sh_errf(e, "zfake: %s: its base gone", snap);
		return (-1);
	}
	(void) snprintf(to, sizeof (to), "%s%s", ds, strchr(snap, '@'));
	return (zf_take(d, snap, f != NULL ? f->zo_name : NULL, to, e));
}

/* As receive -A: what the stream was making goes with it. */
int
sh_zfs_abort(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	struct zf_obj *d;
	int i;

	(void) z;
	if (zf_fails("abort", e) || (d = zf_fsof(ds, e)) == NULL)
		return (-1);
	if (d->zo_rsnap[0] == '\0') {
		sh_errf(e, "zfake: %s: no receive to resume", ds);
		return (-1);
	}
	d->zo_rsnap[0] = '\0';
	if (!d->zo_made)
		return (0);
	i = (int)(d - zf->zs_ds);
	(void) memmove(d, d + 1, (size_t)(zf->zs_n - i - 1) * sizeof (*d));
	zf->zs_n--;
	return (0);
}

void
zfake_refer(const char *ds, uint64_t n)
{
	struct zf_obj *d;

	if ((d = zf_fs(ds)) == NULL)
		zf_die("no such filesystem", ds);
	d->zo_refer = n;
}

const char *
zfake_bootfs(void)
{
	return (zf->zs_bootfs);
}

/* What the filesystem D refers to: 96 KiB, an empty one's, unless set. */
static uint64_t
zf_refer(const struct zf_obj *d)
{
	return (d->zo_refer != 0 ? d->zo_refer : 96 * 1024);
}

int
sh_zfs_sizes(struct sh_zfs *z, const char *ds, struct sh_zsize *s,
    struct sh_err *e)
{
	const struct zf_obj *d, *l;
	size_t n = strlen(ds);
	int i;

	(void) z;
	if (zf_fails("sizes", e))
		return (-1);
	if ((d = zf_fs(ds)) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	l = zf_pool(ds);
	s->zs_refer = zf_refer(d);
	s->zs_avail = l->zo_size - l->zo_alloc;
	for (i = 0, s->zs_used = 0; i < zf->zs_n; i++) {
		if (strncmp(zf->zs_ds[i].zo_name, ds, n) == 0 &&
		    (zf->zs_ds[i].zo_name[n] == '\0' ||
		    zf->zs_ds[i].zo_name[n] == '/'))
			s->zs_used += zf_refer(&zf->zs_ds[i]);
	}
	return (0);
}

int
sh_zpool_of(struct sh_zfs *z, const char *ds, struct sh_zpool *p,
    int (*fn)(void *arg, int top, const char *type, const char *path),
    void *arg, struct sh_err *e)
{
	const struct zf_obj *l;
	int i, r = 0;

	(void) z;
	if (zf_fails("pool_of", e))
		return (-1);
	if (zf_fs(ds) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	l = zf_pool(ds);
	(void) snprintf(p->zp_name, sizeof (p->zp_name), "%s", l->zo_name);
	(void) snprintf(p->zp_health, sizeof (p->zp_health), "%s",
	    l->zo_health);
	p->zp_size = l->zo_size;
	p->zp_alloc = l->zo_alloc;
	p->zp_free = l->zo_size - l->zo_alloc;
	for (i = 0; r == 0 && i < l->zo_ndisks; i++)
		r = fn(arg, l->zo_top[i], l->zo_type[i], l->zo_path[i]);
	return (r);
}

/* The device is the system's: the fake makes the pool on its name. */
int
sh_zpool_create(struct sh_zfs *z, const char *pool, const char *dev,
    const struct sh_zprop *props, size_t nprops, struct sh_err *e)
{
	struct zf_obj *d;
	size_t i;

	(void) z;
	(void) dev;
	if (zf_fails("zpool_create", e))
		return (-1);
	if (zf_fs(pool) != NULL) {
		sh_errf(e, "zfake: %s: exists", pool);
		return (-1);
	}
	zfake_pool(pool);
	zfake_pool_disk(pool, 0, "disk", dev);
	d = zf_fs(pool);
	for (i = 0; i < nprops; i++)
		zf_put(d, props[i].zp_name, props[i].zp_value);
	return (0);
}

/* Whether NAME, a filesystem's or a snapshot's, is in POOL. */
static int
zf_in(const char *name, const char *pool)
{
	size_t n = strlen(pool);

	return (strncmp(name, pool, n) == 0 && (name[n] == '\0' ||
	    name[n] == '/' || name[n] == '@'));
}

int
sh_zpool_destroy(struct sh_zfs *z, const char *pool, struct sh_err *e)
{
	int i, k;

	(void) z;
	if (zf_fails("zpool_destroy", e))
		return (-1);
	if (zf_fs(pool) == NULL) {
		sh_errf(e, "zfake: %s: no such pool", pool);
		return (-1);
	}
	for (i = k = 0; i < zf->zs_n; i++) {
		if (!zf_in(zf->zs_ds[i].zo_name, pool))
			zf->zs_ds[k++] = zf->zs_ds[i];
	}
	zf->zs_n = k;
	for (i = k = 0; i < zf->zs_nsnaps; i++) {
		if (!zf_in(zf->zs_snaps[i].zo_name, pool))
			zf->zs_snaps[k++] = zf->zs_snaps[i];
	}
	zf->zs_nsnaps = k;
	return (0);
}

int
sh_zpool_bootfs(struct sh_zfs *z, const char *ds, struct sh_err *e)
{
	(void) z;
	if (zf_fails("bootfs", e))
		return (-1);
	if (zf_fs(ds) == NULL) {
		sh_errf(e, "zfake: %s: no such filesystem", ds);
		return (-1);
	}
	(void) snprintf(zf->zs_bootfs, ZF_NAME, "%s", ds);
	return (0);
}
