/*
 * Outer space: see src/core/outer.h.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/err.h"
#include "core/host.h"
#include "core/mem.h"
#include "core/outer.h"
#include "core/zfs.h"

#define	GIB	((uint64_t)1 << 30)

/* The record's properties, in struct sh_outer's order. */
static const char *const rec[] = {
	"shtetl:act", "shtetl:act-house", "shtetl:act-version",
	"shtetl:act-from"
};

/* Names, as a walk finds them. */
struct names {
	char	**n_v;
	size_t	n_n;
};

static int
name_add(void *arg, const char *name)
{
	struct names *n = arg;

	n->n_v = sh_realloc(n->n_v, (n->n_n + 1) * sizeof (char *));
	n->n_v[n->n_n++] = sh_strdup(name);
	return (0);
}

static void
names_free(struct names *n)
{
	while (n->n_n > 0)
		free(n->n_v[--n->n_n]);
	free(n->n_v);
}

/* ROOT and every filesystem below it into N, each before its children. */
static int
tree(struct sh_zfs *z, const char *root, struct names *n, struct sh_err *e)
{
	size_t i;

	(void) name_add(n, root);
	for (i = 0; i < n->n_n; i++) {
		if (sh_zfs_children(z, n->n_v[i], name_add, n, e) != 0)
			return (-1);
	}
	return (0);
}

/* The snapshots S destroyed: 0, or -1 at the first refused. */
static int
unsnap(struct sh_zfs *z, const struct names *s, struct sh_err *e)
{
	size_t i;

	for (i = 0; i < s->n_n; i++) {
		if (sh_zfs_destroy(z, s->n_v[i], e) != 0)
			return (-1);
	}
	return (0);
}

/*
 * The tree T's snapshots S each sent whole below SH_OUTER_ROOT, at the
 * place it has below T's root, the root given the NREC of REC; a copy
 * canmount=off where its filesystem's is.
 */
static int
copy(struct sh_zfs *z, const struct names *t, const struct names *s,
    const struct sh_zprop *r, size_t nrec, struct sh_err *e)
{
	char to[1200], cm[16];
	size_t i, n = strlen(t->n_v[0]);

	for (i = 0; i < t->n_n; i++) {
		(void) snprintf(to, sizeof (to), "%s%s%s", SH_OUTER_ROOT,
		    t->n_v[i] + n, strchr(s->n_v[i], '@'));
		if (sh_zfs_send(z, s->n_v[i], NULL, to, NULL, i == 0 ? r :
		    NULL, i == 0 ? nrec : 0, e) != 0 ||
		    sh_zfs_native(z, t->n_v[i], "canmount", cm, sizeof (cm),
		    e) != 0)
			return (-1);
		*strchr(to, '@') = '\0';
		if (strcmp(cm, "off") == 0 &&
		    sh_zfs_set(z, to, "canmount", "off", e) != 0)
			return (-1);
	}
	return (0);
}

int
sh_outer_enter(struct sh_zfs *z, const char *act, const char *house,
    const char *version, struct sh_err *e)
{
	static const struct sh_zprop off = { "canmount", "off" };
	static const struct sh_zprop kind = { "shtetl:kind", "outerspace" };
	struct sh_zprop r[4];
	struct names t = { NULL, 0 }, s = { NULL, 0 };
	char root[1024], at[64], name[1100], v[256], dev[32];
	time_t now = time(NULL);
	struct sh_zsize n;
	uint64_t sum = 0;
	struct tm tm;
	size_t i;
	int stray = 0, made = 0, unit = -1, rc;

	if ((rc = sh_host_root(root, sizeof (root), e)) == 1)
		sh_errf(e, "/: not ZFS's");
	if (rc != 0)
		return (-1);
	rc = -1;
	(void) strftime(at, sizeof (at), "@%Y-%m-%dT%H_%M_%SZ-outerspace",
	    gmtime_r(&now, &tm));
	if (tree(z, root, &t, e) != 0 ||
	    (stray = sh_zfs_user(z, root, "shtetl:house", v, sizeof (v),
	    e)) < 0)
		goto out;
	for (i = 0; i < t.n_n; i++) {
		(void) snprintf(name, sizeof (name), "%s%s", t.n_v[i], at);
		(void) name_add(&s, name);
	}
	/* all of them taken, or none: then nothing of a stray's to take */
	if (sh_zfs_snapshot(z, (const char *const *)s.n_v, s.n_n, &kind, 1,
	    e) != 0) {
		stray = 0;
		goto out;
	}
	for (i = 0; i < t.n_n; i++) {
		if (sh_zfs_sizes(z, t.n_v[i], &n, e) != 0)
			goto out;
		sum += n.zs_refer;
	}
	if (sh_host_md((2 * sum + GIB - 1) / GIB * GIB, &unit, e) != 0)
		goto out;
	(void) snprintf(dev, sizeof (dev), "/dev/md%d", unit);
	if (sh_zpool_create(z, SH_OUTER_POOL, dev, &off, 1, e) != 0)
		goto out;
	made = 1;
	r[0].zp_name = rec[0];
	r[0].zp_value = act;
	r[1].zp_name = rec[1];
	r[1].zp_value = house;
	r[2].zp_name = rec[3];
	r[2].zp_value = root;
	r[3].zp_name = rec[2];
	r[3].zp_value = version;
	if (copy(z, &t, &s, r, version != NULL ? 4 : 3, e) != 0)
		goto out;
	/* a root no house owns is no beam's: its snapshot goes, copied */
	if (stray == 1) {
		stray = 0;
		if (unsnap(z, &s, e) != 0)
			goto out;
	}
	rc = sh_host_reroot(SH_OUTER_ROOT, e);
out:
	if (rc != 0 && made)
		(void) sh_zpool_destroy(z, SH_OUTER_POOL, e);
	if (rc != 0 && unit >= 0)
		(void) sh_host_unmd(unit, e);
	if (stray == 1)
		(void) unsnap(z, &s, e);
	names_free(&s);
	names_free(&t);
	return (rc);
}

int
sh_outer_find(struct sh_zfs *z, struct sh_outer *o, struct sh_err *e)
{
	char **f[4], root[1024], v[1024];
	size_t i;
	int r;

	(void) memset(o, 0, sizeof (*o));
	f[0] = &o->so_act;
	f[1] = &o->so_house;
	f[2] = &o->so_version;
	f[3] = &o->so_from;
	if ((r = sh_host_root(root, sizeof (root), e)) != 0)
		return (r);
	for (i = 0; i < 4; i++) {
		if ((r = sh_zfs_user(z, root, rec[i], v, sizeof (v), e)) < 0) {
			sh_outer_free(o);
			return (-1);
		}
		if (i == 0 && r == 1)
			return (1);
		*f[i] = sh_strdup(r == 0 ? v : "");
	}
	return (0);
}

void
sh_outer_free(struct sh_outer *o)
{
	free(o->so_act);
	free(o->so_house);
	free(o->so_version);
	free(o->so_from);
	(void) memset(o, 0, sizeof (*o));
}
