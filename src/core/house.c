/*
 * The houses: their start from ZFS, a container's first version made
 * (m5-create), and its jail started (m5-jail). A create is a pull,
 * then, when the beam tells it the foundation's copy holds the version,
 * the version's clones made at once, inside that telling and so before
 * the convergence's prune; then a job: the version mounted at its own
 * path, the foundation's recipe read from the clone, the house's stored
 * in it, flattened, which is what everything after reads, its own
 * datasets below <run>/data/<house>, outside the version (m5-own-line),
 * its packages, files and scripts, which see them through views, the
 * create snapshot, which takes them too, the version placed at
 * <containers>/<house>, and the start. A start is the own data trimmed
 * back to the active version's line (plan 7.1), then the jail's block
 * written from the recipe stored in the active version's create or
 * update snapshot, the own data its views, then jail -c; the actor's
 * start runs one for each house. A restore (m5-restore) is the beam's
 * bringing a version the lake keeps back to the run, then a job: its
 * placeholders, the jail stopped, the final save, the house frozen on
 * the restored version and its update snapshot, the swap and the start;
 * it is a revert, and the prune takes what it went back from
 * (m5-revert). The version a roll or a restore makes is named on the
 * active version's root, shtetl:making, before zfs_rebase or the beam
 * is asked to make it, and let go at the swap or its undoing
 * (m5-owned): a start after a crash finds it by that name, whatever its
 * own properties say. A system (m6-boot-envs) is a house whose versions
 * are below <run>/systems, with no jail: a system the host does not run
 * has no stop, swap or start, and the one it runs, its active version
 * mounted at /, is never mounted or unmounted here.
 */

#include <sys/param.h>
#include <sys/ucred.h>
#include <sys/mount.h>
#include <sys/stat.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "core/commands.h"
#include "core/err.h"
#include "core/host.h"
#include "core/house.h"
#include "core/jail.h"
#include "core/job.h"
#include "core/loader.h"
#include "core/mem.h"
#include "core/notify.h"
#include "core/outer.h"
#include "core/rebase.h"
#include "core/recipe.h"
#include "core/resolution.h"
#include "core/shake.h"
#include "core/site.h"
#include "core/syntax.h"
#include "core/tree.h"
#include "core/trim.h"
#include "core/zfs.h"

/* A jail's views, and the strings they point to. */
struct views {
	struct sh_view	*vw_v;
	char		**vw_s;		/* each one's source and path */
	char		**vw_h;		/* each one's house */
	size_t		vw_n;
};

/*
 * A dataset of a house's own data, one a jail may see (m5-nest). Where
 * it is, its house's recipe said when it was made: at its mount point
 * in its own house's jail, or, where that is inside another dataset it
 * sees, at a path of that one, which every jail that sees that one sees
 * it at. So its path in a jail is that jail's own (seen).
 */
struct cand {
	char	*c_name;
	char	*c_house;	/* its shtetl:house, data/H's */
	char	*c_rel;		/* its path below data/H, its name */
	char	*c_in;		/* its shtetl:in, HOUSE:NAME or none */
	char	*c_at;		/* its shtetl:at, below that or / */
	char	*c_path;	/* its path in the jail, or NULL */
	int	c_ro;		/* -1 not seen; seen, read-only where 1 */
};

/* A create under way. */
struct sh_hmake {
	struct sh_house		*hm_h;
	struct sh_house		***hm_list;	/* the houses, */
	size_t			*hm_n;		/* to leave */
	int			hm_pulling;
	int			hm_block;	/* the jail's block written */
	char			*hm_fds;	/* the lake's F */
	char			*hm_newest;	/* its version */
	char			*hm_root;	/* the version's */
	char			*hm_head;	/* where it is */
	struct sh_rec		hm_base;	/* the foundation's */
	struct sh_rec		hm_recipe;	/* the ask's; then stored */
	struct sh_node		*hm_given;	/* the quiz's answers */
	struct sh_commands	hm_cm;
	struct views		*hm_views;	/* the commands' */
	int			hm_data;	/* data/H made */
};

/*
 * The stall a freeze sets, and a revert (plan 7.2, m5-revert): the
 * person's, which only their roll of the house lifts.
 */
static const char frozen[] = "frozen";

/* Names, as a walk finds them. */
struct names {
	char	**n_v;
	size_t	n_n;
};

/*
 * A restore under way (m5-restore); or one to a save of the active
 * version (restore-save), RS_NEW that version, complete from the start.
 */
struct sh_hrestore {
	struct sh_house	*rs_h;
	struct sh_house	***rs_list;	/* every house, for the check */
	size_t		*rs_n;
	char		*rs_new;	/* the version's root on the run */
	char		*rs_save;	/* the save, or NULL */
	int		rs_beaming;	/* the beam bringing it back */
	int		rs_complete;	/* its update snapshot taken */
	int		rs_stop;	/* --stop-nested */
	struct sh_house	**rs_held;	/* the houses it holds */
	size_t		rs_nheld;
};

static int exists(struct sh_zfs *z, const char *name);

struct sh_hroll;

/* One dataset of a roll's new version, below its root: "" the root. */
struct hds {
	struct sh_hroll	*d_r;
	char		*d_rel;
	int		d_off;		/* a placeholder */
};

/* A replay step's run, by the name zfs_rebase knows it, and its dataset. */
struct hident {
	struct hds	*i_d;
	char		*i_ident;
};

/* A roll under way (plan 7.2). */
struct sh_hroll {
	struct sh_house		*hr_h;
	struct sh_house		***hr_list;	/* the houses, another's */
	size_t			*hr_n;		/* roll on the copy */
	char			*hr_config;
	struct sh_site		hr_site;
	char			*hr_fds;	/* the foundation, the lake's */
	char			*hr_copy;	/* its copy on the run */
	char			*hr_next;	/* its version, after the @ */
	char			*hr_new;	/* the new version's root */
	char			hr_head[1024];	/* where it is mounted */
	struct names		hr_saves;	/* replayed, oldest first */
	struct hds		*hr_ds;
	size_t			hr_nds;
	struct sh_rec		hr_base;	/* the next version's */
	struct sh_rec		hr_recipe;	/* the house's, stored */
	struct sh_commands	hr_cm;
	int			hr_complete;	/* the update snapshot taken */
	char			*hr_why;	/* the stall, at a failure */
	struct sh_hattend	*hr_attend;	/* its person, or NULL */
	int			hr_hup;		/* who hung up */
	struct hident		**hr_ids;
	size_t			hr_nids;
	const struct sh_rfile	**hr_owed;	/* derive scripts, to run */
	size_t			hr_nowed;
	struct views		*hr_views;	/* the own data, read-only */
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
	n->n_v = NULL;
}

static int
names_have(const struct names *n, const char *name)
{
	size_t i;

	for (i = 0; i < n->n_n; i++) {
		if (strcmp(n->n_v[i], name) == 0)
			return (1);
	}
	return (0);
}

static char *
join(const char *a, const char *b, const char *c)
{
	size_t n = strlen(a) + strlen(b) + strlen(c) + 1;
	char *s = sh_calloc(1, n);

	(void) snprintf(s, n, "%s%s%s", a, b, c);
	return (s);
}

/* Where the house NAME's own data is: <run>/data/<name>, allocated. */
static char *
data_of(const struct sh_houseenv *env, const char *name)
{
	return (join(env->he_run, "/data/", name));
}

static void
views_free(struct views *w)
{
	size_t i;

	if (w == NULL)
		return;
	for (i = 0; i < 2 * w->vw_n; i++)
		free(w->vw_s[i]);
	for (i = 0; i < w->vw_n; i++)
		free(w->vw_h[i]);
	free(w->vw_s);
	free(w->vw_h);
	free(w->vw_v);
	free(w);
}

/* 1 where the path A lies below the path B. */
static int
below(const char *a, const char *b)
{
	size_t n = strlen(b);

	return (strncmp(a, b, n) == 0 && a[n] == '/');
}

/*
 * The datasets of the house O that REQ, a recipe's requires, asks for
 * (m5-nest, Q-S1), each and where it sees it; or NULL.
 */
static const struct sh_node *
wants(const struct sh_node *req, const char *o)
{
	const struct sh_node *ds = sh_obj_get(req, o);

	return (ds != NULL && ds->sn_type == SH_OBJECT &&
	    ds->sn_obj.ob_n > 0 ? ds : NULL);
}

/* ROOT and every filesystem below it into N, each before its children. */
static int
tree(struct sh_zfs *z, const char *root, struct names *n, struct sh_err *e)
{
	size_t i;

	n->n_v = NULL;
	n->n_n = 0;
	(void) name_add(n, root);
	for (i = 0; i < n->n_n; i++) {
		if (sh_zfs_children(z, n->n_v[i], name_add, n, e) != 0)
			return (-1);
	}
	return (0);
}

/* ROOT's tree mounted where it says, a parent first, placeholders not. */
static int
tree_mount(struct sh_zfs *z, const char *root, struct sh_err *e)
{
	struct names t;
	char cm[16];
	size_t i;
	int r;

	r = tree(z, root, &t, e);
	for (i = 0; r == 0 && i < t.n_n; i++) {
		if ((r = sh_zfs_native(z, t.n_v[i], "canmount", cm,
		    sizeof (cm), e)) == 0 && strcmp(cm, "off") != 0)
			r = sh_zfs_mount(z, t.n_v[i], e);
	}
	names_free(&t);
	return (r);
}

/*
 * Every devfs and nullfs mounted below AT released, the deepest first:
 * the commands' chroot's devfs and views (commands.h), which a failure
 * part way leaves there and which ZFS will not unmount AT's dataset
 * under (H20, Y23), by the system's call, as sh_foundation_idle
 * releases a head's; a refusal says so to no one.
 */
static void
release(const char *at)
{
	struct statfs *m;
	size_t i, k, n = strlen(at), best;
	int c, *done;

	if ((c = getmntinfo(&m, MNT_NOWAIT)) <= 0)
		return;
	done = sh_calloc((size_t)c, sizeof (*done));
	for (k = 0; k < (size_t)c; k++) {
		best = (size_t)c;
		for (i = 0; i < (size_t)c; i++) {
			if (done[i] || strncmp(m[i].f_mntonname, at, n) != 0 ||
			    m[i].f_mntonname[n] != '/' ||
			    (strcmp(m[i].f_fstypename, "devfs") != 0 &&
			    strcmp(m[i].f_fstypename, "nullfs") != 0))
				continue;
			if (best == (size_t)c ||
			    strlen(m[i].f_mntonname) >
			    strlen(m[best].f_mntonname))
				best = i;
		}
		if (best == (size_t)c)
			break;
		done[best] = 1;
		(void) unmount(m[best].f_mntonname, MNT_FORCE);
	}
	free(done);
}

/*
 * ROOT's tree unmounted, children first; first whatever is mounted
 * below it that is not its own (release).
 */
static int
tree_unmount(struct sh_zfs *z, const char *root, struct sh_err *e)
{
	struct names t;
	char at[1024];
	size_t i;
	int r;

	if ((r = sh_zfs_mounted(z, root, at, sizeof (at), e)) == 1)
		release(at);
	if (r < 0)
		return (-1);
	r = tree(z, root, &t, e);
	for (i = t.n_n; r == 0 && i > 0; i--)
		r = sh_zfs_unmount(z, t.n_v[i - 1], e);
	names_free(&t);
	return (r);
}

/*
 * ROOT's tree destroyed, unmounted, children first, snapshots first; a
 * receive to resume on a dataset of it, a restore's a crash cut short,
 * taken away first, and with it a dataset the stream was making.
 */
static int
tree_destroy(struct sh_zfs *z, const char *root, struct sh_err *e)
{
	struct names t, s;
	char *snap;
	size_t i, k;
	int r;

	t.n_v = NULL;
	t.n_n = 0;
	if ((r = tree_unmount(z, root, e)) == 0)
		r = tree(z, root, &t, e);
	for (i = t.n_n; r == 0 && i > 0; i--) {
		if ((r = sh_zfs_resumable(z, t.n_v[i - 1], e)) == 1)
			r = sh_zfs_abort(z, t.n_v[i - 1], e);
		if (r != 0 || !exists(z, t.n_v[i - 1]))
			continue;
		s.n_v = NULL;
		s.n_n = 0;
		r = sh_zfs_snapshots(z, t.n_v[i - 1], name_add, &s, e);
		for (k = 0; r == 0 && k < s.n_n; k++) {
			snap = join(t.n_v[i - 1], "@", s.n_v[k]);
			r = sh_zfs_destroy(z, snap, e);
			free(snap);
		}
		names_free(&s);
		if (r == 0)
			r = sh_zfs_destroy(z, t.n_v[i - 1], e);
	}
	names_free(&t);
	return (r);
}

/*
 * Whether a snapshot of DS holds shtetl:kind create or update: 1, 0,
 * -1; the newest such, its name after the @ into SNAP and its createtxg
 * into *TXG, the version's place among its house's (m5-restore,
 * PROPOSAL): a restore's update snapshot makes the version the newest.
 */
static int
complete(struct sh_zfs *z, const char *ds, char *snap, size_t len,
    uint64_t *txg, struct sh_err *e)
{
	struct names s = { NULL, 0 };
	char *name, kind[16];
	uint64_t g;
	size_t k;
	int r, got = 0;

	r = sh_zfs_snapshots(z, ds, name_add, &s, e);
	for (k = s.n_n; r == 0 && !got && k > 0; k--) {
		name = join(ds, "@", s.n_v[k - 1]);
		if ((r = sh_zfs_user(z, name, "shtetl:kind", kind,
		    sizeof (kind), e)) == 1) {
			r = 0;
		} else if (r == 0 && (strcmp(kind, "create") == 0 ||
		    strcmp(kind, "update") == 0) &&
		    (r = sh_zfs_snapinfo(z, name, &g, txg, e)) == 0) {
			got = 1;
			(void) snprintf(snap, len, "%s", s.n_v[k - 1]);
		}
		free(name);
	}
	names_free(&s);
	return (r < 0 ? -1 : got);
}

/* Where the house NAME is placed: <containers>/<name>, into BUF. */
static int
place(struct sh_zfs *z, const char *run, const char *name, char *buf,
    size_t len, struct sh_err *e)
{
	char *c = join(run, "/containers", ""), mp[1024];
	int r;

	if ((r = sh_zfs_native(z, c, "mountpoint", mp, sizeof (mp), e)) == 0)
		(void) snprintf(buf, len, "%s/%s", mp, name);
	free(c);
	return (r);
}

/* Whether ROOT is mounted at /, the system the host runs: 1, 0, -1. */
static int
booted(struct sh_zfs *z, const char *root, struct sh_err *e)
{
	char at[1024];
	int r;

	if ((r = sh_zfs_mounted(z, root, at, sizeof (at), e)) == 1)
		r = strcmp(at, "/") == 0;
	return (r);
}

int
sh_house_booted(const struct sh_house *h, char *root, size_t len,
    struct sh_err *e)
{
	char v[256];
	int r;

	if ((r = sh_host_root(root, len, e)) != 0 ||
	    (r = sh_zfs_user(h->h_env->he_z, root, "shtetl:house", v,
	    sizeof (v), e)) != 0)
		return (r < 0 ? -1 : 0);
	return (strcmp(v, h->h_name) == 0);
}

/*
 * Whether the host runs a version of the system H other than its
 * active one, booted by hand from the loader's menu: said to E, 1; 0;
 * -1. H's roll or restore would take its active version while the
 * host runs the other, so both are refused (SY16, ruled 2026-12-25).
 */
static int
other_booted(const struct sh_house *h, struct sh_err *e)
{
	char root[1024];
	int r;

	if ((r = sh_house_booted(h, root, sizeof (root), e)) != 1 ||
	    strcmp(root, h->h_active) == 0)
		return (r < 0 ? -1 : 0);
	sh_errf(e, "%s: the host runs %s", h->h_name,
	    strrchr(root, '/') + 1);
	return (1);
}

/*
 * A system's version ROOT unmounted where the host does not run it: a
 * system's versions are mounted at their own path only while an act
 * makes or reads them, and the one the host runs, at /, is not shtetl's
 * to unmount (m6-boot-envs).
 */
static int
sys_unmount(struct sh_zfs *z, const char *root, struct sh_err *e)
{
	int r;

	if ((r = booted(z, root, e)) == 0)
		r = tree_unmount(z, root, e);
	return (r < 0 ? -1 : 0);
}

/* The house NAME in the N of H, or NULL. */
static struct sh_house *
house_of(struct sh_house **h, size_t n, const char *name)
{
	size_t i;

	for (i = 0; i < n; i++) {
		if (strcmp(h[i]->h_name, name) == 0)
			return (h[i]);
	}
	return (NULL);
}

/*
 * A house NAME of KIND added to *HP in its place by name, starting
 * until its first act says otherwise: a start that ends at once, a
 * system's, asks the houses idle, and one not yet given its version
 * is not (m6-boot-envs).
 */
static struct sh_house *
house_add(struct sh_house ***hp, size_t *np, const char *name,
    enum sh_kind kind, const struct sh_houseenv *env)
{
	struct sh_house *h = sh_calloc(1, sizeof (*h));
	size_t i;

	h->h_name = sh_strdup(name);
	h->h_kind = kind;
	h->h_env = env;
	h->h_state = SH_H_STARTING;
	*hp = sh_realloc(*hp, (*np + 1) * sizeof (**hp));
	for (i = *np; i > 0 && strcmp((*hp)[i - 1]->h_name, name) > 0; i--)
		(*hp)[i] = (*hp)[i - 1];
	(*hp)[i] = h;
	(*np)++;
	return (h);
}

static void
house_free(struct sh_house *h)
{
	while (h->h_nclean > 0)
		free(h->h_clean[--h->h_nclean]);
	free(h->h_clean);
	while (h->h_nowed > 0)
		free(h->h_owed[--h->h_nowed]);
	free(h->h_owed);
	free(h->h_after);
	free(h->h_next);
	free(h->h_name);
	free(h->h_active);
	free(h->h_stall);
	free(h);
}

/* H taken out of *HP, and freed. */
static void
house_drop(struct sh_house ***hp, size_t *np, struct sh_house *h)
{
	size_t i;

	for (i = 0; (*hp)[i] != h; i++)
		;
	(void) memmove(&(*hp)[i], &(*hp)[i + 1],
	    (*np - i - 1) * sizeof (**hp));
	(*np)--;
	house_free(h);
}

/* H's log, <logdir>/H.log, opened with MODE for an act. */
static int
house_log(struct sh_house *h, const char *mode, struct sh_err *e)
{
	char path[1024];

	(void) snprintf(path, sizeof (path), "%s/%s.log", h->h_env->he_logdir,
	    h->h_name);
	if ((h->h_log = fopen(path, mode)) == NULL) {
		sh_errf(e, "%s: %s", path, strerror(errno));
		return (-1);
	}
	(void) setvbuf(h->h_log, NULL, _IOLBF, 0);
	sh_err_init(&h->h_lerr, h->h_log, "# ");
	return (0);
}

/* H's act over: its log closed. */
static void
act_over(struct sh_house *h)
{
	(void) fclose(h->h_log);
	h->h_log = NULL;
}

/*
 * H's act ended, the last thing its end does: active, the daemon told,
 * which asks every house to take the next version waiting, H, and any
 * that waited its turn on H's copy (sh_house_next).
 */
static void
idle(struct sh_house *h)
{
	if (h->h_state == SH_H_ACTIVE)
		h->h_env->he_idle(h->h_env->he_parg);
}

/* Where H's jail's block is: <jails>/H.conf, into BUF. */
static void
block_path(const struct sh_house *h, char *buf, size_t len)
{
	(void) snprintf(buf, len, "%s/%s.conf", h->h_env->he_jails,
	    h->h_name);
}

/*
 * REL, the recipe of KIND stored for NAME, of the snapshot SNAP of
 * ROOT's tree, into R: read through the snapshot of the dataset holding
 * it, the one of the tree mounted nearest above it; where ROOT is
 * mounted into MNT.
 */
static int
read_stored(struct sh_zfs *z, const char *root, const char *snap,
    const char *rel, enum sh_kind kind, const char *name, char *mnt,
    size_t len, struct sh_rec *rec, struct sh_err *e)
{
	char at[1024], best[1024], want[1100];
	struct names t;
	size_t i, k, n;
	int r;

	(void) memset(rec, 0, sizeof (*rec));
	if ((r = sh_zfs_mounted(z, root, mnt, len, e)) < 0)
		return (-1);
	if (r == 0) {
		sh_errf(e, "%s: not mounted", root);
		return (-1);
	}
	(void) snprintf(want, sizeof (want), "%s/%s", mnt, rel);
	(void) snprintf(best, sizeof (best), "%s", mnt);
	n = strlen(mnt);
	r = tree(z, root, &t, e);
	for (i = 1; r == 0 && i < t.n_n; i++) {
		if ((r = sh_zfs_mounted(z, t.n_v[i], at, sizeof (at),
		    e)) == 1 && (k = strlen(at)) > n &&
		    strncmp(want, at, k) == 0 && want[k] == '/') {
			(void) snprintf(best, sizeof (best), "%s", at);
			n = k;
		}
		r = r < 0 ? -1 : 0;
	}
	names_free(&t);
	if (r != 0)
		return (-1);
	return (sh_rec_stored(best, snap, want + n + 1, kind, name, rec, e));
}

/*
 * The recipe stored in H's active version into REC, read from its
 * create or update snapshot, which nothing in the jail could have
 * written (plan 5), as read_stored reads it; where the version's root
 * is mounted into ROOT.
 */
static int
stored(const struct sh_house *h, char *root, size_t len, struct sh_rec *rec,
    struct sh_err *e)
{
	struct sh_zfs *z = h->h_env->he_z;
	char snap[256];
	uint64_t txg;

	(void) memset(rec, 0, sizeof (*rec));
	snap[0] = '\0';
	if (complete(z, h->h_active, snap, sizeof (snap), &txg, e) < 0)
		return (-1);
	return (read_stored(z, h->h_active, snap, SH_SHAKEN_HOUSE, h->h_kind,
	    h->h_name, root, len, rec, e));
}

static void
cands_free(struct cand *c, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		free(c[i].c_name);
		free(c[i].c_house);
		free(c[i].c_rel);
		free(c[i].c_in);
		free(c[i].c_at);
		free(c[i].c_path);
	}
	free(c);
}

/*
 * Every dataset of every house's own data below RUN's data but its
 * placeholders, into *CP and *NP, none seen yet: its house, inherited
 * from data/H, its name, its path below data/H, and its place.
 */
static int
cands(struct sh_zfs *z, const char *run, struct cand **cp, size_t *np,
    struct sh_err *e)
{
	char *data = join(run, "/data", ""), cm[16], house[256], in[600];
	char at[1024];
	struct names tops = { NULL, 0 }, t;
	struct cand *c = NULL;
	size_t i, k, m, n = 0;
	int r, u;

	r = sh_zfs_children(z, data, name_add, &tops, e);
	for (i = 0; r == 0 && i < tops.n_n; i++) {
		r = tree(z, tops.n_v[i], &t, e);
		for (k = 1; r == 0 && k < t.n_n; k++) {
			if ((r = sh_zfs_native(z, t.n_v[k], "canmount", cm,
			    sizeof (cm), e)) != 0 || strcmp(cm, "off") == 0)
				continue;
			if ((u = sh_zfs_user(z, t.n_v[k], "shtetl:house",
			    house, sizeof (house), e)) != 0 ||
			    (u = sh_zfs_user(z, t.n_v[k], "shtetl:in", in,
			    sizeof (in), e)) != 0 || (u = sh_zfs_user(z,
			    t.n_v[k], "shtetl:at", at, sizeof (at), e)) != 0) {
				r = u < 0 ? -1 : 0;
				continue;
			}
			c = sh_realloc(c, (n + 1) * sizeof (*c));
			c[n].c_name = sh_strdup(t.n_v[k]);
			c[n].c_house = sh_strdup(house);
			c[n].c_rel = sh_strdup(t.n_v[k] +
			    strlen(tops.n_v[i]) + 1);
			/*
			 * one a hand made below another has that one's
			 * place, inherited: it is in it, at its own name
			 */
			for (m = n; m > 0 && !(below(t.n_v[k],
			    c[m - 1].c_name) && strcmp(in, c[m - 1].c_in) ==
			    0 && strcmp(at, c[m - 1].c_at) == 0); m--)
				;
			c[n].c_in = m > 0 ? join(house, ":", c[m - 1].c_rel) :
			    sh_strdup(in);
			c[n].c_at = sh_strdup(m > 0 ? t.n_v[k] +
			    strlen(c[m - 1].c_name) + 1 : at);
			c[n].c_path = NULL;
			c[n].c_ro = -1;
			n++;
		}
		names_free(&t);
	}
	names_free(&tops);
	free(data);
	if (r != 0) {
		cands_free(c, n);
		c = NULL;
		n = 0;
	}
	*cp = c;
	*np = n;
	return (r);
}

static int
cand_cmp(const void *a, const void *b)
{
	return (strcmp((*(struct cand *const *)a)->c_path,
	    (*(struct cand *const *)b)->c_path));
}

/* The dataset D of the house O among C's N, or NULL. */
static struct cand *
cand_of(struct cand *c, size_t n, const char *o, const char *d)
{
	size_t m;

	for (m = 0; m < n; m++) {
		if (strcmp(c[m].c_house, o) == 0 && strcmp(c[m].c_rel, d) == 0)
			return (&c[m]);
	}
	return (NULL);
}

/* The dataset among C's N that the K'th is placed in; N, in none. */
static size_t
cand_in(const struct cand *c, size_t n, size_t k)
{
	size_t i, len;

	for (i = 0; i < n; i++) {
		len = strlen(c[i].c_house);
		if (strncmp(c[k].c_in, c[i].c_house, len) == 0 &&
		    c[k].c_in[len] == ':' &&
		    strcmp(c[k].c_in + len + 1, c[i].c_rel) == 0)
			break;
	}
	return (i);
}

/*
 * Each dataset of another house that REQ, a recipe's requires, asks
 * for, seen read-only where it says, among the N candidates C. Refused:
 * "requires.O: D: no such dataset", O having none of that name.
 */
static int
cands_want(struct cand *c, size_t n, const struct sh_node *req,
    struct sh_err *e)
{
	const struct sh_node *ds;
	struct cand *m;
	const char *o, *d;
	size_t i, k;

	for (i = 0; req != NULL && i < req->sn_obj.ob_n; i++) {
		o = req->sn_obj.ob_v[i].pr_key;
		ds = wants(req, o);
		for (k = 0; ds != NULL && k < ds->sn_obj.ob_n; k++) {
			d = ds->sn_obj.ob_v[k].pr_key;
			if ((m = cand_of(c, n, o, d)) == NULL) {
				sh_errf(e, "requires.%s: %s: no such dataset",
				    o, d);
				return (-1);
			}
			/* its path, less the / it begins with */
			m->c_path = sh_strdup(
			    ds->sn_obj.ob_v[k].pr_val->sn_str + 1);
			m->c_ro = 1;
		}
	}
	return (0);
}

/*
 * What the house NAME's jail sees among the N candidates C (plan 7.3,
 * 7.5), each one's path in it and c_ro set, the rest's NULL and -1: its
 * own datasets, read-only where RO; each dataset of another house that
 * REQ, its recipe's requires, asks for, read-only; and every dataset
 * placed in one it sees, read-only where it is another house's.
 * Refused as cands_want refuses.
 */
static int
seen(struct cand *c, size_t n, const char *name, const struct sh_node *req,
    int ro, struct sh_err *e)
{
	size_t i, k;
	int more, own;

	for (i = 0; i < n; i++) {
		free(c[i].c_path);
		c[i].c_path = NULL;
		c[i].c_ro = -1;
	}
	if (cands_want(c, n, req, e) != 0)
		return (-1);
	for (more = 1; more; ) {
		more = 0;
		for (i = 0; i < n; i++) {
			own = strcmp(c[i].c_house, name) == 0;
			k = cand_in(c, n, i);
			if (c[i].c_path != NULL || (k == n ? !own :
			    c[k].c_path == NULL))
				continue;
			c[i].c_path = k == n ? sh_strdup(c[i].c_at) :
			    join(c[k].c_path, "/", c[i].c_at);
			c[i].c_ro = own ? ro : 1;
			more = 1;
		}
	}
	return (0);
}

/*
 * What the house NAME's jail sees (seen) among the candidates read
 * from RUN, into *CP and *NP, and those it sees into *VP and *NV, each
 * at its path in a jail (struct cand), sorted by path, so each comes
 * before any below it. Refused: what seen refuses; "PATH: seen from two
 * datasets".
 */
static int
sees(struct sh_zfs *z, const char *run, const char *name,
    const struct sh_node *req, int ro, struct cand **cp, size_t *np,
    struct cand ***vp, size_t *nv, struct sh_err *e)
{
	struct cand **v = NULL;
	size_t i, k = 0;
	int r;

	*cp = NULL;
	*np = 0;
	if ((r = cands(z, run, cp, np, e)) == 0)
		r = seen(*cp, *np, name, req, ro, e);
	for (i = 0; r == 0 && i < *np; i++) {
		if ((*cp)[i].c_ro < 0)
			continue;
		v = sh_realloc(v, (k + 1) * sizeof (*v));
		v[k++] = &(*cp)[i];
	}
	if (k > 0)
		qsort(v, k, sizeof (*v), cand_cmp);
	for (i = 1; r == 0 && i < k; i++) {
		if (strcmp(v[i]->c_path, v[i - 1]->c_path) == 0) {
			sh_errf(e, "%s: seen from two datasets", v[i]->c_path);
			r = -1;
		}
	}
	*vp = v;
	*nv = k;
	return (r);
}

/*
 * The views of the house NAME's jail, into *WP: what it sees (sees),
 * each mounted on the host where it is not, whatever house it is, so
 * that the houses start in any order. Refused: what sees refuses.
 */
static int
house_views(struct sh_zfs *z, const char *run, const char *name,
    const struct sh_node *req, int ro, struct views **wp, struct sh_err *e)
{
	struct views *w = sh_calloc(1, sizeof (*w));
	struct cand *c, **v;
	char at[1024];
	size_t i, n, nv;
	int r;

	r = sees(z, run, name, req, ro, &c, &n, &v, &nv, e);
	for (i = 0; r == 0 && i < nv; i++) {
		if ((r = sh_zfs_mount(z, v[i]->c_name, e)) == 0 &&
		    (r = sh_zfs_mounted(z, v[i]->c_name, at, sizeof (at),
		    e)) == 0) {
			sh_errf(e, "%s: not mounted", v[i]->c_name);
			r = -1;
		}
		if (r < 0)
			break;
		r = 0;
		w->vw_v = sh_realloc(w->vw_v, (w->vw_n + 1) *
		    sizeof (*w->vw_v));
		w->vw_s = sh_realloc(w->vw_s, (2 * w->vw_n + 2) *
		    sizeof (*w->vw_s));
		w->vw_h = sh_realloc(w->vw_h, (w->vw_n + 1) *
		    sizeof (*w->vw_h));
		w->vw_s[2 * w->vw_n] = sh_strdup(at);
		w->vw_s[2 * w->vw_n + 1] = sh_strdup(v[i]->c_path);
		w->vw_h[w->vw_n] = sh_strdup(v[i]->c_house);
		w->vw_v[w->vw_n].v_src = w->vw_s[2 * w->vw_n];
		w->vw_v[w->vw_n].v_rel = w->vw_s[2 * w->vw_n + 1];
		w->vw_v[w->vw_n].v_ro = v[i]->c_ro;
		w->vw_n++;
	}
	free(v);
	cands_free(c, n);
	if (r != 0) {
		views_free(w);
		w = NULL;
	}
	*wp = w;
	return (r);
}

/* H's active version's recipe into REC, and its requires into *REQ. */
static int
house_rec(const struct sh_house *h, struct sh_rec *rec,
    const struct sh_node **req, struct sh_err *e)
{
	char root[1024];
	int r;

	r = stored(h, root, sizeof (root), rec, e);
	*req = r == 0 ? sh_obj_get(rec->rc_merged, "requires") : NULL;
	return (r);
}

int
sh_house_sees(struct sh_house *h, struct sh_seen **sp, size_t *np,
    struct sh_err *e)
{
	struct sh_seen *s = NULL;
	const struct sh_node *req;
	struct sh_rec rec;
	struct cand *c = NULL, **v = NULL;
	size_t i, k, nc = 0, nv = 0;
	int r = 0;

	(void) memset(&rec, 0, sizeof (rec));

	if (h->h_kind != SH_SYSTEM && h->h_active != NULL)
		r = house_rec(h, &rec, &req, e) != 0 ? -1 : sees(
		    h->h_env->he_z, h->h_env->he_run, h->h_name, req, 0, &c,
		    &nc, &v, &nv, e);
	if (r != 0)
		nv = 0;
	if (nv > 0)
		s = sh_calloc(nv, sizeof (*s));
	for (i = 0; i < nv; i++) {
		s[i].ss_ds = sh_strdup(v[i]->c_name);
		s[i].ss_house = sh_strdup(v[i]->c_house);
		s[i].ss_data = sh_strdup(v[i]->c_rel);
		s[i].ss_at = sh_strdup(v[i]->c_path);
		k = cand_in(c, nc, (size_t)(v[i] - c));
		s[i].ss_in = sh_strdup(k < nc && strcmp(c[k].c_house,
		    v[i]->c_house) != 0 ? c[k].c_house : "");
		s[i].ss_ro = v[i]->c_ro;
	}
	free(v);
	cands_free(c, nc);
	sh_rec_free(&rec);
	*sp = s;
	*np = nv;
	return (r);
}

void
sh_seen_free(struct sh_seen *s, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		free(s[i].ss_ds);
		free(s[i].ss_house);
		free(s[i].ss_data);
		free(s[i].ss_at);
		free(s[i].ss_in);
	}
	free(s);
}

/* shtetl.conf as it is now, its built-in values where there is no zconfig. */
static int
site_now(const struct sh_houseenv *env, struct sh_site *s, struct sh_err *e)
{
	char path[1024];
	int r;

	if (env->he_config == NULL) {
		s->ss_merged = sh_site_builtins(e);
		return (0);
	}
	if ((r = sh_zfs_mounted(env->he_z, env->he_config, path,
	    sizeof (path), e)) == 0)
		sh_errf(e, "%s: not mounted", env->he_config);
	return (r == 1 ? sh_site_load(path, s, e) : -1);
}

/*
 * The jail's block written from the active version's recipe, its views
 * those of the house's own data and of what it requires (house_views):
 * each one's directory made first, never through a link, in the
 * version's tree or, nested, in the dataset it is nested in
 * (sh_views_dirs, plan 7.3, 7.5).
 */
static int
start_block(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_house *h = arg;
	char root[1024], file[1024], *options = NULL;
	struct views *w = NULL;
	struct sh_site site;
	struct sh_rec rec;
	size_t len;
	int r = -1;

	(void) j;
	if (site_now(h->h_env, &site, e) != 0)
		return (-1);
	block_path(h, file, sizeof (file));
	if (stored(h, root, sizeof (root), &rec, e) == 0 &&
	    house_views(h->h_env->he_z, h->h_env->he_run, h->h_name,
	    sh_obj_get(rec.rc_merged, "requires"), 0, &w, e) == 0 &&
	    sh_views_dirs(root, w->vw_v, w->vw_n, e) == 0 &&
	    (options = sh_rec_piece(&rec, "jail.options", &len, e)) != NULL)
		r = sh_jail_write(file, h->h_name, root,
		    sh_site_interface(&site), options, w->vw_v, w->vw_n, e);
	if (r == 0 && h->h_make != NULL)
		h->h_make->hm_block = 1;
	free(options);
	views_free(w);
	sh_rec_free(&rec);
	sh_site_free(&site);
	return (r);
}

/*
 * A going back to a save, shtetl:back on H's version naming it, done or
 * gone on with (restore-save): each dataset of its own data, DATA, then
 * of the version, rolled back to it, and the mark let go. The save is
 * the newest there is, and the jail is not running.
 */
static int
start_back(struct sh_house *h, const char *data, struct sh_err *e)
{
	struct sh_zfs *z = h->h_env->he_z;
	const char *root[2] = { data, h->h_active };
	struct names t;
	char save[256];
	size_t i, w;
	int r;

	if ((r = sh_zfs_user(z, h->h_active, "shtetl:back", save,
	    sizeof (save), e)) != 0)
		return (r < 0 ? -1 : 0);
	for (w = 0; r == 0 && w < 2; w++) {
		r = tree(z, root[w], &t, e);
		for (i = 0; r == 0 && i < t.n_n; i++)
			r = sh_zfs_rollback(z, t.n_v[i], save, e);
		names_free(&t);
	}
	return (r == 0 ? sh_zfs_inherit(z, h->h_active, "shtetl:back", e) :
	    -1);
}

/*
 * The trim (plan 7.1, PROPOSAL): each dataset of the house's own data
 * trimmed back to its active version's line, before its jail starts.
 * Only a revert leaves anything past it.
 */
static int
start_trim(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_house *h = arg;
	struct sh_zfs *z = h->h_env->he_z;
	char *data = data_of(h->h_env, h->h_name);
	struct names t = { NULL, 0 };
	struct sh_line l;
	size_t i;
	int r;

	(void) j;
	(void) memset(&l, 0, sizeof (l));
	if ((r = start_back(h, data, e)) == 0 &&
	    (r = sh_line_read(z, h->h_active, &l, e)) >= 0)
		r = tree(z, data, &t, e);
	for (i = 0; r == 0 && i < t.n_n; i++)
		r = sh_trim(z, t.n_v[i], sh_line_later, &l, e);
	names_free(&t);
	sh_line_free(&l);
	free(data);
	return (r);
}

/* A system's start: its active version unmounted (sys_unmount). */
static int
start_system(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_house *h = arg;

	(void) j;
	return (sys_unmount(h->h_env->he_z, h->h_active, e));
}

/*
 * A start's steps added to H's job: the trim, then the block and
 * jail -c; a system's, start_system (plan 7.3, m6-boot-envs). In
 * outer space no jail runs (m6-outer-space).
 */
static void
start_steps(struct sh_house *h)
{
	char file[1024];

	sh_job_call(&h->h_job, "trim", start_trim, h);
	if (h->h_kind == SH_SYSTEM) {
		sh_job_call(&h->h_job, "unmount", start_system, h);
		return;
	}
	if (h->h_env->he_outer)
		return;
	block_path(h, file, sizeof (file));
	sh_job_call(&h->h_job, "block", start_block, h);
	sh_jail_start(&h->h_job, file, h->h_name);
}

/*
 * H's stop added to J (plan 7.3): its jail stopped; a system the host
 * does not run has nothing running, and nothing to stop (m6-boot-envs).
 */
static void
stop_steps(struct sh_job *j, struct sh_house *h)
{
	char file[1024];

	if (h->h_kind == SH_SYSTEM)
		return;
	block_path(h, file, sizeof (file));
	sh_jail_stop(j, file, h->h_name);
}

static void house_start(struct sh_house *h);

/*
 * H started, or held by one it requires whose own start is not over,
 * which starts it then (start_next). None requires one made after it,
 * so none waits for itself.
 */
static void
start_after(struct sh_house *h)
{
	struct sh_house *o;

	while (h->h_nafter > 0) {
		o = h->h_after[--h->h_nafter];
		if (o->h_state != SH_H_STARTING && o->h_state != SH_H_HELD)
			continue;
		h->h_state = SH_H_HELD;
		h->h_hold = o;
		o->h_next = sh_realloc(o->h_next, (o->h_nnext + 1) *
		    sizeof (*o->h_next));
		o->h_next[o->h_nnext++] = h;
		return;
	}
	h->h_hold = NULL;
	house_start(h);
}

/*
 * A start or an upgrade over: the house active, WHY said where it
 * failed; an upgrade's snapshot told to the beam; the houses its start
 * held let on.
 */
static void
act_end(struct sh_job *j, const char *why, void *arg)
{
	struct sh_house *h = arg;

	(void) j;
	if (why != NULL) {
		sh_errf(h->h_env->he_err, "house %s: %s", h->h_name, why);
		sh_errf(&h->h_lerr, "failed: %s", why);
	}
	h->h_state = SH_H_ACTIVE;
	act_over(h);
	while (h->h_nnext > 0)
		start_after(h->h_next[--h->h_nnext]);
	idle(h);
}

/* Outer space's entry's arguments (m6-outer-space). */
struct outer {
	struct sh_zfs	*o_z;
	const char	*o_act;
	const char	*o_house;
	const char	*o_version;
};

static int
outer_step(struct sh_job *j, void *arg, struct sh_err *e)
{
	const struct outer *o = arg;

	(void) j;
	return (sh_outer_enter(o->o_z, o->o_act, o->o_house, o->o_version,
	    e));
}

/*
 * H's job, initialized, run as the entry into outer space for ACT,
 * VERSION a restore's: a step forked at once by sh_job_run, the child
 * taking its arguments from this stack.
 */
static void
outer(struct sh_house *h, const char *act, const char *version)
{
	struct outer o = { h->h_env->he_z, act, h->h_name, version };

	sh_job_fork(&h->h_job, "outer space", outer_step, &o);
	sh_job_run(&h->h_job, h->h_env->he_kq);
}

/*
 * H's ACT, VERSION a restore's, asked of the system the host runs:
 * STATE until outer space's entry is over (act_end). -1, said to E.
 */
static int
enter(struct sh_house *h, enum sh_hstate state, const char *act,
    const char *version, struct sh_err *e)
{
	if (house_log(h, "a", e) != 0)
		return (-1);
	h->h_state = state;
	sh_job_init(&h->h_job, h->h_log, act_end, h);
	outer(h, act, version);
	return (0);
}

/*
 * H's jail stopped where it runs and started again by a job of its own,
 * its block written again (m5-nest): a revert held it.
 */
static void
house_restart(struct sh_house *h)
{
	const struct sh_houseenv *env = h->h_env;
	char file[1024];

	h->h_hold = NULL;
	h->h_state = SH_H_ACTIVE;
	if (house_log(h, "a", env->he_err) != 0)
		return;
	h->h_state = SH_H_STARTING;
	sh_errf(&h->h_lerr, "restart");
	sh_job_init(&h->h_job, h->h_log, act_end, h);
	block_path(h, file, sizeof (file));
	sh_jail_stop(&h->h_job, file, h->h_name);
	start_steps(h);
	sh_job_run(&h->h_job, env->he_kq);
}

/*
 * The views that the creates of the houses H is owed added to its
 * running jail (Q-N3 (b), plan 7.5): each view of such a house's
 * dataset that is not mounted at its path below the jail's root
 * already, as a start since the create has mounted it, mounted there
 * read-only where the jail runs (sh_jail_mount), its directory made
 * first; then the block written with every view (start_block), so
 * that the jail's stop takes them away. What H is owed is taken.
 */
static int
views_mount(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_house *h = arg;
	char root[1024], dst[2048];
	struct statfs *mt;
	struct views *w = NULL;
	struct sh_rec rec;
	size_t i, k, c = 0;
	int r = -1;

	if (stored(h, root, sizeof (root), &rec, e) == 0 &&
	    (r = house_views(h->h_env->he_z, h->h_env->he_run, h->h_name,
	    sh_obj_get(rec.rc_merged, "requires"), 0, &w, e)) == 0 &&
	    (r = sh_views_dirs(root, w->vw_v, w->vw_n, e)) == 0 &&
	    (c = (size_t)getmntinfo(&mt, MNT_NOWAIT)) == 0) {
		sh_errf(e, "getmntinfo: %s", strerror(errno));
		r = -1;
	}
	for (i = 0; r == 0 && i < w->vw_n; i++) {
		for (k = 0; k < h->h_nowed &&
		    strcmp(h->h_owed[k], w->vw_h[i]) != 0; k++)
			;
		if (k == h->h_nowed)
			continue;
		(void) snprintf(dst, sizeof (dst), "%s/%s", root,
		    w->vw_v[i].v_rel);
		for (k = 0; k < c && strcmp(mt[k].f_mntonname, dst) != 0; k++)
			;
		if (k == c)
			sh_jail_mount(j, h->h_name, w->vw_v[i].v_src, dst);
	}
	if (r == 0)
		sh_job_call(j, "block", start_block, h);
	while (h->h_nowed > 0)
		free(h->h_owed[--h->h_nowed]);
	views_free(w);
	sh_rec_free(&rec);
	return (r);
}

/* What H is owed mounted by a job of its own (views_mount). */
static void
house_mounts(struct sh_house *h)
{
	const struct sh_houseenv *env = h->h_env;

	if (house_log(h, "a", env->he_err) != 0)
		return;
	h->h_state = SH_H_STARTING;
	sh_errf(&h->h_lerr, "views");
	sh_job_init(&h->h_job, h->h_log, act_end, h);
	sh_job_call(&h->h_job, "views", views_mount, h);
	sh_job_run(&h->h_job, env->he_kq);
}

/* A zfs_rebase run's record as a dataset itself holds it. */
struct record {
	int	rc_open;		/* zfs_rebase:tag there */
	char	rc_phase[32];
};

static int
record_one(void *arg, const char *prop, const char *value)
{
	struct record *rc = arg;

	if (strcmp(prop, SH_REBASE_TAG) == 0)
		rc->rc_open = 1;
	else if (strcmp(prop, SH_REBASE_PHASE) == 0)
		(void) snprintf(rc->rc_phase, sizeof (rc->rc_phase), "%s",
		    value);
	return (0);
}

/*
 * The steps aborting every open zfs_rebase run on the tree ROOT, found
 * by its record, zfs_rebase:tag set on a dataset itself, added to J:
 * one --abort, two where the run is in applying2, whose first --abort
 * steps back to the conflicts gate, holds and all (zfs_rebase(8)).
 */
static void
aborts(struct sh_job *j, struct sh_zfs *z, const char *root,
    struct sh_err *e)
{
	const char *argv[3] = { "--abort", NULL, NULL };
	struct record rc;
	struct names t;
	size_t i;

	if (tree(z, root, &t, e) == 0) {
		for (i = 0; i < t.n_n; i++) {
			(void) memset(&rc, 0, sizeof (rc));
			if (sh_zfs_props(z, t.n_v[i], record_one, &rc,
			    e) != 0 || !rc.rc_open)
				continue;
			argv[1] = t.n_v[i];
			sh_rebase(j, "abort", argv);
			if (strcmp(rc.rc_phase, "applying2") == 0)
				sh_rebase(j, "abort", argv);
		}
	}
	names_free(&t);
}

/*
 * A walk of a version's root's own properties: its shtetl:making, the
 * version its house is making from it (m5-owned), into *ARG. Read as
 * the root itself holds it, as zfs_rebase reads its record: the root's
 * children inherit it, and an inherited value names nothing.
 */
static int
making_one(void *arg, const char *prop, const char *value)
{
	char **m = arg;

	if (strcmp(prop, "shtetl:making") == 0)
		*m = sh_strdup(value);
	return (0);
}

/*
 * The versions a crash left incomplete destroyed, after their aborts,
 * one a clone form's abort took away already passed by; then the
 * marker naming one of them let go. It is on the active version, the
 * one that version was being made from: nothing has made one since.
 */
static int
house_clean(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_house *h = arg;
	struct sh_zfs *z = h->h_env->he_z;
	const char *v;
	int r = 0;

	(void) j;
	while (r == 0 && h->h_nclean > 0) {
		v = h->h_clean[h->h_nclean - 1];
		if (!exists(z, v) || (r = tree_destroy(z, v, e)) == 0)
			free(h->h_clean[--h->h_nclean]);
	}
	if (r == 0)
		r = sh_zfs_inherit(z, h->h_active, "shtetl:making", e);
	return (r);
}

/*
 * H's jail started from its active version, a job of its own; then
 * the versions a crash left incomplete, the open zfs_rebase runs on
 * them aborted first, destroyed.
 */
static void
house_start(struct sh_house *h)
{
	const struct sh_houseenv *env = h->h_env;
	size_t i;

	if (house_log(h, "a", env->he_err) != 0)
		return;
	h->h_state = SH_H_STARTING;
	sh_job_init(&h->h_job, h->h_log, act_end, h);
	start_steps(h);
	for (i = 0; i < h->h_nclean; i++)
		aborts(&h->h_job, env->he_z, h->h_clean[i], &h->h_lerr);
	if (h->h_nclean > 0)
		sh_job_call(&h->h_job, "clean", house_clean, h);
	sh_job_run(&h->h_job, env->he_kq);
}

/* What a house's start found of one version. */
struct hver {
	char		*hv_root;
	char		*hv_house;
	uint64_t	hv_txg;		/* its newest update's, or create's */
};

/*
 * The version ROOT of its house HV made active: placed, mounted, where
 * a crash or a step left it at its own path or unmounted. A system's is
 * neither, its start unmounting it (start_system).
 */
static int
activate(struct sh_zfs *z, const char *run, struct sh_house *h,
    const char *root, struct sh_err *e)
{
	char want[1024], mp[1024];
	int r;

	if (h->h_kind == SH_SYSTEM) {
		h->h_active = sh_strdup(root);
		return (0);
	}
	if ((r = place(z, run, h->h_name, want, sizeof (want), e)) == 0 &&
	    (r = sh_zfs_native(z, root, "mountpoint", mp, sizeof (mp),
	    e)) == 0 && strcmp(mp, want) != 0)
		r = sh_zfs_set(z, root, "mountpoint", want, e);
	if (r == 0)
		r = tree_mount(z, root, e);
	if (r == 0)
		h->h_active = sh_strdup(root);
	return (r);
}

/*
 * ROOT, a version of H not its newest, unmounted, since only the active
 * version is (plan 7.1), and given back its own path where a swap a
 * crash cut short left it at <containers>/<house> (W12, H14); a
 * system's, unmounted where the host does not run it (sys_unmount).
 */
static int
put_back(struct sh_zfs *z, const char *run, const struct sh_house *h,
    const char *root, struct sh_err *e)
{
	char want[1024], mp[1024];

	if (h->h_kind == SH_SYSTEM)
		return (sys_unmount(z, root, e));
	if (tree_unmount(z, root, e) != 0 ||
	    place(z, run, h->h_name, want, sizeof (want), e) != 0 ||
	    sh_zfs_native(z, root, "mountpoint", mp, sizeof (mp), e) != 0)
		return (-1);
	if (strcmp(mp, want) == 0)
		return (sh_zfs_inherit(z, root, "mountpoint", e));
	return (0);
}

/* The house NAME of KIND of *HP, added where it is not, failed. */
static void
house_fail(struct sh_house ***hp, size_t *np, const char *name,
    enum sh_kind kind, const struct sh_houseenv *env)
{
	struct sh_house *h;

	if ((h = house_of(*hp, *np, name)) == NULL)
		h = house_add(hp, np, name, kind, env);
	h->h_state = SH_H_FAILED;
}

/*
 * The houses of HS whose starts H's waits for, those its active version's
 * recipe requires, into H's after. A recipe not read is its start's to
 * say.
 */
static void
after(struct sh_house *h, struct sh_house **hs, size_t n)
{
	const struct sh_node *req;
	struct sh_house *o;
	struct sh_rec rec;
	struct sh_err q;
	char *buf = NULL;
	size_t i, len = 0;
	FILE *f;

	f = sh_memstream(&buf, &len);
	sh_err_init(&q, f, "");
	(void) house_rec(h, &rec, &req, &q);
	(void) fclose(f);
	free(buf);
	for (i = 0; req != NULL && i < req->sn_obj.ob_n; i++) {
		if ((o = house_of(hs, n, req->sn_obj.ob_v[i].pr_key)) == NULL)
			continue;
		h->h_after = sh_realloc(h->h_after, (h->h_nafter + 1) *
		    sizeof (*h->h_after));
		h->h_after[h->h_nafter++] = o;
	}
	sh_rec_free(&rec);
}

int
sh_houses_start(const struct sh_houseenv *env, struct sh_house ***hp,
    size_t *np, struct sh_err *e)
{
	char *c, *made, house[256], snap[256], pfx[300], stall[1024];
	struct sh_zfs *z = env->he_z;
	struct names tops = { NULL, 0 }, cut = { NULL, 0 };
	struct names cuth = { NULL, 0 }, copies = { NULL, 0 };
	struct names own = { NULL, 0 }, mk = { NULL, 0 };
	struct names datas = { NULL, 0 };
	struct hver *v = NULL;
	struct sh_house *h;
	struct sh_err he;
	enum sh_kind kind;
	uint64_t txg;
	size_t i, k, n = 0, nc;
	int r, best, got;

	*hp = NULL;
	*np = 0;
	/* nothing rolls yet: a copy a roll left mounted is unmounted */
	c = join(env->he_run, "/foundations", "");
	if (sh_zfs_children(z, c, name_add, &copies, env->he_err) == 0) {
		for (i = 0; i < copies.n_n; i++)
			(void) tree_unmount(z, copies.n_v[i], env->he_err);
	}
	names_free(&copies);
	free(c);
	/* the containers' versions, then from NC on the systems' */
	c = join(env->he_run, "/containers", "");
	r = sh_zfs_children(z, c, name_add, &tops, e);
	nc = tops.n_n;
	free(c);
	c = join(env->he_run, "/systems", "");
	if (r == 0)
		r = sh_zfs_children(z, c, name_add, &tops, e);
	/*
	 * What ZFS refuses of one house is said once, to the sink, "house
	 * H: why", and the house is left out; the rest go on (ruled
	 * 2026-11-05, Q-H1). Each version's shtetl:house into OWN, "" for
	 * none, and what its root names making, shtetl:making, into MK
	 */
	for (i = 0; r == 0 && i < tops.n_n; i++) {
		made = NULL;
		kind = i < nc ? SH_CONTAINER : SH_SYSTEM;
		if (sh_zfs_user(z, tops.n_v[i], "shtetl:house", house,
		    sizeof (house), env->he_err) != 0) {
			house[0] = '\0';
		} else {
			(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ",
			    env->he_err->se_prefix, house);
			sh_err_init(&he, env->he_err->se_out, pfx);
			if (sh_zfs_props(z, tops.n_v[i], making_one, &made,
			    &he) != 0)
				house_fail(hp, np, house, kind, env);
		}
		(void) name_add(&own, house);
		(void) name_add(&mk, made != NULL ? made : "");
		free(made);
	}
	for (i = 0; r == 0 && i < tops.n_n; i++) {
		/*
		 * a version a house is making is that house's, whatever its
		 * own properties say: a roll's clone form or a restore's
		 * stream made it before its shtetl:house (m5-owned)
		 */
		for (k = 0; k < tops.n_n &&
		    strcmp(mk.n_v[k], tops.n_v[i]) != 0; k++)
			;
		(void) snprintf(house, sizeof (house), "%s",
		    own.n_v[k < tops.n_n ? k : i]);
		if (house[0] == '\0' || ((h = house_of(*hp, *np, house)) !=
		    NULL && h->h_state == SH_H_FAILED))
			continue;
		(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ",
		    env->he_err->se_prefix, house);
		sh_err_init(&he, env->he_err->se_out, pfx);
		kind = i < nc ? SH_CONTAINER : SH_SYSTEM;
		if ((got = complete(z, tops.n_v[i], snap, sizeof (snap), &txg,
		    &he)) == 0) {
			/* a create, a roll or a restore a crash cut short */
			(void) name_add(&cut, tops.n_v[i]);
			(void) name_add(&cuth, house);
			continue;
		}
		if (got < 0) {
			house_fail(hp, np, house, kind, env);
			continue;
		}
		v = sh_realloc(v, (n + 1) * sizeof (*v));
		v[n].hv_root = sh_strdup(tops.n_v[i]);
		v[n].hv_house = sh_strdup(house);
		v[n++].hv_txg = txg;
		if (h == NULL)
			(void) house_add(hp, np, house, kind, env);
	}
	/*
	 * An incomplete version: a house's, a roll cut short, cleaned by its
	 * start's job, which can abort the runs open on it; one with no
	 * complete version beside it, a create cut short, which opened none,
	 * destroyed now
	 */
	for (i = 0; r == 0 && i < cut.n_n; i++) {
		if ((h = house_of(*hp, *np, cuth.n_v[i])) != NULL) {
			if (h->h_state != SH_H_FAILED) {
				h->h_clean = sh_realloc(h->h_clean,
				    (h->h_nclean + 1) * sizeof (char *));
				h->h_clean[h->h_nclean++] =
				    sh_strdup(cut.n_v[i]);
			}
			continue;
		}
		(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ",
		    env->he_err->se_prefix, cuth.n_v[i]);
		sh_err_init(&he, env->he_err->se_out, pfx);
		(void) tree_destroy(z, cut.n_v[i], &he);
	}
	/*
	 * The own data of a house with no complete version, a create cut
	 * short, destroyed with it (m5-own-line, Y7)
	 */
	free(c);
	c = join(env->he_run, "/data", "");
	if (r == 0 && sh_zfs_children(z, c, name_add, &datas,
	    env->he_err) == 0) {
		for (i = 0; i < datas.n_n; i++) {
			if (sh_zfs_user(z, datas.n_v[i], "shtetl:house", house,
			    sizeof (house), env->he_err) != 0 ||
			    house_of(*hp, *np, house) != NULL)
				continue;
			(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ",
			    env->he_err->se_prefix, house);
			sh_err_init(&he, env->he_err->se_out, pfx);
			(void) tree_destroy(z, datas.n_v[i], &he);
		}
	}
	names_free(&datas);
	for (i = 0; r == 0 && i < *np; i++) {
		h = (*hp)[i];
		if (h->h_state == SH_H_FAILED)
			continue;
		best = -1;
		for (k = 0; k < n; k++) {
			if (strcmp(v[k].hv_house, h->h_name) == 0 &&
			    (best < 0 || v[k].hv_txg > v[best].hv_txg))
				best = (int)k;
		}
		(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ",
		    env->he_err->se_prefix, h->h_name);
		sh_err_init(&he, env->he_err->se_out, pfx);
		got = 0;
		for (k = 0; got == 0 && k < n; k++) {
			if ((int)k != best &&
			    strcmp(v[k].hv_house, h->h_name) == 0)
				got = put_back(z, env->he_run, h,
				    v[k].hv_root, &he);
		}
		if (got == 0 &&
		    activate(z, env->he_run, h, v[best].hv_root, &he) == 0 &&
		    (got = sh_zfs_user(z, h->h_active, "shtetl:stall", stall,
		    sizeof (stall), &he)) >= 0) {
			if (got == 0)
				h->h_stall = sh_strdup(stall);
			/*
			 * a marker naming no version left to clean, none made
			 * or one complete, a swap a crash cut short, let go;
			 * the clean lets go of one naming a version it destroys
			 */
			for (k = 0; k < tops.n_n; k++) {
				if (mk.n_v[k][0] != '\0' &&
				    strcmp(own.n_v[k], h->h_name) == 0 &&
				    !names_have(&cut, mk.n_v[k]))
					(void) sh_zfs_inherit(z, tops.n_v[k],
					    "shtetl:making", &he);
			}
			after(h, *hp, *np);
		} else {
			h->h_state = SH_H_FAILED;
		}
	}
	for (i = 0; r == 0 && i < *np; i++) {
		if ((*hp)[i]->h_state == SH_H_STARTING)
			start_after((*hp)[i]);
	}
	names_free(&own);
	names_free(&mk);
	names_free(&cut);
	names_free(&cuth);
	for (k = 0; k < n; k++) {
		free(v[k].hv_root);
		free(v[k].hv_house);
	}
	free(v);
	names_free(&tops);
	free(c);
	return (r);
}

void
sh_houses_free(struct sh_house **h, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		sh_house_stop(h[i]);
		house_free(h[i]);
	}
	free(h);
}

static void
make_free(struct sh_hmake *m)
{
	free(m->hm_fds);
	free(m->hm_newest);
	free(m->hm_root);
	free(m->hm_head);
	sh_rec_free(&m->hm_base);
	sh_rec_free(&m->hm_recipe);
	sh_node_free(m->hm_given);
	views_free(m->hm_views);
	free(m);
}

/*
 * Every other house of HS whose jail sees one of H's datasets, nested
 * in what it sees, owed H's views, mounted into its jail when it is
 * next idle (m5-nest, Q-N3 (b)); one being made sees them when it
 * starts. A recipe not read, or views refused, said to H's log.
 */
static void
owe_views(struct sh_house **hs, size_t n, struct sh_house *h)
{
	const struct sh_houseenv *env = h->h_env;
	struct sh_house *o;
	const struct sh_node *req;
	struct sh_rec rec;
	struct views *w;
	size_t i, k;

	/* a system requires nothing (plan 7.1): it sees no house's data */
	for (i = 0; i < n; i++) {
		o = hs[i];
		if (o == h || o->h_kind == SH_SYSTEM || o->h_make != NULL ||
		    o->h_state == SH_H_FAILED)
			continue;
		if (house_rec(o, &rec, &req, &h->h_lerr) == 0 &&
		    house_views(env->he_z, env->he_run, o->h_name, req, 0,
		    &w, &h->h_lerr) == 0) {
			for (k = 0; k < w->vw_n &&
			    strcmp(w->vw_h[k], h->h_name) != 0; k++)
				;
			if (k < w->vw_n) {
				o->h_owed = sh_realloc(o->h_owed,
				    (o->h_nowed + 1) * sizeof (*o->h_owed));
				o->h_owed[o->h_nowed++] = sh_strdup(h->h_name);
			}
			views_free(w);
		}
		sh_rec_free(&rec);
	}
}

/*
 * The create over: the house active and its jail started, or the
 * version and the block it wrote destroyed and the house taken away
 * again, WHY said.
 */
static void
make_end(struct sh_job *j, const char *why, void *arg)
{
	struct sh_hmake *m = arg;
	struct sh_house *h = m->hm_h;
	const struct sh_houseenv *env = h->h_env;
	char file[1024], *data;

	(void) j;
	h->h_make = NULL;
	if (why == NULL) {
		sh_errf(&h->h_lerr, "version %s", h->h_active);
		h->h_state = SH_H_ACTIVE;
		owe_views(*m->hm_list, *m->hm_n, h);
		act_over(h);
		make_free(m);
		/* the version on to the lake now, not at the next period */
		env->he_beam(env->he_parg);
		idle(h);
		return;
	}
	sh_errf(env->he_err, "house %s: %s", h->h_name, why);
	sh_errf(&h->h_lerr, "failed: %s", why);
	block_path(h, file, sizeof (file));
	if (m->hm_block && unlink(file) != 0)
		sh_errf(&h->h_lerr, "%s: %s", file, strerror(errno));
	if (m->hm_root != NULL &&
	    tree_destroy(env->he_z, m->hm_root, &h->h_lerr) != 0)
		sh_errf(&h->h_lerr, "not destroyed");
	data = data_of(env, h->h_name);
	if (m->hm_data && tree_destroy(env->he_z, data, &h->h_lerr) != 0)
		sh_errf(&h->h_lerr, "%s: not destroyed", data);
	free(data);
	act_over(h);
	house_drop(m->hm_list, m->hm_n, h);
	make_free(m);
}

static int make_snapshot(struct sh_job *j, void *arg, struct sh_err *e);
static int make_place(struct sh_job *j, void *arg, struct sh_err *e);

static int
pair_cmp(const void *a, const void *b)
{
	return (strcmp(((const struct sh_pair *)a)->pr_key,
	    ((const struct sh_pair *)b)->pr_key));
}

/*
 * Where the entry K of DSS, a recipe's datasets, is placed: in the
 * nearest dataset its mount point is inside of, one of the N candidates
 * C that the house NAME will see or another of its own, HOUSE:NAME into
 * IN, or "none"; the path there, returned.
 */
static const char *
place_of(const struct cand *c, size_t n, const char *name,
    const struct sh_node *dss, size_t k, char *in, size_t len)
{
	const char *at = dss->sn_obj.ob_v[k].pr_val->sn_str + 1, *up;
	size_t i, best = 0;

	(void) snprintf(in, len, "none");
	for (i = 0; i < n; i++) {
		if (c[i].c_path != NULL && below(at, c[i].c_path) &&
		    strlen(c[i].c_path) > best) {
			best = strlen(c[i].c_path);
			(void) snprintf(in, len, "%s:%s", c[i].c_house,
			    c[i].c_rel);
		}
	}
	for (i = 0; i < dss->sn_obj.ob_n; i++) {
		up = dss->sn_obj.ob_v[i].pr_val->sn_str + 1;
		if (below(at, up) && strlen(up) > best) {
			best = strlen(up);
			(void) snprintf(in, len, "%s:%s", name,
			    dss->sn_obj.ob_v[i].pr_key);
		}
	}
	return (best > 0 ? at + best + 1 : at);
}

/*
 * The house's own datasets (m5-own-line, plan 4), once every dataset
 * it requires of another house is seen to be there and no mount point
 * is a dataset of the version's (ruled 2026-12-23): data/H, a
 * placeholder, shtetl:house H; then each of the recipe's, below data/H
 * at its name, a parent the recipe does not give made first as a
 * placeholder, canmount=off, with its place, shtetl:in and shtetl:at
 * (place_of); each mounted on the host. Then the rest of the create,
 * the scripts seeing through views what its jail will (house_views),
 * its own read-write.
 */
static int
make_datasets(struct sh_job *j, void *arg, struct sh_err *e)
{
	static const struct sh_zprop off = { "canmount", "off" };
	struct sh_hmake *m = arg;
	const struct sh_houseenv *env = m->hm_h->h_env;
	struct sh_zfs *z = env->he_z;
	const struct sh_node *dss, *req;
	const char *key;
	struct sh_zprop p[3];
	struct names have = { NULL, 0 }, own = { NULL, 0 };
	struct cand *c = NULL;
	char name[1024], in[600], *data;
	size_t i, k, nc = 0, nd;
	int r;

	dss = sh_obj_get(m->hm_recipe.rc_merged, "datasets");
	req = sh_obj_get(m->hm_recipe.rc_merged, "requires");
	nd = dss != NULL ? dss->sn_obj.ob_n : 0;
	/* a name sorts before those below it */
	if (nd > 0)
		qsort(dss->sn_obj.ob_v, nd, sizeof (*dss->sn_obj.ob_v),
		    pair_cmp);
	data = data_of(env, m->hm_h->h_name);
	if ((r = cands(z, env->he_run, &c, &nc, e)) == 0 &&
	    (r = seen(c, nc, m->hm_h->h_name, req, 0, e)) == 0)
		r = tree(z, m->hm_root, &have, e);
	for (i = 0; r == 0 && i < nd; i++) {
		(void) snprintf(name, sizeof (name), "%s%s", m->hm_root,
		    dss->sn_obj.ob_v[i].pr_val->sn_str);
		if (names_have(&have, name)) {
			sh_errf(e, "datasets.%s: %s: in the version",
			    dss->sn_obj.ob_v[i].pr_key,
			    dss->sn_obj.ob_v[i].pr_val->sn_str);
			r = -1;
		}
	}
	p[0] = off;
	p[1].zp_name = "shtetl:house";
	p[1].zp_value = m->hm_h->h_name;
	if (r == 0 && (r = sh_zfs_create(z, data, p, 2, e)) == 0)
		m->hm_data = 1;
	p[0].zp_value = "noauto";
	p[1].zp_name = "shtetl:in";
	p[1].zp_value = in;
	p[2].zp_name = "shtetl:at";
	for (i = 0; r == 0 && i < nd; i++) {
		key = dss->sn_obj.ob_v[i].pr_key;
		for (k = 0; r == 0; k++) {
			if (key[k] != '/' && key[k] != '\0')
				continue;
			(void) snprintf(name, sizeof (name), "%s/%.*s", data,
			    (int)k, key);
			if (key[k] == '\0')
				break;
			if (!names_have(&own, name))
				r = sh_zfs_create(z, name, &off, 1, e);
			(void) name_add(&own, name);
		}
		if (r != 0)
			break;
		p[2].zp_value = place_of(c, nc, m->hm_h->h_name, dss, i, in,
		    sizeof (in));
		if ((r = sh_zfs_create(z, name, p, 3, e)) == 0)
			r = sh_zfs_mount(z, name, e);
		(void) name_add(&own, name);
	}
	cands_free(c, nc);
	names_free(&have);
	names_free(&own);
	free(data);
	if (r == 0)
		r = house_views(z, env->he_run, m->hm_h->h_name, req, 0,
		    &m->hm_views, e);
	if (r != 0)
		return (-1);
	m->hm_cm.cm_head = m->hm_head;
	m->hm_cm.cm_name = m->hm_h->h_name;
	m->hm_cm.cm_recipe = &m->hm_recipe;
	m->hm_cm.cm_make = 1;
	m->hm_cm.cm_given = m->hm_given;
	m->hm_cm.cm_resolv = env->he_resolv;
	m->hm_cm.cm_views = m->hm_views->vw_v;
	m->hm_cm.cm_nviews = m->hm_views->vw_n;
	if (sh_commands_steps(j, &m->hm_cm, e) != 0)
		return (-1);
	sh_job_call(j, "snapshot", make_snapshot, m);
	sh_job_call(j, "place", make_place, m);
	start_steps(m->hm_h);
	return (0);
}

/* REC's ver, its words, or NULL. */
static const struct sh_node *
ver_of(const struct sh_rec *rec)
{
	return (sh_obj_get(rec->rc_merged, "ver"));
}

/* REC, a house's, held by its ver to the branch of BASE, a foundation's. */
static int
fits(const struct sh_rec *rec, const struct sh_rec *base, struct sh_err *e)
{
	const struct sh_node *branch = sh_obj_get(base->rc_merged, "branch");
	const struct sh_node *ver = ver_of(rec);
	struct sh_branch b;

	if (branch == NULL || sh_syn_branch(branch->sn_str, &b) != NULL) {
		sh_errf(e, "foundation: no branch");
		return (-1);
	}
	return (ver != NULL ? sh_ver_branch(ver->sn_str, &b, branch->sn_str,
	    ver->sn_from, e) : 0);
}

/*
 * ROOT's tree snapshotted at once, every dataset of it, <date>-KIND,
 * shtetl:kind KIND: a create's, a save, a pkg upgrade's, an update's.
 * With DATA, the house's own data, ROOT being its active version, its
 * tree too, in the same transaction, every snapshot carrying shtetl:on,
 * the guid of ROOT's origin, where it is a clone (m5-own-line, plan
 * 7.1).
 */
static int
take(struct sh_zfs *z, const char *root, const char *data, const char *kind,
    struct sh_err *e)
{
	struct sh_zprop p[2] = { { "shtetl:kind", kind }, { "shtetl:on", "" } };
	struct names t = { NULL, 0 }, s = { NULL, 0 };
	char date[32], name[1100], o[1024], on[32];
	time_t now = time(NULL);
	uint64_t g, txg;
	struct tm tm;
	size_t i, np = 1;
	int r;

	(void) strftime(date, sizeof (date), "%Y-%m-%dT%H_%M_%SZ",
	    gmtime_r(&now, &tm));
	r = tree(z, root, &t, e);
	if (r == 0 && data != NULL) {
		for (i = 0; i < t.n_n; i++)
			(void) name_add(&s, t.n_v[i]);
		names_free(&t);
		r = tree(z, data, &t, e);
		for (i = 0; i < s.n_n; i++)
			(void) name_add(&t, s.n_v[i]);
		names_free(&s);
		if (r == 0 && (r = sh_zfs_origin(z, root, o, sizeof (o),
		    e)) == 1 && (r = sh_zfs_snapinfo(z, o, &g, &txg,
		    e)) == 0) {
			(void) snprintf(on, sizeof (on), "%ju", (uintmax_t)g);
			p[1].zp_value = on;
			np = 2;
		}
		r = r < 0 ? -1 : 0;
	}
	for (i = 0; r == 0 && i < t.n_n; i++) {
		(void) snprintf(name, sizeof (name), "%s@%s-%s", t.n_v[i],
		    date, kind);
		(void) name_add(&s, name);
	}
	if (r == 0)
		r = sh_zfs_snapshot(z, (const char *const *)s.n_v, s.n_n,
		    p, np, e);
	names_free(&s);
	names_free(&t);
	return (r);
}

/*
 * The create snapshot, -r over the version and the house's own data,
 * kind create, taken last.
 */
static int
make_snapshot(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hmake *m = arg;
	char *data = data_of(m->hm_h->h_env, m->hm_h->h_name);
	int r;

	(void) j;
	r = take(m->hm_h->h_env->he_z, m->hm_root, data, "create", e);
	free(data);
	return (r);
}

/*
 * The version placed at <containers>/<house>, moved there mounted: the
 * house's active version, which its start reads. A system's stays at
 * its own path, which its start unmounts it from (start_system).
 */
static int
make_place(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hmake *m = arg;
	const struct sh_houseenv *env = m->hm_h->h_env;
	char want[1024];

	(void) j;
	if (m->hm_h->h_kind == SH_CONTAINER && (place(env->he_z, env->he_run,
	    m->hm_h->h_name, want, sizeof (want), e) != 0 ||
	    sh_zfs_set(env->he_z, m->hm_root, "mountpoint", want, e) != 0))
		return (-1);
	m->hm_h->h_active = sh_strdup(m->hm_root);
	return (0);
}

/*
 * The foundation's recipe read from the clone, which nothing has run
 * yet, and the house's ver held to its branch; the house's stored in
 * the version, flattened, and read back from there, which is where every
 * step after this reads it; then its datasets, which add the rest.
 */
static int
make_recipe(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hmake *m = arg;

	if (sh_rec_stored(m->hm_head, NULL, SH_SHAKEN_FOUNDATION,
	    SH_FOUNDATION, m->hm_h->h_name, &m->hm_base, e) != 0 ||
	    fits(&m->hm_recipe, &m->hm_base, e) != 0 ||
	    sh_rec_write(&m->hm_recipe, m->hm_head, SH_SHAKEN_HOUSE, NULL,
	    m->hm_h->h_env->he_flags, e) != 0)
		return (-1);
	sh_rec_free(&m->hm_recipe);
	if (sh_rec_stored(m->hm_head, NULL, SH_SHAKEN_HOUSE, m->hm_h->h_kind,
	    m->hm_h->h_name, &m->hm_recipe, e) != 0)
		return (-1);
	sh_job_call(j, "datasets", make_datasets, m);
	return (0);
}

/* The version mounted at its own path, and where that is. */
static int
make_mount(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hmake *m = arg;
	struct sh_zfs *z = m->hm_h->h_env->he_z;
	char path[1024];

	if (tree_mount(z, m->hm_root, e) != 0 ||
	    sh_zfs_mounted(z, m->hm_root, path, sizeof (path), e) != 1)
		return (-1);
	m->hm_head = sh_strdup(path);
	sh_job_call(j, "recipe", make_recipe, m);
	return (0);
}

/*
 * The root of the version of HOUSE, of KIND, made from the foundation
 * snapshot SNAP, below <run>/containers or <run>/systems: SNAP's name,
 * its kind left off, then HOUSE, names being for people; or NULL, said
 * to E.
 */
static char *
version_name(struct sh_zfs *z, const char *run, const char *snap,
    enum sh_kind hk, const char *house, struct sh_err *e)
{
	char kind[16], *base, *root;
	size_t n, k;

	if (sh_zfs_user(z, snap, "shtetl:kind", kind, sizeof (kind), e) != 0)
		return (NULL);
	base = sh_strdup(strchr(snap, '@') + 1);
	k = strlen(kind) + 1;
	if ((n = strlen(base)) > k && base[n - k] == '-' &&
	    strcmp(base + n - k + 1, kind) == 0)
		base[n - k] = '\0';
	root = sh_calloc(1, strlen(run) + strlen(base) + strlen(house) + 32);
	(void) sprintf(root, "%s/%ss/%s-%s", run, sh_kind_name(hk), base,
	    house);
	free(base);
	return (root);
}

/*
 * Whether REL, below the foundation FDS on the lake, is a placeholder
 * there: 1, 0, or -1. The lake's owner says: every copy is noauto.
 */
static int
placeholder(struct sh_zfs *z, const char *fds, const char *rel,
    struct sh_err *e)
{
	char cm[16], *own = join(fds, rel, "");
	int r;

	r = sh_zfs_native(z, own, "canmount", cm, sizeof (cm), e);
	free(own);
	return (r != 0 ? -1 : strcmp(cm, "off") == 0);
}

/*
 * The copy's tree at the version cloned below <run>/containers, at
 * once: the version named as version_name names it; each clone
 * canmount=noauto, off where the lake's owner is a placeholder; the
 * root shtetl:house, and shtetl:ver, its recipe's ver, which says the
 * versions it may roll onto (waiting) with nothing of it mounted.
 */
static int
make_clone(struct sh_hmake *m, const char *copy, struct sh_err *e)
{
	const struct sh_houseenv *env = m->hm_h->h_env;
	struct sh_zfs *z = env->he_z;
	const struct sh_node *ver = ver_of(&m->hm_recipe);
	struct sh_zprop p[3];
	struct names t;
	char *top, *at, *to, *own;
	size_t i;
	int r;

	if ((m->hm_root = version_name(z, env->he_run, copy, m->hm_h->h_kind,
	    m->hm_h->h_name, e)) == NULL)
		return (-1);
	top = sh_strdup(copy);
	*strchr(top, '@') = '\0';
	at = strchr(copy, '@');
	r = tree(z, top, &t, e);
	for (i = 0; r == 0 && i < t.n_n; i++) {
		if ((r = placeholder(z, m->hm_fds, t.n_v[i] + strlen(top),
		    e)) < 0)
			break;
		to = join(m->hm_root, t.n_v[i] + strlen(top), "");
		p[0].zp_name = "canmount";
		p[0].zp_value = r ? "off" : "noauto";
		p[1].zp_name = "shtetl:house";
		p[1].zp_value = m->hm_h->h_name;
		own = join(t.n_v[i], at, "");
		p[2].zp_name = "shtetl:ver";
		p[2].zp_value = ver != NULL ? ver->sn_str : NULL;
		r = sh_zfs_clone(z, own, to, p, i > 0 ? 1 :
		    ver != NULL ? 3 : 2, e);
		free(own);
		free(to);
	}
	names_free(&t);
	free(top);
	return (r);
}

/*
 * The beam's word on the pull: the clones made at once, before the
 * convergence's prune, and the job begun; or the create's end.
 */
static void
make_pulled(void *arg, const char *copy, const char *why)
{
	struct sh_hmake *m = arg;
	struct sh_house *h = m->hm_h;
	char *buf = NULL, *w;
	struct sh_err e;
	size_t len = 0;
	FILE *f;
	int r;

	m->hm_pulling = 0;
	sh_job_init(&h->h_job, h->h_log, make_end, m);
	if (why != NULL) {
		w = join("pull: ", why, "");
		make_end(&h->h_job, w, m);
		free(w);
		return;
	}
	f = sh_memstream(&buf, &len);
	sh_err_init(&e, f, "");
	r = make_clone(m, copy, &e);
	(void) fclose(f);
	if (r != 0) {
		buf[strcspn(buf, "\n")] = '\0';
		w = join("clone: ", buf, "");
		make_end(&h->h_job, w, m);
		free(w);
		free(buf);
		return;
	}
	free(buf);
	sh_job_call(&h->h_job, "mount", make_mount, m);
	sh_job_run(&h->h_job, h->h_env->he_kq);
}

/* A house's state, as status and a refusal say it. */
static const char *const states[] = {
	[SH_H_ACTIVE] = "active",
	[SH_H_CREATING] = "creating",
	[SH_H_STARTING] = "starting",
	[SH_H_FAILED] = "failed",
	[SH_H_UPGRADING] = "upgrading",
	[SH_H_ROLLING] = "rolling",
	[SH_H_RESTORING] = "restoring",
	[SH_H_HELD] = "held"
};

/*
 * Each container REC requires is one of HS, neither being made nor being
 * restored (m5-nest, Q-N2): 0; or -1 said to E, "requires.O: no such
 * container", "requires.O: O is restoring".
 */
static int
required(struct sh_house **hs, size_t n, const struct sh_rec *rec,
    struct sh_err *e)
{
	const struct sh_node *req = sh_obj_get(rec->rc_merged, "requires");
	struct sh_house *o;
	const char *key;
	size_t i;

	for (i = 0; req != NULL && i < req->sn_obj.ob_n; i++) {
		key = req->sn_obj.ob_v[i].pr_key;
		if ((o = house_of(hs, n, key)) == NULL ||
		    o->h_kind != SH_CONTAINER) {
			sh_errf(e, "requires.%s: no such container", key);
			return (-1);
		}
		if (o->h_state == SH_H_RESTORING ||
		    o->h_state == SH_H_CREATING) {
			sh_errf(e, "requires.%s: %s is %s", key, key,
			    states[o->h_state]);
			return (-1);
		}
	}
	return (0);
}

/*
 * GIVEN held to the quiz of NAME's recipe REC, each question it does not
 * answer told to ASK: 0; or -1 said to E.
 */
static int
quizzed(const char *name, const struct sh_rec *rec,
    const struct sh_node *given, void (*ask)(void *, const char *,
    const char *, int), void *arg, struct sh_err *e)
{
	const struct sh_node *q = sh_obj_get(rec->rc_merged, "quiz");
	const struct sh_pair *pr;
	const char *why;
	size_t i;
	int r = 0;

	for (i = 0; i < given->sn_obj.ob_n; i++) {
		pr = &given->sn_obj.ob_v[i];
		if (q == NULL || sh_obj_get(q, pr->pr_key) == NULL)
			why = "no such question";
		else if ((why = sh_syn_answer(pr->pr_val->sn_str)) == NULL)
			continue;
		sh_errf(e, "%s: quiz.%s: %s", name, pr->pr_key, why);
		return (-1);
	}
	for (i = 0; q != NULL && i < q->sn_obj.ob_n; i++) {
		pr = &q->sn_obj.ob_v[i];
		if (sh_obj_get(given, pr->pr_key) != NULL)
			continue;
		ask(arg, pr->pr_key, sh_obj_get(pr->pr_val, "ask")->sn_str,
		    sh_obj_get(pr->pr_val, "nostore") != NULL);
		r = -1;
	}
	if (r != 0)
		sh_errf(e, "%s: quiz not answered", name);
	return (r);
}

int
sh_house_create(struct sh_house ***hp, size_t *np, const char *name,
    const char *fds, const char *newest, const struct sh_houseenv *env,
    const char *config, const struct sh_node *given,
    void (*ask)(void *, const char *, const char *, int), void *arg,
    struct sh_err *e)
{
	struct sh_hmake *m;
	struct sh_house *h;
	char path[1024], *snap;
	struct sh_site site;
	const char **repos;
	enum sh_kind kind;
	int r;

	if ((h = house_of(*hp, *np, name)) != NULL) {
		sh_errf(e, "%s: %s", name, h->h_state == SH_H_CREATING ?
		    "creating" : "exists");
		return (-1);
	}
	if (sh_site_load(config, &site, e) != 0)
		return (-1);
	repos = sh_site_repos(&site);
	m = sh_calloc(1, sizeof (*m));
	/* a system's recipe, or else a container's (m6-boot-envs) */
	(void) snprintf(path, sizeof (path), "systems/%s", name);
	kind = sh_rec_found(config, repos, path) ? SH_SYSTEM : SH_CONTAINER;
	(void) snprintf(path, sizeof (path), "containers/%s", name);
	if (kind == SH_SYSTEM && sh_rec_found(config, repos, path)) {
		sh_errf(e, "%s: a container and a system", name);
		r = -1;
	} else {
		(void) snprintf(path, sizeof (path), "%ss/%s",
		    sh_kind_name(kind), name);
		/* with its questions first, then with their answers */
		m->hm_given = sh_node_copy(given);
		r = sh_rec_resolve(config, repos, path, NULL, &m->hm_recipe,
		    e);
		if (r == 0)
			r = quizzed(name, &m->hm_recipe, given, ask, arg, e);
		if (r == 0) {
			sh_rec_free(&m->hm_recipe);
			r = sh_rec_resolve(config, repos, path, m->hm_given,
			    &m->hm_recipe, e);
		}
		if (r == 0)
			r = required(*hp, *np, &m->hm_recipe, e);
	}
	free(repos);
	sh_site_free(&site);
	if (r == 0) {
		h = house_add(hp, np, name, kind, env);
		if ((r = house_log(h, "w", e)) != 0)
			house_drop(hp, np, h);
	}
	if (r != 0) {
		make_free(m);
		return (-1);
	}
	m->hm_list = hp;
	m->hm_n = np;
	m->hm_fds = sh_strdup(fds);
	m->hm_newest = sh_strdup(newest);
	m->hm_pulling = 1;
	h->h_state = SH_H_CREATING;
	h->h_make = m;
	m->hm_h = h;
	snap = join(fds, "@", newest);
	sh_errf(&h->h_lerr, "pull %s", snap);
	env->he_pull(env->he_parg, snap, make_pulled, m);
	free(snap);
	return (0);
}

/* H not active, said to E, "H: upgrading": -1; or 0. */
static int
busy(const struct sh_house *h, struct sh_err *e)
{
	if (h->h_state == SH_H_ACTIVE)
		return (0);
	sh_errf(e, "%s: %s", h->h_name, states[h->h_state]);
	return (-1);
}

/* A snapshot of H's active version and its own data, kind KIND. */
static int
take_active(struct sh_house *h, const char *kind, struct sh_err *e)
{
	char *data = data_of(h->h_env, h->h_name);
	int r;

	r = take(h->h_env->he_z, h->h_active, data, kind, e);
	free(data);
	return (r);
}

int
sh_house_save(struct sh_house *h, struct sh_err *e)
{
	const struct sh_houseenv *env = h->h_env;

	if (busy(h, e) != 0 || take_active(h, "save", e) != 0)
		return (-1);
	env->he_beam(env->he_parg);
	return (0);
}

/* The snapshot a pkg upgrade starts from, a save's, kind pkg. */
static int
pkg_snapshot(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_house *h = arg;

	(void) j;
	if (take_active(h, "pkg", e) != 0)
		return (-1);
	h->h_env->he_beam(h->h_env->he_parg);
	return (0);
}

/*
 * The packages the house's recipe lists, upgraded in its running jail,
 * the snapshot taken first (ruled 2026-12-27). With none, neither: pkg
 * upgrade with no names upgrades everything.
 */
static int
pkg_packages(struct sh_job *j, void *arg, struct sh_err *e)
{
	static const char *const words[] = { "env", "ASSUME_ALWAYS_YES=yes",
	    "pkg", "-j", NULL, "upgrade", "-y", "--" };
	struct sh_house *h = arg;
	const struct sh_node *own;
	struct sh_rec hr;
	char root[1024];
	const char **argv;
	size_t i, n;
	int r = -1;

	if (stored(h, root, sizeof (root), &hr, e) == 0) {
		own = sh_obj_get(hr.rc_merged, "pkg");
		n = sizeof (words) / sizeof (words[0]);
		if (own != NULL && own->sn_obj.ob_n > 0) {
			argv = sh_calloc(n + own->sn_obj.ob_n + 1,
			    sizeof (*argv));
			(void) memcpy(argv, words, sizeof (words));
			argv[4] = h->h_name;
			for (i = 0; i < own->sn_obj.ob_n; i++)
				argv[n + i] = own->sn_obj.ob_v[i].pr_key;
			sh_job_call(j, "snapshot", pkg_snapshot, h);
			sh_job_child(j, "pkg", argv);
			free(argv);
		}
		r = 0;
	}
	sh_rec_free(&hr);
	return (r);
}

int
sh_house_pkg(struct sh_house *h, struct sh_err *e)
{
	if (busy(h, e) != 0 || house_log(h, "a", e) != 0)
		return (-1);
	h->h_state = SH_H_UPGRADING;
	sh_job_init(&h->h_job, h->h_log, act_end, h);
	sh_job_call(&h->h_job, "packages", pkg_packages, h);
	sh_job_run(&h->h_job, h->h_env->he_kq);
	return (0);
}

static void
roll_free(struct sh_hroll *r)
{
	size_t i;

	free(r->hr_config);
	sh_site_free(&r->hr_site);
	free(r->hr_fds);
	free(r->hr_copy);
	free(r->hr_next);
	free(r->hr_new);
	names_free(&r->hr_saves);
	views_free(r->hr_views);
	for (i = 0; i < r->hr_nds; i++)
		free(r->hr_ds[i].d_rel);
	free(r->hr_ds);
	sh_rec_free(&r->hr_base);
	sh_rec_free(&r->hr_recipe);
	free(r->hr_why);
	for (i = 0; i < r->hr_nids; i++) {
		free(r->hr_ids[i]->i_ident);
		free(r->hr_ids[i]);
	}
	free(r->hr_ids);
	free(r->hr_owed);
	if (r->hr_attend != NULL) {
		for (i = 0; i < 2; i++)
			(void) close(r->hr_attend->ha_fds[i]);
		free(r->hr_attend->ha_term);
		free(r->hr_attend);
	}
	free(r);
}

/*
 * The roll's person told how it ended, once, as shtetl roll H's reply:
 * 0 and nothing, or 1 and STATUS's words.
 */
static void
roll_told(struct sh_hroll *r, int status, const char *fmt, const char *s)
{
	char text[1200];

	if (r->hr_attend == NULL)
		return;
	(void) snprintf(text, sizeof (text), fmt, r->hr_h->h_name, s);
	r->hr_attend->ha_done(r->hr_attend->ha_arg, status, text);
}

/* R's house's job made ready for END, its person told each step. */
static void
roll_job(struct sh_hroll *r, void (*end)(struct sh_job *, const char *,
    void *))
{
	struct sh_house *h = r->hr_h;

	sh_job_init(&h->h_job, h->h_log, end, r);
	if (r->hr_attend != NULL) {
		h->h_job.j_begun = r->hr_attend->ha_step;
		h->h_job.j_barg = r->hr_attend->ha_arg;
	}
}

/*
 * A house besides R's on R's copy of the foundation: rolling from it,
 * or starting, or yet to start, a crash's clean-up aborting zfs_rebase
 * runs; or NULL.
 * Each release of a hold makes FreeBSD unmount the held snapshot's
 * .zfs view by force under every other reader (dsl_userhold.c's
 * zfs_unmount_snap, zfsctl_snapshot_unmount), and every run releases
 * its holds as it ends, a roll's done as much as an abort: one roll
 * at a time takes a copy (build run 15).
 */
static const struct sh_house *
copy_busy(const struct sh_hroll *r)
{
	const struct sh_house *o;
	size_t i;

	for (i = 0; i < *r->hr_n; i++) {
		o = (*r->hr_list)[i];
		if (o != r->hr_h && ((o->h_roll != NULL &&
		    strcmp(o->h_roll->hr_copy, r->hr_copy) == 0) ||
		    ((o->h_state == SH_H_STARTING ||
		    o->h_state == SH_H_HELD) && o->h_nclean > 0)))
			return (o);
	}
	return (NULL);
}

/* Whether NAME, a filesystem or a snapshot, is there, nothing said. */
static int
exists(struct sh_zfs *z, const char *name)
{
	char cm[16], *buf = NULL;
	struct sh_err q;
	uint64_t g, txg;
	size_t len = 0;
	FILE *f;
	int r;

	f = sh_memstream(&buf, &len);
	sh_err_init(&q, f, "");
	if (strchr(name, '@') != NULL)
		r = sh_zfs_snapinfo(z, name, &g, &txg, &q) == 0;
	else
		r = sh_zfs_native(z, name, "canmount", cm, sizeof (cm),
		    &q) == 0;
	(void) fclose(f);
	free(buf);
	return (r);
}

/*
 * The versions of the foundation whose copy on the run is COPY that the
 * queue takes for H (plan 7.2), read from the run alone (ruled
 * 2026-11-29, Q-R1): the snapshots newer than the txg AT that have
 * arrived, their shtetl:kind set, the beam's last word on them, and
 * whose shtetl:branch H's ver allows, its active version's shtetl:ver;
 * into W, oldest first, MAX at most, or every one where MAX is 0. 0, or
 * -1 said to E.
 */
static int
waiting(const struct sh_house *h, const char *copy, uint64_t at,
    size_t max, struct names *w, struct sh_err *e)
{
	struct sh_zfs *z = h->h_env->he_z;
	struct names s = { NULL, 0 };
	struct sh_branch b;
	char kind[16], branch[64], ver[1024], *snap, *buf = NULL;
	uint64_t g, txg;
	struct sh_err q;
	size_t i, len = 0;
	FILE *f;
	int rc, u;

	if ((u = sh_zfs_user(z, h->h_active, "shtetl:ver", ver, sizeof (ver),
	    e)) < 0)
		return (-1);
	/* what a version not taken says is no one's */
	f = sh_memstream(&buf, &len);
	sh_err_init(&q, f, "");
	rc = sh_zfs_snapshots(z, copy, name_add, &s, e);
	for (i = 0; rc == 0 && (max == 0 || w->n_n < max) && i < s.n_n;
	    i++) {
		snap = join(copy, "@", s.n_v[i]);
		if ((rc = sh_zfs_snapinfo(z, snap, &g, &txg, e)) == 0 &&
		    txg > at && sh_zfs_user(z, snap, "shtetl:kind", kind,
		    sizeof (kind), &q) == 0 && sh_zfs_user(z, snap,
		    "shtetl:branch", branch, sizeof (branch), &q) == 0 &&
		    sh_syn_branch(branch, &b) == NULL &&
		    sh_ver_branch(u == 0 ? ver : NULL, &b, branch, h->h_name,
		    &q) == 0)
			(void) name_add(w, s.n_v[i]);
		free(snap);
	}
	(void) fclose(f);
	free(buf);
	names_free(&s);
	return (rc != 0 ? -1 : 0);
}

/*
 * The next version of the foundation the run's copy holds for R's
 * house, the oldest waiting after its active version's origin. After a
 * restore that is the foundation version of a version the revert
 * destroys (m5-revert), and the roll a fresh build. 0; 1 where none
 * waits; -1 said to E.
 */
static int
roll_next(struct sh_hroll *r, struct sh_err *e)
{
	const struct sh_house *h = r->hr_h;
	struct sh_zfs *z = h->h_env->he_z;
	struct names w = { NULL, 0 };
	char o[1024];
	uint64_t g, at;
	int rc;

	/* a version that is a clone of none, a hand's, has none waiting */
	if ((rc = sh_zfs_origin(z, h->h_active, o, sizeof (o), e)) != 1)
		return (rc == 0 ? 1 : -1);
	if (sh_zfs_snapinfo(z, o, &g, &at, e) != 0)
		return (-1);
	r->hr_copy = sh_strdup(o);
	*strchr(r->hr_copy, '@') = '\0';
	r->hr_fds = join(h->h_env->he_lake, "/foundations",
	    strrchr(r->hr_copy, '/'));
	if (waiting(h, r->hr_copy, at, 1, &w, e) != 0)
		return (-1);
	if (w.n_n > 0)
		r->hr_next = sh_strdup(w.n_v[0]);
	names_free(&w);
	return (r->hr_next == NULL);
}

/* The final save, on the active version, the jail stopped. */
static int
roll_save(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;

	(void) j;
	return (take_active(r->hr_h, "save", e));
}

/*
 * A dataset of R's new version, below its root, as a step's argument:
 * the next of R_DS, made as large as the copy's tree before the first,
 * since the steps keep where each one is.
 */
static struct hds *
roll_ds(struct sh_hroll *r, const char *rel, int off)
{
	struct hds *d = &r->hr_ds[r->hr_nds++];

	d->d_r = r;
	d->d_rel = sh_strdup(rel);
	d->d_off = off;
	return (d);
}

/*
 * A placeholder of the foundation's next version, or a dataset the old
 * version lacks, cloned from it as a create clones one: canmount off,
 * or noauto and mounted below the new version's root.
 */
static int
roll_clone(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct hds *d = arg;
	struct sh_hroll *r = d->d_r;
	struct sh_zfs *z = r->hr_h->h_env->he_z;
	struct sh_zprop p = { "canmount", d->d_off ? "off" : "noauto" };
	char *from, *snap, *to;
	int rc;

	(void) j;
	from = join(r->hr_copy, d->d_rel, "");
	snap = join(from, "@", r->hr_next);
	to = join(r->hr_new, d->d_rel, "");
	if ((rc = sh_zfs_clone(z, snap, to, &p, 1, e)) == 0 && !d->d_off)
		rc = sh_zfs_mount(z, to, e);
	free(to);
	free(snap);
	free(from);
	return (rc);
}

/*
 * The clone form's result placed (plan 7.2 step 3): canmount noauto,
 * readonly and mountpoint taken from its parent, at its own path, and
 * mounted; the root shtetl:house and shtetl:ver, and where it is
 * mounted noted.
 */
static int
roll_place(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct hds *d = arg;
	struct sh_hroll *r = d->d_r;
	struct sh_zfs *z = r->hr_h->h_env->he_z;
	const struct sh_node *ver;
	char *ds = join(r->hr_new, d->d_rel, "");
	int rc;

	(void) j;
	/* noauto first, or libzfs mounts it as the mountpoint changes */
	rc = sh_zfs_set(z, ds, "canmount", "noauto", e);
	if (rc == 0)
		rc = sh_zfs_inherit(z, ds, "readonly", e);
	if (rc == 0)
		rc = sh_zfs_inherit(z, ds, "mountpoint", e);
	if (rc == 0 && d->d_rel[0] == '\0')
		rc = sh_zfs_set(z, ds, "shtetl:house", r->hr_h->h_name, e);
	if (rc == 0 && d->d_rel[0] == '\0' &&
	    (ver = ver_of(&r->hr_recipe)) != NULL)
		rc = sh_zfs_set(z, ds, "shtetl:ver", ver->sn_str, e);
	if (rc == 0)
		rc = sh_zfs_mount(z, ds, e);
	if (rc == 0 && d->d_rel[0] == '\0' && sh_zfs_mounted(z, ds,
	    r->hr_head, sizeof (r->hr_head), e) != 1)
		rc = -1;
	free(ds);
	return (rc);
}

/* The derive script F owed, once: two paths may be made by one. */
static void
owe(struct sh_hroll *r, const struct sh_rfile *f)
{
	size_t i;

	for (i = 0; i < r->hr_nowed; i++) {
		if (r->hr_owed[i] == f)
			return;
	}
	r->hr_owed = sh_realloc(r->hr_owed, (r->hr_nowed + 1) *
	    sizeof (*r->hr_owed));
	r->hr_owed[r->hr_nowed++] = f;
}

/*
 * A replay stopped at its conflicts (zfs_rebase's 1), its resolution
 * read where zfs_rebase keeps it (src/core/resolution.h): each conflict
 * whose path, read against the dataset's tree, the recipe derives
 * answered keep where it is unanswered, its derivation owed
 * (roll_derive), and the document written back. Complete, the run is
 * taken on to done; else, in an attended roll, next the picker on the
 * person's terminal, of its type, zfs_rebase -c -m -i IDENT, the house
 * down while they answer (plan 7.4); else, or the person gone, the
 * replay's failure, as a document the reader refuses is.
 */
static int
roll_gate(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct hident *id = arg;
	struct sh_hroll *r = id->i_d->d_r;
	const struct sh_rfile *f;
	const char *cont[] = { "-c", id->i_ident, NULL };
	const char *pick[] = { "-c", "-m", "-i", id->i_ident, NULL };
	struct sh_res res;
	char *ds, *path, *at;
	size_t i;
	int rc;

	ds = join(r->hr_new, id->i_d->d_rel, "");
	path = sh_rebase_resolution(ds);
	rc = sh_res_read(path, &res, e);
	for (i = 0; rc == 0 && i < res.rs_n; i++) {
		at = join(id->i_d->d_rel, res.rs_v[i].rl_path, "");
		if (res.rs_v[i].rl_conflict &&
		    (f = sh_rec_derives(&r->hr_recipe, at + 1)) != NULL) {
			owe(r, f);
			if (strcmp(res.rs_v[i].rl_choice, "-") == 0)
				sh_res_keep(&res, i);
		}
		free(at);
	}
	if (rc == 0 && res.rs_kept)
		rc = sh_res_write(path, &res, e);
	if (rc == 0 && res.rs_left == 0) {
		sh_rebase(j, "replay", cont);
	} else if (rc == 0 && r->hr_attend != NULL && !r->hr_hup) {
		sh_rebase(j, "picker", pick);
		sh_job_term(j, r->hr_attend->ha_fds, r->hr_attend->ha_term);
	} else if (rc == 0) {
		sh_errf(e, "exited 1");
		rc = -1;
	}
	sh_res_free(&res);
	free(path);
	free(ds);
	return (rc);
}

/*
 * A replay step of D added to J, the run it starts named IDENT, its
 * stop at the conflicts gate taken up (roll_gate).
 */
static void
roll_rebase(struct sh_job *j, struct hds *d, const char *const *argv,
    const char *ident)
{
	struct sh_hroll *r = d->d_r;
	struct hident *id;

	id = sh_calloc(1, sizeof (*id));
	id->i_d = d;
	id->i_ident = sh_strdup(ident);
	r->hr_ids = sh_realloc(r->hr_ids, (r->hr_nids + 1) *
	    sizeof (*r->hr_ids));
	r->hr_ids[r->hr_nids++] = id;
	sh_rebase(j, "replay", argv);
	sh_job_then(j, 1, roll_gate, id);
}

/*
 * The replay's steps for REL, a dataset both the old version and the
 * foundation's next version have: the oldest save by the clone form
 * onto the version, the result placed, each later save by the dataset
 * form, -u, -b the save before it and the pre-apply snapshot named for
 * it, -m always (plan 7.2 step 3; probe P6), and -qq, so that what the
 * tool would tell a person to run next is left out: shtetl runs it
 * (Q-A1). The level is latched in the run's record, so the picker's
 * -c carries none. Each run is named as zfs_rebase names it: the clone
 * form's by its result, the dataset form's by its pre-apply snapshot.
 */
static void
roll_replay(struct sh_job *j, struct sh_hroll *r, struct hds *d)
{
	const char *argv[12];
	char *from, *onto, *res, *prev, *next, *ident;
	size_t k;

	from = join(r->hr_h->h_active, d->d_rel, "");
	res = join(r->hr_new, d->d_rel, "");
	prev = join(from, "@", r->hr_saves.n_v[0]);
	next = join(r->hr_copy, d->d_rel, "");
	onto = join(next, "@", r->hr_next);
	argv[0] = "-m";
	argv[1] = "-qq";
	argv[2] = "--from";
	argv[3] = prev;
	argv[4] = "--onto";
	argv[5] = onto;
	argv[6] = "--result";
	argv[7] = res;
	argv[8] = NULL;
	roll_rebase(j, d, argv, res);
	free(onto);
	free(next);
	sh_job_call(j, "place", roll_place, d);
	for (k = 1; k < r->hr_saves.n_n; k++) {
		next = join(from, "@", r->hr_saves.n_v[k]);
		argv[0] = "-m";
		argv[1] = "-qq";
		argv[2] = "-u";
		argv[3] = "-b";
		argv[4] = prev;
		argv[5] = "--from";
		argv[6] = next;
		argv[7] = "--onto";
		argv[8] = res;
		argv[9] = "--result";
		argv[10] = r->hr_saves.n_v[k - 1];
		argv[11] = NULL;
		ident = join(res, "@", r->hr_saves.n_v[k - 1]);
		roll_rebase(j, d, argv, ident);
		free(ident);
		free(prev);
		prev = next;
	}
	free(prev);
	free(res);
	free(from);
}

/* The house's recipe stored in the new version as in the old one. */
static int
roll_inject(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;

	(void) j;
	return (sh_rec_write(&r->hr_recipe, r->hr_head, SH_SHAKEN_HOUSE, NULL,
	    r->hr_h->h_env->he_flags, e));
}

/* The update snapshot, -r over the new version, taken last. */
static int
roll_update(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;

	(void) j;
	if (take(r->hr_h->h_env->he_z, r->hr_new, NULL, "update", e) != 0)
		return (-1);
	r->hr_complete = 1;
	return (0);
}

/*
 * The swap (plan 7.3): H's active version unmounted and given back its
 * own path and its marker let go, NEW complete and its house's; then
 * NEW's mountpoint set to <containers>/<house>, which moves it there
 * mounted; it is the active version. A roll's and a restore's. A
 * system's NEW stays at its own path, which its start unmounts it from
 * (start_system), and its old version had never left it.
 */
static int
swap(struct sh_house *h, const char *new, struct sh_err *e)
{
	const struct sh_houseenv *env = h->h_env;
	char want[1024];

	if (tree_unmount(env->he_z, h->h_active, e) != 0 ||
	    sh_zfs_inherit(env->he_z, h->h_active, "mountpoint", e) != 0 ||
	    sh_zfs_inherit(env->he_z, h->h_active, "shtetl:making", e) != 0 ||
	    (h->h_kind == SH_CONTAINER && (place(env->he_z, env->he_run,
	    h->h_name, want, sizeof (want), e) != 0 ||
	    sh_zfs_set(env->he_z, new, "mountpoint", want, e) != 0)))
		return (-1);
	free(h->h_active);
	h->h_active = sh_strdup(new);
	return (0);
}

static int
roll_swap(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;

	(void) j;
	return (swap(r->hr_h, r->hr_new, e));
}

/* The copy unmounted: no other roll is on it (copy_busy). */
static int
roll_copy(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;

	(void) j;
	return (tree_unmount(r->hr_h->h_env->he_z, r->hr_copy, e));
}

/*
 * The roll's recipes, before the replay, whose gates read what they
 * derive (roll_gate): the next foundation version's, as the copy's
 * snapshot of that version holds it, not as the new tree, which the
 * replay writes into, does; and the house's, as its active version
 * holds it.
 */
static int
roll_recipe(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;
	char mnt[1024];

	(void) j;
	if (read_stored(h->h_env->he_z, r->hr_copy, r->hr_next,
	    SH_SHAKEN_FOUNDATION, SH_FOUNDATION, h->h_name, mnt, sizeof (mnt),
	    &r->hr_base, e) != 0 ||
	    stored(h, mnt, sizeof (mnt), &r->hr_recipe, e) != 0)
		return (-1);
	return (fits(&r->hr_recipe, &r->hr_base, e));
}

/*
 * Once the replay is over: each script of derive its conflicts owe
 * (roll_gate), once, in a chroot of the new version's tree, devfs
 * mounted on its dev and the house's own data seen read-only through
 * its views, as for the recipe's scripts (m5-own-line): every dataset of
 * the version is mounted there and every answer carried out, so a
 * source in another dataset and one answered from are as any other
 * (plan 7.2 step 3, PROPOSAL). Then the recipe's packages brought up to
 * date; its recipe stored, the update snapshot, the swap, the start and
 * the copy unmounted.
 */
static int
roll_derive(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;
	const struct sh_houseenv *env = h->h_env;
	const char *argv[6];
	char *dev;
	size_t i;

	if (house_views(env->he_z, env->he_run, h->h_name,
	    sh_obj_get(r->hr_recipe.rc_merged, "requires"), 1, &r->hr_views,
	    e) != 0)
		return (-1);
	r->hr_cm.cm_head = r->hr_head;
	r->hr_cm.cm_views = r->hr_views->vw_v;
	r->hr_cm.cm_nviews = r->hr_views->vw_n;
	if (r->hr_nowed > 0) {
		dev = join(r->hr_head, "/dev", "");
		argv[0] = "mount";
		argv[1] = "-t";
		argv[2] = "devfs";
		argv[3] = "devfs";
		argv[4] = dev;
		argv[5] = NULL;
		sh_job_child(j, "devfs", argv);
		sh_commands_views(j, &r->hr_cm, 1);
		argv[0] = "chroot";
		argv[1] = r->hr_head;
		argv[2] = "/bin/sh";
		argv[3] = "-e";
		argv[4] = "-c";
		for (i = 0; i < r->hr_nowed; i++) {
			if (sh_commands_script(j, &r->hr_recipe,
			    r->hr_owed[i], argv, 5, e) != 0) {
				free(dev);
				return (-1);
			}
		}
		sh_commands_views(j, &r->hr_cm, 0);
		argv[0] = "umount";
		argv[1] = dev;
		argv[2] = NULL;
		sh_job_child(j, "devfs", argv);
		free(dev);
	}
	r->hr_cm.cm_name = h->h_name;
	r->hr_cm.cm_recipe = &r->hr_recipe;
	r->hr_cm.cm_resolv = env->he_resolv;
	if (sh_commands_steps(j, &r->hr_cm, e) != 0)
		return (-1);
	sh_job_call(j, "recipe", roll_inject, r);
	sh_job_call(j, "update", roll_update, r);
	sh_job_call(j, "swap", roll_swap, r);
	start_steps(h);
	sh_job_call(j, "copy", roll_copy, r);
	return (0);
}

/*
 * Whether the old version's dataset DS came from the foundation: a
 * clone of a snapshot of R's copy. 1, 0, -1.
 */
static int
from_foundation(struct sh_hroll *r, const char *ds, struct sh_err *e)
{
	size_t n = strlen(r->hr_copy);
	char o[1024];
	int rc;

	if ((rc = sh_zfs_origin(r->hr_h->h_env->he_z, ds, o, sizeof (o),
	    e)) != 1)
		return (rc);
	return (strncmp(o, r->hr_copy, n) == 0 &&
	    (o[n] == '@' || o[n] == '/'));
}

/*
 * The plan, once the old version holds its final save: the saves,
 * roll.depth deep; the new version named, and named on the old one's
 * root, shtetl:making, before anything of it is made, so that it is
 * the house's from the start (m5-owned); then the recipe, read once
 * the copy is mounted, and for each dataset of the foundation's next
 * version, parent first, its copy mounted, since zfs_rebase reads
 * every side through a mounted dataset, and its steps; then the rest
 * of the roll. The house's own data is no version's, and nothing of it
 * is copied (m5-own-line, plan 7.2 step 6). A placeholder's copy
 * is not mounted: a copy is noauto, its owner's placeholders too, and
 * one mounted would hide the directories below it that its children
 * mount on (build run 13). A dataset the old version took from the
 * foundation that the next version lacks stops it here, before
 * anything is made. First the old version mounted where it says, which
 * a container's is and a system's at its own path is not (m6-boot-envs),
 * since zfs_rebase reads its saves there and the recipe stored there.
 */
static int
roll_plan(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;
	struct sh_zfs *z = h->h_env->he_z;
	struct names all = { NULL, 0 }, old = { NULL, 0 }, cp = { NULL, 0 };
	struct names sv = { NULL, 0 };
	int64_t count, since, when;
	const char *rel;
	char *name, *snap, kind[16];
	size_t i, k, n = strlen(h->h_active);
	int rc, off;

	if (tree_mount(z, h->h_active, e) != 0 ||
	    sh_zfs_snapshots(z, h->h_active, name_add, &all, e) != 0) {
		names_free(&all);
		return (-1);
	}
	sh_site_depth(&r->hr_site, (int64_t)time(NULL), &count, &since);
	rc = 0;
	/* outer space's snapshot is no save: the one after it ends the run */
	for (i = 0; rc == 0 && i < all.n_n; i++) {
		name = join(h->h_active, "@", all.n_v[i]);
		if ((rc = sh_zfs_user(z, name, "shtetl:kind", kind,
		    sizeof (kind), e)) != 0 || strcmp(kind, "outerspace") != 0)
			(void) name_add(&sv, all.n_v[i]);
		rc = rc < 0 ? -1 : 0;
		free(name);
	}
	for (i = 0; rc == 0 && i < sv.n_n; i++) {
		if (count > 0 && sv.n_n - i > (size_t)count)
			continue;
		name = join(h->h_active, "@", sv.n_v[i]);
		if (since > 0 && (rc = sh_zfs_created(z, name, &when,
		    e)) == 0 && when < since) {
			free(name);
			continue;
		}
		free(name);
		if (rc == 0)
			(void) name_add(&r->hr_saves, sv.n_v[i]);
	}
	names_free(&sv);
	names_free(&all);
	snap = join(r->hr_copy, "@", r->hr_next);
	if (rc != 0 || (r->hr_new = version_name(z, h->h_env->he_run, snap,
	    h->h_kind, h->h_name, e)) == NULL ||
	    tree(z, h->h_active, &old, e) != 0 ||
	    tree(z, r->hr_copy, &cp, e) != 0)
		rc = -1;
	free(snap);
	/* the version's tree: a dataset it dropped stays while it is used */
	for (i = k = 0; rc == 0 && i < cp.n_n; i++) {
		snap = join(cp.n_v[i], "@", r->hr_next);
		if (exists(z, snap))
			cp.n_v[k++] = cp.n_v[i];
		else
			free(cp.n_v[i]);
		free(snap);
	}
	if (rc == 0)
		cp.n_n = k;
	for (i = 0; rc == 0 && i < old.n_n; i++) {
		name = join(r->hr_copy, old.n_v[i] + n, "");
		if ((rc = from_foundation(r, old.n_v[i], e)) == 1 &&
		    !names_have(&cp, name)) {
			sh_errf(e, "%s: not in %s@%s", old.n_v[i] + n + 1,
			    r->hr_copy, r->hr_next);
			rc = -1;
		}
		rc = rc < 0 ? -1 : 0;
		free(name);
	}
	if (rc == 0 && (rc = sh_zfs_set(z, h->h_active, "shtetl:making",
	    r->hr_new, e)) == 0) {
		r->hr_ds = sh_calloc(cp.n_n, sizeof (*r->hr_ds));
		sh_job_call(j, "recipe", roll_recipe, r);
	}
	for (i = 0; rc == 0 && i < cp.n_n; i++) {
		rel = cp.n_v[i] + strlen(r->hr_copy);
		name = join(h->h_active, rel, "");
		if ((off = placeholder(z, r->hr_fds, rel, e)) < 0 ||
		    (!off && sh_zfs_mount(z, cp.n_v[i], e) != 0))
			rc = -1;
		else if (!off && names_have(&old, name))
			roll_replay(j, r, roll_ds(r, rel, 0));
		else
			sh_job_call(j, "clone", roll_clone, roll_ds(r, rel,
			    off));
		free(name);
	}
	names_free(&cp);
	names_free(&old);
	if (rc == 0)
		sh_job_call(j, "derive", roll_derive, r);
	return (rc);
}

/*
 * The house stalled on its old version, a roll having failed before its
 * update snapshot (plan 7.4): shtetl:stall the step and why, and in
 * memory whatever ZFS says to it, its refusal the log's, so that the
 * old version's start runs on every way out (plan 7.2) and the house
 * is never idle for the queue to roll into the same failure.
 */
static int
roll_stall(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;

	(void) j;
	(void) e;
	(void) sh_zfs_set(h->h_env->he_z, h->h_active, "shtetl:stall",
	    r->hr_why, &h->h_lerr);
	free(h->h_stall);
	h->h_stall = sh_strdup(r->hr_why);
	sh_notify(h->h_env->he_kq, h->h_env->he_logdir, r->hr_config,
	    "house", h->h_name, r->hr_why, h->h_env->he_err);
	return (0);
}

/*
 * The undoing, the old version started again: every open zfs_rebase
 * run on the new version already aborted, the new version destroyed
 * where it is not complete, then the marker let go, kept until then
 * for the next start; the copy unmounted where no other house's roll
 * is on it. Before its update snapshot a roll's version is never
 * complete: a complete one at its name is not the roll's but one a
 * revert left for the prune, the name taken (m5-revert, PROPOSAL).
 */
static int
roll_undo(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hroll *r = arg;
	struct sh_zfs *z = r->hr_h->h_env->he_z;
	char snap[256];
	uint64_t txg;
	int rc = 0;

	(void) j;
	if (r->hr_new != NULL && exists(z, r->hr_new) &&
	    (rc = complete(z, r->hr_new, snap, sizeof (snap), &txg, e)) == 0)
		rc = tree_destroy(z, r->hr_new, e);
	if (rc < 0 ||
	    sh_zfs_inherit(z, r->hr_h->h_active, "shtetl:making", e) != 0 ||
	    tree_unmount(z, r->hr_copy, e) != 0)
		return (-1);
	return (0);
}

/* The undoing over: the old version started again, stalled. */
static void
undo_end(struct sh_job *j, const char *why, void *arg)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;

	(void) j;
	if (why != NULL) {
		sh_errf(h->h_env->he_err, "house %s: %s", h->h_name, why);
		sh_errf(&h->h_lerr, "failed: %s", why);
	}
	h->h_state = SH_H_ACTIVE;
	h->h_roll = NULL;
	act_over(h);
	roll_told(r, 1, "%s: stalled %s", h->h_stall);
	roll_free(r);
	idle(h);
}

/*
 * The roll over: the house active on its new version, the beam told;
 * or, failed before the update snapshot, its undoing begun and then
 * the old version's start, the job taken on again; or, failed after
 * it, said, the next start taking the version as it finds it.
 */
static void
roll_end(struct sh_job *j, const char *why, void *arg)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;
	const struct sh_houseenv *env = h->h_env;

	(void) j;
	if (why == NULL) {
		sh_errf(&h->h_lerr, "version %s", h->h_active);
		h->h_state = SH_H_ACTIVE;
		h->h_roll = NULL;
		act_over(h);
		roll_told(r, 0, "", "");
		roll_free(r);
		env->he_beam(env->he_parg);
		idle(h);
		return;
	}
	sh_errf(env->he_err, "house %s: %s", h->h_name, why);
	sh_errf(&h->h_lerr, "failed: %s", why);
	if (r->hr_complete) {
		/* the swap not done, the next start does it */
		h->h_state = strcmp(h->h_active, r->hr_new) == 0 ?
		    SH_H_ACTIVE : SH_H_FAILED;
		h->h_roll = NULL;
		act_over(h);
		roll_told(r, 1, "%s: %s", why);
		roll_free(r);
		idle(h);
		return;
	}
	r->hr_why = sh_strdup(why);
	/* stalled, started, then undone: a refusal undoing it stops nothing */
	roll_job(r, undo_end);
	sh_job_call(&h->h_job, "stall", roll_stall, r);
	start_steps(h);
	if (r->hr_new != NULL && exists(env->he_z, r->hr_new))
		aborts(&h->h_job, env->he_z, r->hr_new, &h->h_lerr);
	sh_job_call(&h->h_job, "undo", roll_undo, r);
	sh_job_run(&h->h_job, env->he_kq);
}

/*
 * The entry into outer space of a roll of the system the host runs
 * over: refused, a roll's failure before its update snapshot, the
 * house stalled; else the host rerooting there, where the roll is
 * asked, the house as it was and the person told.
 */
static void
outer_end(struct sh_job *j, const char *why, void *arg)
{
	struct sh_hroll *r = arg;
	struct sh_house *h = r->hr_h;

	if (why != NULL) {
		roll_end(j, why, arg);
		return;
	}
	h->h_state = SH_H_ACTIVE;
	h->h_roll = NULL;
	act_over(h);
	roll_told(r, 0, "", "");
	roll_free(r);
	idle(h);
}

/*
 * A roll of H, active, begun onto the next version waiting (roll_next):
 * 0; 1 where none waits; 2 where it waits its turn on the copy
 * (copy_busy), said to E; -1 said to E. Of the system the host runs,
 * the roll is outer space's entry.
 */
static int
roll_begin(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *config, struct sh_hattend *attend, struct sh_err *e)
{
	const struct sh_houseenv *env = h->h_env;
	const struct sh_house *o;
	struct sh_hroll *r;
	int rc, b = 0;

	r = sh_calloc(1, sizeof (*r));
	r->hr_h = h;
	r->hr_list = hp;
	r->hr_n = np;
	r->hr_config = sh_strdup(config);
	if (sh_site_load(config, &r->hr_site, e) != 0) {
		free(r->hr_config);
		free(r);
		return (-1);
	}
	if ((rc = roll_next(r, e)) == 0 && (o = copy_busy(r)) != NULL) {
		if (o->h_roll != NULL)
			sh_errf(e, "%s: %s is rolling on %s", h->h_name,
			    o->h_name, strrchr(r->hr_copy, '/') + 1);
		else
			sh_errf(e, "%s: %s is starting", h->h_name, o->h_name);
		rc = 2;
	}
	if (rc == 0 && h->h_kind == SH_SYSTEM &&
	    (b = booted(env->he_z, h->h_active, e)) < 0)
		rc = -1;
	if (rc != 0 || house_log(h, "a", e) != 0) {
		roll_free(r);
		return (rc > 0 ? rc : -1);
	}
	h->h_state = SH_H_ROLLING;
	h->h_roll = r;
	r->hr_attend = attend;
	if (b) {
		roll_job(r, outer_end);
		outer(h, "roll", NULL);
		return (0);
	}
	roll_job(r, roll_end);
	stop_steps(&h->h_job, h);
	sh_job_call(&h->h_job, "save", roll_save, r);
	sh_job_call(&h->h_job, "replay", roll_plan, r);
	sh_job_run(&h->h_job, env->he_kq);
	return (0);
}

int
sh_house_roll(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *config, struct sh_hattend *attend, struct sh_err *e)
{
	int rc;

	if (busy(h, e) != 0 ||
	    (h->h_kind == SH_SYSTEM && other_booted(h, e) != 0))
		return (-1);
	/* any stall lifted first, a freeze among them (plan 7.4) */
	if (h->h_stall != NULL) {
		if (sh_zfs_inherit(h->h_env->he_z, h->h_active, "shtetl:stall",
		    e) != 0)
			return (-1);
		free(h->h_stall);
		h->h_stall = NULL;
	}
	if ((rc = roll_begin(hp, np, h, config, attend, e)) == 1)
		sh_errf(e, "%s: up to date", h->h_name);
	return (rc == 0 ? 0 : -1);
}

void
sh_house_hangup(struct sh_house *h)
{
	struct sh_hroll *r = h->h_roll;
	const char *step;

	if (r == NULL || r->hr_attend == NULL || r->hr_hup)
		return;
	r->hr_hup = 1;
	if ((step = sh_job_step(&h->h_job)) != NULL &&
	    strcmp(step, "picker") == 0)
		sh_job_kill(&h->h_job);
}

int
sh_house_freeze(struct sh_house *h, struct sh_err *e)
{
	if (busy(h, e) != 0 || sh_zfs_set(h->h_env->he_z, h->h_active,
	    "shtetl:stall", frozen, e) != 0)
		return (-1);
	free(h->h_stall);
	h->h_stall = sh_strdup(frozen);
	return (0);
}

int
sh_house_frozen(const struct sh_house *h)
{
	return (h->h_stall != NULL && strcmp(h->h_stall, frozen) == 0);
}

static void
restore_free(struct sh_hrestore *s)
{
	free(s->rs_held);
	free(s->rs_new);
	free(s->rs_save);
	free(s);
}

/*
 * The houses S's revert holds let go: each started again by a job of
 * its own (house_restart) where AGAIN, else left active as it is.
 */
static void
let_go(struct sh_hrestore *s, int again)
{
	size_t i;

	for (i = 0; i < s->rs_nheld; i++) {
		if (again) {
			house_restart(s->rs_held[i]);
		} else {
			s->rs_held[i]->h_state = SH_H_ACTIVE;
			s->rs_held[i]->h_hold = NULL;
		}
	}
	s->rs_nheld = 0;
}

/*
 * The restored version's placeholders canmount=off, each dataset of it
 * off where the active version's of the same place is: a copy is
 * noauto, and a placeholder mounted would hide the directories below
 * it that its children mount on (build run 13).
 */
static int
restore_place(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h;
	struct sh_zfs *z = h->h_env->he_z;
	struct names t;
	char cm[16], *was;
	size_t i, n = strlen(s->rs_new);
	int r;

	(void) j;
	r = tree(z, s->rs_new, &t, e);
	for (i = 1; r == 0 && i < t.n_n; i++) {
		was = join(h->h_active, t.n_v[i] + n, "");
		if (exists(z, was) && (r = sh_zfs_native(z, was, "canmount",
		    cm, sizeof (cm), e)) == 0 && strcmp(cm, "off") == 0)
			r = sh_zfs_set(z, t.n_v[i], "canmount", "off", e);
		free(was);
	}
	names_free(&t);
	return (r);
}

/* The final save, on the active version, the jail stopped. */
static int
restore_save(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;

	(void) j;
	return (take_active(s->rs_h, "save", e));
}

/*
 * The restored version made complete and the newest, the switch: the
 * house frozen on it first, shtetl:stall "frozen", so that the switch
 * carries it and nothing rolls the house until shtetl roll H (ruled
 * 2026-11-29, Q-R1), a stall it had replaced (PROPOSAL); then its
 * update snapshot, -r. What it went back from goes at the prune.
 */
static int
restore_update(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h;

	(void) j;
	if (sh_zfs_set(h->h_env->he_z, s->rs_new, "shtetl:stall", frozen,
	    e) != 0 || take(h->h_env->he_z, s->rs_new, NULL, "update",
	    e) != 0)
		return (-1);
	s->rs_complete = 1;
	free(h->h_stall);
	h->h_stall = sh_strdup(frozen);
	return (0);
}

/*
 * The restored version mounted at its own path, placeholders not, as a
 * roll's new version is while it is made: its update snapshot holds
 * what it holds there, and the swap moves it.
 */
static int
restore_mount(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;

	(void) j;
	return (tree_mount(s->rs_h->h_env->he_z, s->rs_new, e));
}

static int
restore_swap(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;

	(void) j;
	return (swap(s->rs_h, s->rs_new, e));
}

/*
 * What there is of the restored version destroyed where it is not
 * complete; one the run held, complete, unmounted from its own path;
 * then the marker let go, kept until then for the next start.
 */
static int
restore_undo(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;
	struct sh_zfs *z = s->rs_h->h_env->he_z;
	char snap[256];
	uint64_t txg;
	int r = 0;

	(void) j;
	if (exists(z, s->rs_new)) {
		if ((r = complete(z, s->rs_new, snap, sizeof (snap), &txg,
		    e)) == 1)
			r = tree_unmount(z, s->rs_new, e);
		else if (r == 0)
			r = tree_destroy(z, s->rs_new, e);
	}
	if (r == 0)
		r = sh_zfs_inherit(z, s->rs_h->h_active, "shtetl:making", e);
	return (r);
}

/* The undoing over: the old version started again. */
static void
undone(struct sh_job *j, const char *why, void *arg)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h;

	(void) j;
	if (why != NULL) {
		sh_errf(h->h_env->he_err, "house %s: %s", h->h_name, why);
		sh_errf(&h->h_lerr, "failed: %s", why);
	}
	h->h_state = SH_H_ACTIVE;
	h->h_restore = NULL;
	act_over(h);
	let_go(s, 1);
	restore_free(s);
	idle(h);
}

/*
 * The restore over: the house active on the restored version, the beam
 * told; or, failed before the update snapshot, the old version started
 * again and what there is of the restored one destroyed; or, failed
 * after it, said, the next start taking the version as it finds it.
 */
static void
restore_end(struct sh_job *j, const char *why, void *arg)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h;
	const struct sh_houseenv *env = h->h_env;

	(void) j;
	if (why != NULL) {
		sh_errf(env->he_err, "house %s: %s", h->h_name, why);
		sh_errf(&h->h_lerr, "failed: %s", why);
	} else {
		sh_errf(&h->h_lerr, "version %s", h->h_active);
	}
	if (why == NULL || s->rs_complete) {
		h->h_state = strcmp(h->h_active, s->rs_new) == 0 ?
		    SH_H_ACTIVE : SH_H_FAILED;
		h->h_restore = NULL;
		act_over(h);
		let_go(s, 1);
		restore_free(s);
		if (why == NULL)
			env->he_beam(env->he_parg);
		idle(h);
		return;
	}
	/* started first: a refusal undoing it stops nothing */
	sh_job_init(&h->h_job, h->h_log, undone, s);
	start_steps(h);
	sh_job_call(&h->h_job, "undo", restore_undo, s);
	sh_job_run(&h->h_job, env->he_kq);
}

/*
 * What came after S's save destroyed, a save at a time, the newest
 * first, of the own data and the version: the container runs on, and a
 * refusal, as of one the beam is sending, stops nothing. The version is
 * marked first, shtetl:lakeback, for the lake's copy to follow it
 * (prune.h).
 */
static int
back_newer(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h;
	struct sh_zfs *z = h->h_env->he_z;
	struct names t[2] = { { NULL, 0 }, { NULL, 0 } }, n = { NULL, 0 };
	char *data = data_of(h->h_env, h->h_name), *snap;
	size_t i, k, w;
	int r;

	(void) j;
	if ((r = sh_zfs_set(z, h->h_active, "shtetl:lakeback", s->rs_save,
	    e)) == 0 && (r = tree(z, data, &t[0], e)) == 0 &&
	    (r = tree(z, h->h_active, &t[1], e)) == 0)
		r = sh_zfs_snapshots(z, h->h_active, name_add, &n, e);
	for (k = n.n_n; r == 0 && k > 0 &&
	    strcmp(n.n_v[k - 1], s->rs_save) != 0; k--) {
		for (w = 0; w < 2; w++) {
			for (i = 0; r == 0 && i < t[w].n_n; i++) {
				snap = join(t[w].n_v[i], "@", n.n_v[k - 1]);
				if (exists(z, snap))
					r = sh_zfs_destroy(z, snap, e);
				free(snap);
			}
		}
	}
	names_free(&t[0]);
	names_free(&t[1]);
	names_free(&n);
	free(data);
	return (r);
}

/*
 * The jail stopped, the going back begun: shtetl:back on the version
 * names the save, and every start until it is done goes on with it
 * (start_back).
 */
static int
back_mark(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;

	(void) j;
	return (sh_zfs_set(s->rs_h->h_env->he_z, s->rs_new, "shtetl:back",
	    s->rs_save, e));
}

/*
 * The revert's steps after its check: the placeholders, the mount, each
 * held house's jail stopped, then H's, the final save, the update
 * snapshot, the swap and the start; to a save, what is newer destroyed,
 * the jails stopped, the mark and the start.
 */
static void
restore_steps(struct sh_job *j, struct sh_hrestore *s)
{
	struct sh_house *h = s->rs_h;
	char file[1024];
	size_t i;

	if (s->rs_save != NULL) {
		sh_job_call(j, "newer", back_newer, s);
	} else {
		sh_job_call(j, "placeholders", restore_place, s);
		sh_job_call(j, "mount", restore_mount, s);
	}
	for (i = 0; i < s->rs_nheld; i++) {
		block_path(s->rs_held[i], file, sizeof (file));
		sh_jail_stop(j, file, s->rs_held[i]->h_name);
	}
	stop_steps(j, h);
	if (s->rs_save != NULL) {
		sh_job_call(j, "back", back_mark, s);
	} else {
		sh_job_call(j, "save", restore_save, s);
		sh_job_call(j, "update", restore_update, s);
		sh_job_call(j, "swap", restore_swap, s);
	}
	start_steps(h);
}

/*
 * Each candidate of C's N of another house than D's, the candidate I,
 * nested in D (cand_in) whose directory D's snapshot TO lacks, marked
 * in LOST: stranded, were D to go back to TO.
 */
static int
strands(struct sh_zfs *z, const struct cand *c, size_t n, size_t d,
    const char *to, int *lost, struct sh_err *e)
{
	struct stat st;
	char at[1024], p[3072];
	size_t k;

	if (sh_zfs_mount(z, c[d].c_name, e) != 0 || sh_zfs_mounted(z,
	    c[d].c_name, at, sizeof (at), e) != 1) {
		sh_errf(e, "%s: not mounted", c[d].c_name);
		return (-1);
	}
	for (k = 0; k < n; k++) {
		if (strcmp(c[k].c_house, c[d].c_house) == 0 ||
		    cand_in(c, n, k) != d)
			continue;
		(void) snprintf(p, sizeof (p), "%s/.zfs/snapshot/%s/%s", at,
		    to, c[k].c_at);
		if (lstat(p, &st) == 0)
			continue;
		if (errno != ENOENT) {
			sh_errf(e, "%s: %s", p, strerror(errno));
			return (-1);
		}
		lost[k] = 1;
	}
	return (0);
}

/*
 * The revert's check (m5-nest, Q-N2 (c1), plan 7.5), its first step:
 * each dataset of another house nested in one, D, of H's own data is
 * stranded where the snapshot that D's trim goes to, by the restored
 * version's line, or the save, lacks its directory (strands). Every
 * other house whose jail sees a stranded one (seen), a house being made
 * by the recipe its ask resolved, any other by the one it holds, a
 * failed one having no jail, is held where S was asked to stop them.
 * Refused: "K is rolling", one of them not active; "K sees P, which
 * the version predates: restore with --stop-nested", each such house
 * and the stranded path it sees, S not asked. Then the rest of the
 * steps.
 */
static int
restore_nested(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h, *o;
	struct sh_zfs *z = h->h_env->he_z;
	const struct sh_node *req = NULL;
	struct sh_rec rec;
	struct sh_line l;
	struct cand *c = NULL;
	const char *at;
	char to[256], *buf = NULL;
	size_t i, k, n = 0, len = 0, listed = 0;
	int r, t, *lost;
	FILE *f;

	if ((r = sh_line_read(z, s->rs_new, &l, e)) >= 0)
		r = cands(z, h->h_env->he_run, &c, &n, e);
	lost = sh_calloc(n + 1, sizeof (*lost));
	for (i = 0; r == 0 && i < n; i++) {
		if (strcmp(c[i].c_house, h->h_name) != 0)
			continue;
		at = s->rs_save != NULL ? s->rs_save : to;
		if (at != to || (t = sh_trim_to(z, c[i].c_name, sh_line_later,
		    &l, to, sizeof (to), e)) == 1)
			r = strands(z, c, n, i, at, lost, e);
		else
			r = t;
	}
	f = sh_memstream(&buf, &len);
	for (i = 0; r == 0 && i < *s->rs_n; i++) {
		o = (*s->rs_list)[i];
		/* a system requires nothing: it sees no house's data */
		if (o == h || o->h_kind == SH_SYSTEM ||
		    o->h_state == SH_H_FAILED)
			continue;
		(void) memset(&rec, 0, sizeof (rec));
		if (o->h_make != NULL)
			req = sh_obj_get(o->h_make->hm_recipe.rc_merged,
			    "requires");
		else
			r = house_rec(o, &rec, &req, e);
		if (r == 0)
			r = seen(c, n, o->h_name, req, 0, e);
		sh_rec_free(&rec);
		for (k = 0; r == 0 && k < n && !(lost[k] && c[k].c_ro >= 0);
		    k++)
			;
		if (r != 0 || k == n)
			continue;
		if (o->h_state != SH_H_ACTIVE) {
			sh_errf(e, "%s is %s", o->h_name, states[o->h_state]);
			r = -1;
		} else if (!s->rs_stop) {
			(void) fprintf(f, "%s%s sees %s", listed++ > 0 ? ", " :
			    "", o->h_name, c[k].c_path);
		} else {
			s->rs_held = sh_realloc(s->rs_held, (s->rs_nheld + 1) *
			    sizeof (*s->rs_held));
			s->rs_held[s->rs_nheld++] = o;
		}
	}
	(void) fclose(f);
	if (r == 0 && listed > 0) {
		sh_errf(e, "%s, which the %s predates: restore with "
		    "--stop-nested", buf, s->rs_save != NULL ? "save" :
		    "version");
		r = -1;
	}
	if (r != 0)
		s->rs_nheld = 0;
	for (i = 0; i < s->rs_nheld; i++) {
		s->rs_held[i]->h_state = SH_H_HELD;
		s->rs_held[i]->h_hold = h;
	}
	if (r == 0)
		restore_steps(j, s);
	free(buf);
	free(lost);
	cands_free(c, n);
	sh_line_free(&l);
	return (r);
}

/* The beam's word on the restore: the job begun, or the restore's end. */
static void
restored(void *arg, const char *copy, const char *why)
{
	struct sh_hrestore *s = arg;
	struct sh_house *h = s->rs_h;
	char *w;

	(void) copy;
	s->rs_beaming = 0;
	sh_job_init(&h->h_job, h->h_log, restore_end, s);
	if (why != NULL) {
		w = join("restore: ", why, "");
		restore_end(&h->h_job, w, s);
		free(w);
		return;
	}
	sh_job_call(&h->h_job, "nested", restore_nested, s);
	sh_job_run(&h->h_job, h->h_env->he_kq);
}

int
sh_house_saves(const struct sh_house *h, char ***vp, size_t *np,
    struct sh_err *e)
{
	struct sh_zfs *z = h->h_env->he_z;
	struct names all = { NULL, 0 }, n = { NULL, 0 };
	char first[256], *data, *own;
	uint64_t txg;
	size_t i = 0;
	int r = 0;

	if (h->h_active != NULL && (r = complete(z, h->h_active, first,
	    sizeof (first), &txg, e)) == 1)
		r = sh_zfs_snapshots(z, h->h_active, name_add, &all, e);
	data = data_of(h->h_env, h->h_name);
	while (i < all.n_n && strcmp(all.n_v[i], first) != 0)
		i++;
	for (; r == 0 && i < all.n_n; i++) {
		own = join(data, "@", all.n_v[i]);
		if (exists(z, own))
			(void) name_add(&n, all.n_v[i]);
		free(own);
	}
	free(data);
	names_free(&all);
	*vp = n.n_v;
	*np = n.n_n;
	return (r);
}

/* H begun going back to SAVE, of its active version (restore-save). */
static int
restore_back(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *save, int stop, struct sh_err *e)
{
	struct names n;
	struct sh_hrestore *s;
	int r;

	if (sh_house_saves(h, &n.n_v, &n.n_n, e) != 0)
		return (-1);
	r = names_have(&n, save);
	names_free(&n);
	if (!r) {
		sh_errf(e, "%s: no save to go back to", save);
		return (-1);
	}
	if (h->h_kind == SH_SYSTEM &&
	    (r = booted(h->h_env->he_z, h->h_active, e)) != 0)
		return (r < 0 ? -1 : enter(h, SH_H_RESTORING, "restore", save,
		    e));
	if ((h->h_kind == SH_SYSTEM && other_booted(h, e) != 0) ||
	    house_log(h, "a", e) != 0)
		return (-1);
	s = sh_calloc(1, sizeof (*s));
	s->rs_h = h;
	s->rs_list = hp;
	s->rs_n = np;
	s->rs_new = sh_strdup(h->h_active);
	s->rs_save = sh_strdup(save);
	s->rs_complete = 1;
	s->rs_stop = stop;
	h->h_restore = s;
	h->h_state = SH_H_RESTORING;
	sh_errf(&h->h_lerr, "restore %s@%s", h->h_active, save);
	sh_job_init(&h->h_job, h->h_log, restore_end, s);
	sh_job_call(&h->h_job, "nested", restore_nested, s);
	sh_job_run(&h->h_job, h->h_env->he_kq);
	return (0);
}

int
sh_house_restore(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *to, int stop, struct sh_err *e)
{
	const struct sh_houseenv *env = h->h_env;
	struct sh_hrestore *s;
	char house[256], top[1024], *new;
	int r;

	if (busy(h, e) != 0)
		return (-1);
	new = join(h->h_active, "@", to);
	r = exists(env->he_z, new);
	free(new);
	if (r)
		return (restore_back(hp, np, h, to, stop, e));
	if (env->he_lake == NULL) {
		sh_errf(e, "no lake space");
		return (-1);
	}
	(void) snprintf(top, sizeof (top), "%s/%ss/%s", env->he_lake,
	    sh_kind_name(h->h_kind), to);
	if ((r = sh_zfs_user(env->he_z, top, "shtetl:house", house,
	    sizeof (house), e)) < 0)
		return (-1);
	if (r == 1 || strcmp(house, h->h_name) != 0) {
		sh_errf(e, "%s: not %s's", to, h->h_name);
		return (-1);
	}
	/*
	 * the active one's undoing would start its jail, then unmount it;
	 * any other the house's from before the beam makes it (m5-owned)
	 */
	new = join(env->he_run, top + strlen(env->he_lake), "");
	if (strcmp(new, h->h_active) == 0) {
		sh_errf(e, "%s: active", to);
		r = -1;
	} else if (h->h_kind == SH_SYSTEM &&
	    (r = booted(env->he_z, h->h_active, e)) != 0) {
		/* the system the host runs: restored from outer space */
		free(new);
		return (r < 0 ? -1 : enter(h, SH_H_RESTORING, "restore", to,
		    e));
	} else if (h->h_kind == SH_SYSTEM && other_booted(h, e) != 0) {
		r = -1;
	} else if ((r = house_log(h, "a", e)) == 0 &&
	    (r = sh_zfs_set(env->he_z, h->h_active, "shtetl:making", new,
	    e)) != 0) {
		act_over(h);
	}
	if (r != 0) {
		free(new);
		return (-1);
	}
	s = sh_calloc(1, sizeof (*s));
	s->rs_h = h;
	s->rs_list = hp;
	s->rs_n = np;
	s->rs_new = new;
	s->rs_beaming = 1;
	s->rs_stop = stop;
	h->h_restore = s;
	h->h_state = SH_H_RESTORING;
	sh_errf(&h->h_lerr, "restore %s", top);
	env->he_restore(env->he_parg, top, h->h_name, restored, s);
	return (0);
}

int
sh_house_activate(struct sh_house *h, struct sh_err *e)
{
	int r;

	if (h->h_kind != SH_SYSTEM) {
		sh_errf(e, "%s: not a system", h->h_name);
		return (-1);
	}
	if (busy(h, e) != 0 || (r = booted(h->h_env->he_z, h->h_active,
	    e)) < 0)
		return (-1);
	if (r == 1)
		return (sh_house_boot(h, e));
	return (enter(h, SH_H_STARTING, "activate", NULL, e));
}

int
sh_house_boot(struct sh_house *h, struct sh_err *e)
{
	const struct sh_houseenv *env = h->h_env;
	char at[1024], file[1100];
	int r;

	if (sh_zpool_bootfs(env->he_z, h->h_active, e) != 0 ||
	    (r = booted(env->he_z, h->h_active, e)) < 0)
		return (-1);
	if (r == 1)
		return (sh_loader_stage(env->he_loader, e));
	r = -1;
	if (sh_zfs_mount(env->he_z, h->h_active, e) == 0 &&
	    sh_zfs_mounted(env->he_z, h->h_active, at, sizeof (at), e) == 1) {
		(void) snprintf(file, sizeof (file), "%s/boot/loader.efi", at);
		r = sh_loader_stage(file, e);
	}
	return (tree_unmount(env->he_z, h->h_active, e) != 0 ? -1 : r);
}

void
sh_house_next(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *config)
{
	const struct sh_houseenv *env = h->h_env;
	char *buf = NULL, *why, pfx[300];
	struct sh_err q, he;
	size_t len = 0;
	FILE *f;

	if (h->h_state == SH_H_ACTIVE && h->h_nowed > 0) {
		house_mounts(h);
		return;
	}
	/* a system rolls only when the person asks (ruled 2026-12-23, Q-Y1) */
	if (h->h_state != SH_H_ACTIVE || h->h_stall != NULL ||
	    h->h_kind == SH_SYSTEM)
		return;
	f = sh_memstream(&buf, &len);
	sh_err_init(&q, f, "");
	if (roll_begin(hp, np, h, config, NULL, &q) < 0) {
		(void) fflush(f);
		why = sh_calloc(1, len + 8);
		(void) snprintf(why, len + 8, "next: %.*s",
		    (int)strcspn(buf, "\n"), buf);
		(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ",
		    env->he_err->se_prefix, h->h_name);
		sh_err_init(&he, env->he_err->se_out, pfx);
		sh_errf(&he, "%s", why);
		/* stalled, not asked again; in ZFS too, where it takes it */
		(void) sh_zfs_set(env->he_z, h->h_active, "shtetl:stall", why,
		    &he);
		h->h_stall = why;
		sh_notify(env->he_kq, env->he_logdir, config, "house",
		    h->h_name, why, env->he_err);
	}
	(void) fclose(f);
	free(buf);
}

const char *
sh_house_state(const struct sh_house *h, const char **step)
{
	*step = NULL;
	if (h->h_state == SH_H_ACTIVE && h->h_stall != NULL)
		return ("stalled");
	if (h->h_state == SH_H_ACTIVE || h->h_state == SH_H_FAILED ||
	    h->h_state == SH_H_HELD)
		return (states[h->h_state]);
	if (h->h_make != NULL && h->h_make->hm_pulling)
		*step = "pull";
	else if (h->h_restore != NULL && h->h_restore->rs_beaming)
		*step = "beam";
	else
		*step = sh_job_step(&h->h_job);
	return (states[h->h_state]);
}

void
sh_house_status(const struct sh_house *h, FILE *out)
{
	const char *step, *word = sh_house_state(h, &step), *arg = step;

	if (h->h_state == SH_H_HELD)
		arg = h->h_hold->h_name;
	else if (h->h_state == SH_H_ACTIVE && h->h_stall != NULL)
		arg = h->h_stall;
	else if (h->h_state == SH_H_ACTIVE)
		arg = strrchr(h->h_active, '/') + 1;
	if (h->h_state == SH_H_FAILED)
		(void) fprintf(out, "house %s failed\n", h->h_name);
	else
		(void) fprintf(out, "house %s %s %s\n", h->h_name, word,
		    arg != NULL ? arg : "");
}

int
sh_house_queue(const struct sh_house *h, char ***vp,
    size_t *np, struct sh_err *e)
{
	const struct sh_hroll *r = h->h_roll;
	struct sh_zfs *z = h->h_env->he_z;
	struct names w = { NULL, 0 };
	char o[1024], pfx[300], *snap;
	struct sh_err q;
	uint64_t g, at;
	int rc = 0;

	(void) snprintf(pfx, sizeof (pfx), "%shouse %s: queued: ",
	    e->se_prefix, h->h_name);
	sh_err_init(&q, e->se_out, pfx);
	/* after the version a roll is on, else the active one's origin */
	if (r != NULL && r->hr_next != NULL)
		snap = join(r->hr_copy, "@", r->hr_next);
	else if (h->h_active == NULL || (rc = sh_zfs_origin(z, h->h_active,
	    o, sizeof (o), &q)) != 1)
		goto out;	/* none made, or a hand's: none queued */
	else
		snap = sh_strdup(o);
	if ((rc = sh_zfs_snapinfo(z, snap, &g, &at, &q)) == 0) {
		*strchr(snap, '@') = '\0';
		rc = waiting(h, snap, at, 0, &w, &q);
	}
	free(snap);
out:
	*vp = w.n_v;
	*np = w.n_n;
	return (rc);
}

int
sh_house_queued(const struct sh_house *h, FILE *out,
    struct sh_err *e)
{
	char **v;
	size_t i, n;
	int rc = sh_house_queue(h, &v, &n, e);

	if (n > 0) {
		(void) fprintf(out, "house %s queued", h->h_name);
		for (i = 0; i < n; i++)
			(void) fprintf(out, " %s", v[i]);
		(void) fputc('\n', out);
	}
	for (i = 0; i < n; i++)
		free(v[i]);
	free(v);
	return (rc);
}

void
sh_house_stop(struct sh_house *h)
{
	if (h->h_state == SH_H_ACTIVE || h->h_state == SH_H_FAILED ||
	    h->h_state == SH_H_HELD)
		return;
	if ((h->h_make == NULL || !h->h_make->hm_pulling) &&
	    (h->h_restore == NULL || !h->h_restore->rs_beaming))
		sh_job_stop(&h->h_job, h->h_env->he_kq);
	if (h->h_make != NULL)
		make_free(h->h_make);
	h->h_make = NULL;
	if (h->h_restore != NULL) {
		let_go(h->h_restore, 0);
		restore_free(h->h_restore);
	}
	h->h_restore = NULL;
	if (h->h_roll != NULL)
		roll_free(h->h_roll);
	h->h_roll = NULL;
	act_over(h);
}

int
sh_house_on(const struct sh_house *h, char *f, size_t flen, char *v,
    size_t vlen, struct sh_err *e)
{
	char o[1024], *at;
	int r = 0;

	if (h->h_active != NULL && (r = sh_zfs_origin(h->h_env->he_z,
	    h->h_active, o, sizeof (o), e)) == 1) {
		at = strchr(o, '@');
		(void) snprintf(v, vlen, "%s", at + 1);
		*at = '\0';
		(void) snprintf(f, flen, "%s", strrchr(o, '/') + 1);
	}
	return (r);
}

static int
counted(void *arg, const char *snap)
{
	(void) snap;
	++*(size_t *)arg;
	return (0);
}

/* Whether X is one of the N of V. */
static int
held(const uint64_t *v, size_t n, uint64_t x)
{
	while (n > 0) {
		if (v[--n] == x)
			return (1);
	}
	return (0);
}

/*
 * OWN's snapshots that its copy COPY lacks by guid, their createtxgs
 * added to *TP and *NT, each once; OWN's count into *NOWN. Neither need
 * be there. 0, or -1 said to E.
 */
static int
lacks(struct sh_zfs *z, const char *own, const char *copy, uint64_t **tp,
    size_t *nt, size_t *nown, struct sh_err *e)
{
	struct names s[2] = { { NULL, 0 }, { NULL, 0 } };
	const char *ds[2] = { own, copy };
	uint64_t *g[2], *t[2];
	char *name;
	size_t i, k;
	int r = 0;

	for (i = 0; i < 2; i++) {
		if (r == 0 && exists(z, ds[i]))
			r = sh_zfs_snapshots(z, ds[i], name_add, &s[i], e);
		g[i] = sh_calloc(s[i].n_n + 1, sizeof (uint64_t));
		t[i] = sh_calloc(s[i].n_n + 1, sizeof (uint64_t));
		for (k = 0; r == 0 && k < s[i].n_n; k++) {
			name = join(ds[i], "@", s[i].n_v[k]);
			r = sh_zfs_snapinfo(z, name, &g[i][k], &t[i][k], e);
			free(name);
		}
	}
	for (k = 0; r == 0 && k < s[0].n_n; k++) {
		if (held(g[1], s[1].n_n, g[0][k]) || held(*tp, *nt, t[0][k]))
			continue;
		*tp = sh_realloc(*tp, (*nt + 1) * sizeof (**tp));
		(*tp)[(*nt)++] = t[0][k];
	}
	*nown = s[0].n_n;
	for (i = 0; i < 2; i++) {
		names_free(&s[i]);
		free(g[i]);
		free(t[i]);
	}
	return (r);
}

/* Versions by when they were made, then by name. */
static int
hver_cmp(const void *a, const void *b)
{
	const struct sh_hver *x = a, *y = b;

	if (x->hv_made != y->hv_made)
		return (x->hv_made < y->hv_made ? -1 : 1);
	return (strcmp(x->hv_name, y->hv_name));
}

/*
 * TOP, the root's child of a space's containers or systems, added to
 * H's versions *VP and *NP where its shtetl:house is H and it is
 * complete, or found there by its name; with RUN, the run's, the
 * snapshots its copy on the lake lacks added to *TP and *NT. 0, or -1
 * said to E.
 */
static int
kept_top(const struct sh_house *h, const char *top, int run,
    struct sh_hver **vp, size_t *np, uint64_t **tp, size_t *nt,
    struct sh_err *e)
{
	const struct sh_houseenv *env = h->h_env;
	const char *word = strrchr(top, '/') + 1;
	char house[256], snap[256], *name;
	struct sh_hver *v;
	uint64_t txg;
	int64_t made;
	size_t i;
	int r;

	if ((r = sh_zfs_user(env->he_z, top, "shtetl:house", house,
	    sizeof (house), e)) != 0 || strcmp(house, h->h_name) != 0 ||
	    (r = complete(env->he_z, top, snap, sizeof (snap), &txg,
	    e)) != 1)
		return (r < 0 ? -1 : 0);
	for (i = 0; i < *np && strcmp((*vp)[i].hv_name, word) != 0; i++)
		;
	if (i == *np) {
		name = join(top, "@", snap);
		r = sh_zfs_created(env->he_z, name, &made, e);
		free(name);
		if (r != 0)
			return (-1);
		*vp = sh_realloc(*vp, (*np + 1) * sizeof (**vp));
		(void) memset(&(*vp)[i], 0, sizeof (**vp));
		(*vp)[i].hv_name = sh_strdup(word);
		(*vp)[i].hv_made = made;
		(*np)++;
	}
	v = &(*vp)[i];
	if (!run) {
		v->hv_lake = 1;
		return (v->hv_run ? 0 : sh_zfs_snapshots(env->he_z, top,
		    counted, &v->hv_snaps, e));
	}
	v->hv_run = 1;
	/* with no lake, nothing to lack (Q-T8) */
	if (env->he_lake == NULL)
		return (sh_zfs_snapshots(env->he_z, top, counted,
		    &v->hv_snaps, e));
	name = join(env->he_lake, top + strlen(env->he_run), "");
	r = lacks(env->he_z, top, name, tp, nt, &v->hv_snaps, e);
	free(name);
	return (r);
}

int
sh_house_kept(const struct sh_house *h, struct sh_hver **vp, size_t *np,
    size_t *left, struct sh_err *e)
{
	static const char *const dirs[] = { "/containers", "/systems" };
	const struct sh_houseenv *env = h->h_env;
	const char *space[2] = { env->he_run, env->he_lake };
	struct names tops = { NULL, 0 };
	char *dir, *own, *copy;
	uint64_t *t = NULL;
	size_t i, k, nt = 0, n;
	int r = 0;

	*vp = NULL;
	*np = 0;
	/* the run's first: a version's snapshots are counted there */
	for (i = 0; r == 0 && i < 4 && space[i / 2] != NULL; i++) {
		dir = join(space[i / 2], dirs[i % 2], "");
		r = sh_zfs_children(env->he_z, dir, name_add, &tops, e);
		for (k = 0; r == 0 && k < tops.n_n; k++)
			r = kept_top(h, tops.n_v[k], i < 2, vp, np, &t, &nt,
			    e);
		names_free(&tops);
		free(dir);
	}
	if (r == 0 && env->he_lake != NULL) {
		own = data_of(env, h->h_name);
		copy = join(env->he_lake, own + strlen(env->he_run), "");
		r = lacks(env->he_z, own, copy, &t, &nt, &n, e);
		free(own);
		free(copy);
	}
	free(t);
	if (r != 0) {
		sh_hver_free(*vp, *np);
		*vp = NULL;
		*np = 0;
		nt = 0;
	} else if (*np > 0) {
		qsort(*vp, *np, sizeof (**vp), hver_cmp);
	}
	*left = nt;
	return (r);
}

void
sh_hver_free(struct sh_hver *v, size_t n)
{
	while (n > 0)
		free(v[--n].hv_name);
	free(v);
}
