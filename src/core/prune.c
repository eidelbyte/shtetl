/*
 * The prune: both spaces read whole, every filesystem with its origin
 * and its snapshots with their guids and createtxgs. The houses' lines
 * (m5-revert, m5-own-line), at the start of a convergence: the lake's
 * copies of each house's own data trimmed, then the versions past the
 * line, the run's before the lake's copies. The keeps, at its end: the
 * houses' versions, then the foundations', the run's copies before the
 * lake's, so that what one destroys frees what the next would keep,
 * within one prune.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/err.h"
#include "core/mem.h"
#include "core/prune.h"
#include "core/trim.h"
#include "core/zfs.h"

/* A snapshot: ds@snap, its guid and createtxg. */
struct psnap {
	char		*ps_name;
	uint64_t	ps_guid;
	uint64_t	ps_txg;
};

/* A filesystem: the snapshot it is a clone of, or NULL; its own. */
struct pfs {
	char		*pf_name;
	char		*pf_origin;
	struct psnap	*pf_snaps;	/* oldest first */
	size_t		pf_n;
	int		pf_gone;	/* destroyed by this prune */
};

/* A space below its root, each filesystem before its children. */
struct pspace {
	struct pfs	*pp_fs;
	size_t		pp_n;
};

enum { LAKE, RUN };

struct prune {
	struct sh_zfs	*p_z;
	FILE		*p_log;
	struct sh_err	*p_e;
	const char	*p_root[2];
	struct pspace	p_sp[2];
	int		p_rc;
};

/*
 * A house version below a pair's root: its house, and the createtxg of
 * its newest create or update snapshot, which orders it (m5-restore,
 * PROPOSAL): a restore's update snapshot makes the version it brings
 * back the newest. 0 where it holds none, not complete: no snapshot's
 * createtxg is 0.
 */
struct pver {
	struct pfs	*pv_top;
	char		*pv_house;
	uint64_t	pv_txg;
};

static const char *const kinds[] = { "containers", "systems" };

/* Names, as a walk finds them. */
struct names {
	char	**n_v;
	size_t	n_n;
};

static char *
join(const char *a, const char *b, const char *c)
{
	size_t n = strlen(a) + strlen(b) + strlen(c) + 1;
	char *s = sh_calloc(1, n);

	(void) snprintf(s, n, "%s%s%s", a, b, c);
	return (s);
}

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

/* Whether NAME, a filesystem or a snapshot, is ROOT's or below it. */
static int
in(const char *name, const char *root)
{
	size_t n = strlen(root);

	return (strncmp(name, root, n) == 0 && (name[n] == '\0' ||
	    name[n] == '/' || name[n] == '@'));
}

/* Whether the filesystem NAME is a child of ROOT. */
static int
child(const char *name, const char *root)
{
	size_t n = strlen(root);

	return (strncmp(name, root, n) == 0 && name[n] == '/' &&
	    strchr(name + n + 1, '/') == NULL);
}

static int
fs_add(void *arg, const char *name)
{
	struct pspace *sp = arg;

	sp->pp_fs = sh_realloc(sp->pp_fs, (sp->pp_n + 1) *
	    sizeof (struct pfs));
	(void) memset(&sp->pp_fs[sp->pp_n], 0, sizeof (struct pfs));
	sp->pp_fs[sp->pp_n++].pf_name = sh_strdup(name);
	return (0);
}

/* A walk of a filesystem's snapshots, each read with its guid and txg. */
struct swalk {
	struct prune	*sw_p;
	struct pfs	*sw_f;
};

static int
snap_add(void *arg, const char *snap)
{
	struct swalk *w = arg;
	struct pfs *f = w->sw_f;
	struct psnap *s;

	f->pf_snaps = sh_realloc(f->pf_snaps, (f->pf_n + 1) * sizeof (*s));
	s = &f->pf_snaps[f->pf_n++];
	s->ps_name = join(f->pf_name, "@", snap);
	return (sh_zfs_snapinfo(w->sw_p->p_z, s->ps_name, &s->ps_guid,
	    &s->ps_txg, w->sw_p->p_e));
}

/* The space below ROOT, read whole into SP: 0, or -1. */
static int
space_read(struct prune *p, const char *root, struct pspace *sp)
{
	struct swalk w = { p, NULL };
	char origin[1024];
	size_t i;
	int r;

	(void) fs_add(sp, root);
	for (i = 0; i < sp->pp_n; i++) {
		if (sh_zfs_children(p->p_z, sp->pp_fs[i].pf_name, fs_add, sp,
		    p->p_e) != 0)
			return (-1);
	}
	for (i = 0; i < sp->pp_n; i++) {
		w.sw_f = &sp->pp_fs[i];
		if ((r = sh_zfs_origin(p->p_z, w.sw_f->pf_name, origin,
		    sizeof (origin), p->p_e)) < 0 ||
		    sh_zfs_snapshots(p->p_z, w.sw_f->pf_name, snap_add, &w,
		    p->p_e) != 0)
			return (-1);
		if (r == 1)
			w.sw_f->pf_origin = sh_strdup(origin);
	}
	return (0);
}

static void
space_free(struct pspace *sp)
{
	struct pfs *f;
	size_t i, k;

	for (i = 0; i < sp->pp_n; i++) {
		f = &sp->pp_fs[i];
		for (k = 0; k < f->pf_n; k++)
			free(f->pf_snaps[k].ps_name);
		free(f->pf_snaps);
		free(f->pf_origin);
		free(f->pf_name);
	}
	free(sp->pp_fs);
}

/* The filesystem NAME of SP, not destroyed by this prune: or NULL. */
static struct pfs *
fs_of(const struct pspace *sp, const char *name)
{
	size_t i;

	for (i = 0; i < sp->pp_n; i++) {
		if (!sp->pp_fs[i].pf_gone &&
		    strcmp(sp->pp_fs[i].pf_name, name) == 0)
			return (&sp->pp_fs[i]);
	}
	return (NULL);
}

/* The snapshot NAME of SP: or NULL. */
static const struct psnap *
snap_of(const struct pspace *sp, const char *name)
{
	const struct pfs *f;
	size_t i, k, n = strcspn(name, "@");

	for (i = 0; i < sp->pp_n; i++) {
		f = &sp->pp_fs[i];
		if (strncmp(f->pf_name, name, n) != 0 || f->pf_name[n] != '\0')
			continue;
		for (k = 0; k < f->pf_n; k++) {
			if (strcmp(f->pf_snaps[k].ps_name, name) == 0)
				return (&f->pf_snaps[k]);
		}
	}
	return (NULL);
}

/* The snapshot of ROOT's tree in SP whose guid is GUID: or NULL. */
static const struct psnap *
by_guid(const struct pspace *sp, const char *root, uint64_t guid)
{
	const struct pfs *f;
	size_t i, k;

	for (i = 0; i < sp->pp_n; i++) {
		f = &sp->pp_fs[i];
		for (k = 0; in(f->pf_name, root) && k < f->pf_n; k++) {
			if (f->pf_snaps[k].ps_guid == guid)
				return (&f->pf_snaps[k]);
		}
	}
	return (NULL);
}

/*
 * TOP's own snapshot of the version SNAP, of a dataset of its tree, is
 * of: the one of its name, as a roll snapshots a tree at once.
 */
static const struct psnap *
top_snap(const struct pfs *top, const char *snap)
{
	const char *at = strchr(snap, '@');
	size_t k;

	for (k = 0; k < top->pf_n; k++) {
		if (strcmp(strchr(top->pf_snaps[k].ps_name, '@'), at) == 0)
			return (&top->pf_snaps[k]);
	}
	return (NULL);
}

/* Whether SNAP holds shtetl:kind; with MADE, create or update. */
static int
kind(struct prune *p, const char *snap, int made)
{
	char v[64];
	int r;

	if ((r = sh_zfs_user(p->p_z, snap, "shtetl:kind", v, sizeof (v),
	    p->p_e)) < 0)
		p->p_rc = -1;
	return (r == 0 && (!made || strcmp(v, "create") == 0 ||
	    strcmp(v, "update") == 0));
}

/* F, a filesystem of the prune's, destroyed, its snapshots first. */
static int
fs_destroy(struct prune *p, struct pfs *f)
{
	struct names n = { NULL, 0 };
	char *s;
	size_t i;
	int r;

	r = sh_zfs_snapshots(p->p_z, f->pf_name, name_add, &n, p->p_e);
	for (i = 0; r == 0 && i < n.n_n; i++) {
		s = join(f->pf_name, "@", n.n_v[i]);
		r = sh_zfs_destroy(p->p_z, s, p->p_e);
		free(s);
	}
	if (r == 0 && (r = sh_zfs_destroy(p->p_z, f->pf_name, p->p_e)) == 0)
		f->pf_gone = 1;
	names_free(&n);
	return (r);
}

/* TOP's tree in SP destroyed, children first, and said: 0, or -1. */
static int
tree_destroy(struct prune *p, struct pspace *sp, const char *top)
{
	struct pfs *f;
	size_t k;

	for (k = sp->pp_n; k > 0; k--) {
		f = &sp->pp_fs[k - 1];
		if (!f->pf_gone && in(f->pf_name, top) && fs_destroy(p, f) != 0)
			return (-1);
	}
	(void) fprintf(p->p_log, "# prune %s\n", top);
	return (0);
}

/*
 * The house version TOP of SP pruned, destroyed. Nothing is a clone of
 * a house version's snapshot, since the house's own data lives outside
 * every version (m5-own-line, plan 4), so nothing is promoted first.
 */
static void
house_prune(struct prune *p, struct pspace *sp, struct pfs *top)
{
	if (tree_destroy(p, sp, top->pf_name) != 0)
		p->p_rc = -1;
}

/* The house versions of SP below the pair's root ROOT, complete or not. */
static size_t
versions(struct prune *p, struct pspace *sp, const char *root,
    struct pver **vp)
{
	struct pver *v = NULL;
	struct pfs *f;
	char house[256];
	size_t i, k, n = 0;
	int r;

	for (i = 0; i < sp->pp_n; i++) {
		f = &sp->pp_fs[i];
		if (!child(f->pf_name, root))
			continue;
		if ((r = sh_zfs_user(p->p_z, f->pf_name, "shtetl:house", house,
		    sizeof (house), p->p_e)) != 0) {
			if (r < 0)
				p->p_rc = -1;
			continue;
		}
		for (k = f->pf_n; k > 0 &&
		    !kind(p, f->pf_snaps[k - 1].ps_name, 1); k--)
			;
		v = sh_realloc(v, (n + 1) * sizeof (*v));
		v[n].pv_top = f;
		v[n].pv_house = sh_strdup(house);
		v[n++].pv_txg = k > 0 ? f->pf_snaps[k - 1].ps_txg : 0;
	}
	*vp = v;
	return (n);
}

static void
versions_free(struct pver *v, size_t n)
{
	while (n > 0)
		free(v[--n].pv_house);
	free(v);
}

/* Whether V[I] is older than the newest KEEP complete of its house's N. */
static int
beyond(const struct pver *v, size_t n, size_t i, int64_t keep)
{
	int64_t newer = 0;
	size_t k;

	for (k = 0; k < n; k++) {
		if (!v[k].pv_top->pf_gone &&
		    strcmp(v[k].pv_house, v[i].pv_house) == 0 &&
		    v[k].pv_txg > v[i].pv_txg)
			newer++;
	}
	return (newer >= keep);
}

/*
 * Where the house version TOP of the space W stands in its house's
 * line: the createtxg of the foundation version it is a clone of, as
 * the run's copy holds it, found by guid; 0, nowhere, for a version
 * that is a clone of nothing the run holds.
 */
static uint64_t
stands(const struct prune *p, int w, const struct pfs *top)
{
	const struct psnap *o, *s;

	if (top->pf_origin == NULL ||
	    (o = snap_of(&p->p_sp[w], top->pf_origin)) == NULL ||
	    (s = by_guid(&p->p_sp[RUN], p->p_root[RUN], o->ps_guid)) == NULL)
		return (0);
	return (s->ps_txg);
}

/* Whether the run holds a version of the name of T, a copy on the lake. */
static int
on_run(const struct prune *p, char *const root[2], const struct pfs *t)
{
	char *name = join(root[RUN], t->pf_name + strlen(root[LAKE]), "");
	int r = fs_of(&p->p_sp[RUN], name) != NULL;

	free(name);
	return (r);
}

/*
 * Of the N versions V of the space W, below the pair's roots ROOT, the
 * one of HOUSE standing latest past END: on the run a complete one, a
 * roll's or a restore's under way being past it too; on the lake any,
 * whose name the run holds no version of, or the beam would send it
 * back. NULL for none.
 */
static struct pfs *
past(const struct prune *p, int w, const struct pver *v, size_t n,
    const char *house, uint64_t end, char *const root[2])
{
	struct pfs *t, *got = NULL;
	uint64_t at, most = end;
	size_t i;

	for (i = 0; i < n; i++) {
		t = v[i].pv_top;
		if (t->pf_gone || strcmp(v[i].pv_house, house) != 0 ||
		    (w == RUN && v[i].pv_txg == 0) ||
		    (at = stands(p, w, t)) <= most ||
		    (w == LAKE && on_run(p, root, t)))
			continue;
		most = at;
		got = t;
	}
	return (got);
}

/* What a lake copy of own data is trimmed by: its owner on the run. */
struct owner {
	struct prune	*o_p;
	const struct pfs *o_own;
};

/*
 * Whether SNAP, a snapshot of a lake copy of own data, is past its
 * owner's line: the owner on the run, ARG, holds no snapshot of its
 * guid. The run's own data loses a snapshot only to the start's trim
 * (plan 7.1), so a copy's snapshot the owner no longer holds is one a
 * restore went back from, tagged or not yet.
 */
static int
gone_from_run(struct sh_zfs *z, void *arg, const char *snap,
    struct sh_err *e)
{
	const struct owner *o = arg;
	const struct psnap *s;
	size_t k;

	(void) z;
	(void) e;
	if ((s = snap_of(&o->o_p->p_sp[LAKE], snap)) == NULL)
		return (0);
	for (k = 0; k < o->o_own->pf_n; k++) {
		if (o->o_own->pf_snaps[k].ps_guid == s->ps_guid)
			return (0);
	}
	return (1);
}

/*
 * F, a copy on the lake, trimmed back to the newest snapshot its owner
 * on the run holds (trim.h); one whose owner the run no longer holds is
 * left as it is. 0, or -1 said.
 */
static int
follow(struct prune *p, const struct pfs *f)
{
	char *name = join(p->p_root[RUN], f->pf_name +
	    strlen(p->p_root[LAKE]), "");
	struct owner o = { p, fs_of(&p->p_sp[RUN], name) };

	free(name);
	if (o.o_own == NULL || sh_trim(p->p_z, f->pf_name, gone_from_run, &o,
	    p->p_e) == 0)
		return (0);
	p->p_rc = -1;
	return (-1);
}

/*
 * The lake's copies of the houses' own data, below <lake>/data, each
 * dataset following its owner on the run, so that the run's next save
 * goes onto it as an incremental (m5-own-line, plan 8.2). A refusal
 * stops the trim there, for the next convergence.
 */
static void
lake_data(struct prune *p)
{
	struct pspace *sp = &p->p_sp[LAKE];
	char *root = join(p->p_root[LAKE], "/data", "");
	const struct pfs *f;
	size_t i;

	for (i = 0; i < sp->pp_n; i++) {
		f = &sp->pp_fs[i];
		if (f->pf_gone || strcmp(f->pf_name, root) == 0 ||
		    !in(f->pf_name, root))
			continue;
		if (follow(p, f) != 0)
			break;
	}
	free(root);
}

/*
 * The lake's copies of the run's N versions V that went back to a save
 * (restore-save), each its owner's shtetl:lakeback to say so, following
 * the run's, and the mark let go. Without one a copy newer than its
 * owner is a person's doing, and theirs to clear (Q-B1).
 */
static void
lake_back(struct prune *p, const struct pver *v, size_t n)
{
	struct pspace *sp = &p->p_sp[LAKE];
	const struct pfs *t;
	char save[256], *copy;
	size_t i, k;
	int r;

	for (i = 0; i < n; i++) {
		t = v[i].pv_top;
		if (t->pf_gone)
			continue;
		if ((r = sh_zfs_user(p->p_z, t->pf_name, "shtetl:lakeback",
		    save, sizeof (save), p->p_e)) != 0) {
			if (r < 0)
				p->p_rc = -1;
			continue;
		}
		copy = join(p->p_root[LAKE], t->pf_name +
		    strlen(p->p_root[RUN]), "");
		for (k = 0; r == 0 && k < sp->pp_n; k++) {
			if (in(sp->pp_fs[k].pf_name, copy))
				r = follow(p, &sp->pp_fs[k]);
		}
		free(copy);
		if (r == 0 && sh_zfs_inherit(p->p_z, t->pf_name,
		    "shtetl:lakeback", p->p_e) != 0)
			p->p_rc = -1;
	}
}

/*
 * Each house's line (m5-revert, ruled 2026-11-29, Q-R1): its versions,
 * each on a later foundation version than the one before it, end at
 * its active one, the newest complete of the N of the run, V; a
 * restore makes an older version the end. Every version of the house
 * past the end, on a later foundation version, which is the one the
 * person went back from, goes from both spaces whatever the keeps: the
 * latest first, the run's first, then the lake's copies, C, of NC,
 * below ROOT. A refusal stops the house's line in that space, for the
 * next convergence. An active version standing nowhere has no line.
 */
static void
line(struct prune *p, const struct pver *v, size_t n, const struct pver *c,
    size_t nc, char *const root[2])
{
	struct pfs *t;
	uint64_t end;
	size_t i;
	int w;

	for (i = 0; i < n; i++) {
		if (v[i].pv_txg == 0 || beyond(v, n, i, 1) ||
		    (end = stands(p, RUN, v[i].pv_top)) == 0)
			continue;
		for (w = RUN; w >= LAKE; w--) {
			while ((t = past(p, w, w == RUN ? v : c,
			    w == RUN ? n : nc, v[i].pv_house, end,
			    root)) != NULL) {
				house_prune(p, &p->p_sp[w], t);
				if (!t->pf_gone)
					break;
			}
		}
	}
}

/*
 * The houses' lines: first the lake's copies of their own data, then
 * each house's line of versions, of each pair's root, then the copies
 * of those that went back to a save.
 */
static void
lines(struct prune *p)
{
	char *root[2];
	struct pver *v, *c;
	size_t k, n, nc;

	lake_data(p);
	for (k = 0; k < sizeof (kinds) / sizeof (kinds[0]); k++) {
		root[LAKE] = join(p->p_root[LAKE], "/", kinds[k]);
		root[RUN] = join(p->p_root[RUN], "/", kinds[k]);
		n = versions(p, &p->p_sp[RUN], root[RUN], &v);
		nc = versions(p, &p->p_sp[LAKE], root[LAKE], &c);
		line(p, v, n, c, nc, root);
		lake_back(p, v, n);
		versions_free(v, n);
		versions_free(c, nc);
		free(root[LAKE]);
		free(root[RUN]);
	}
}

/* The version AT, "@snap", of TOP's tree in SP destroyed, and said. */
static int
version_destroy(struct prune *p, struct pspace *sp, const char *top,
    const char *at)
{
	const struct pfs *f;
	size_t i, k;

	for (i = 0; i < sp->pp_n; i++) {
		f = &sp->pp_fs[i];
		for (k = 0; !f->pf_gone && in(f->pf_name, top) && k < f->pf_n;
		    k++) {
			if (strcmp(strchr(f->pf_snaps[k].ps_name, '@'), at) ==
			    0 && sh_zfs_destroy(p->p_z, f->pf_snaps[k].ps_name,
			    p->p_e) != 0)
				return (-1);
		}
	}
	(void) fprintf(p->p_log, "# prune %s%s\n", top, at);
	return (0);
}

/* Whether the snapshot S of the run has arrived in COPY on the lake. */
static int
arrived(struct prune *p, const struct pfs *copy, const struct psnap *s)
{
	const struct psnap *got;

	return ((got = by_guid(&p->p_sp[LAKE], copy->pf_name,
	    s->ps_guid)) != NULL && kind(p, got->ps_name, 0));
}

/*
 * The outerspace snapshots of the run's house version TOP, which outer
 * space's entry takes to copy the tree (m6-outer-space; ruled
 * 2026-12-24, Q-O5), each destroyed once the snapshot after it has
 * arrived in its copy on the lake, COPY: the copy's first, where it is
 * there, so that the beam's next incremental goes from a snapshot both
 * spaces hold. A refusal on the lake keeps the run's.
 */
static void
outerspace(struct prune *p, const struct pfs *top, const struct pfs *copy)
{
	const char *at;
	char v[16], *name;
	size_t k;
	int r;

	for (k = 0; k + 1 < top->pf_n; k++) {
		if ((r = sh_zfs_user(p->p_z, top->pf_snaps[k].ps_name,
		    "shtetl:kind", v, sizeof (v), p->p_e)) < 0)
			p->p_rc = -1;
		if (r != 0 || strcmp(v, "outerspace") != 0 ||
		    !arrived(p, copy, &top->pf_snaps[k + 1]))
			continue;
		at = strchr(top->pf_snaps[k].ps_name, '@');
		name = join(copy->pf_name, at, "");
		if ((snap_of(&p->p_sp[LAKE], name) != NULL &&
		    version_destroy(p, &p->p_sp[LAKE], copy->pf_name,
		    at) != 0) ||
		    version_destroy(p, &p->p_sp[RUN], top->pf_name, at) != 0)
			p->p_rc = -1;
		free(name);
	}
}

/*
 * The houses' versions: first each run version's outerspace snapshots
 * (outerspace); then the run's complete versions beyond RUN_KEEP whose
 * copy has arrived at their newest, and the lake's arrived copies
 * beyond LAKE_KEEP that the run holds no more.
 */
static void
houses(struct prune *p, int64_t run_keep, int64_t lake_keep)
{
	struct pspace *lake = &p->p_sp[LAKE], *run = &p->p_sp[RUN];
	const struct pfs *copy, *t;
	char *root[2], *name;
	struct pver *v, *c;
	size_t i, k, n, nc;

	for (k = 0; k < sizeof (kinds) / sizeof (kinds[0]); k++) {
		root[LAKE] = join(p->p_root[LAKE], "/", kinds[k]);
		root[RUN] = join(p->p_root[RUN], "/", kinds[k]);
		n = versions(p, run, root[RUN], &v);
		nc = versions(p, lake, root[LAKE], &c);
		for (i = 0; i < n; i++) {
			t = v[i].pv_top;
			name = join(root[LAKE], t->pf_name + strlen(root[RUN]),
			    "");
			copy = fs_of(lake, name);
			free(name);
			if (t->pf_gone || copy == NULL)
				continue;
			outerspace(p, t, copy);
			if (v[i].pv_txg != 0 && beyond(v, n, i, run_keep) &&
			    arrived(p, copy, &t->pf_snaps[t->pf_n - 1]))
				house_prune(p, run, v[i].pv_top);
		}
		for (i = 0; i < nc; i++) {
			if (c[i].pv_txg != 0 && !c[i].pv_top->pf_gone &&
			    beyond(c, nc, i, lake_keep) &&
			    !on_run(p, root, c[i].pv_top))
				house_prune(p, lake, c[i].pv_top);
		}
		versions_free(v, n);
		versions_free(c, nc);
		free(root[LAKE]);
		free(root[RUN]);
	}
}

/*
 * The createtxg of the oldest version of TOP, a foundation of the space
 * OWN or its copy, that a filesystem in either space is a clone of, by
 * guid: the run's copy keeps what the lake's copies of house versions
 * are clones of, so that each can be restored (m5-restore; ruled
 * 2026-11-29, Q-R2). UINT64_MAX when nothing is.
 */
static uint64_t
required(const struct prune *p, int own, const struct pfs *top)
{
	const struct psnap *o, *s, *v;
	uint64_t least = UINT64_MAX;
	const struct pfs *f;
	size_t i;
	int w;

	for (w = LAKE; w <= RUN; w++) {
		for (i = 0; i < p->p_sp[w].pp_n; i++) {
			f = &p->p_sp[w].pp_fs[i];
			if (!f->pf_gone && f->pf_origin != NULL &&
			    (o = snap_of(&p->p_sp[w], f->pf_origin)) != NULL &&
			    (s = by_guid(&p->p_sp[own], top->pf_name,
			    o->ps_guid)) != NULL &&
			    (v = top_snap(top, s->ps_name)) != NULL &&
			    v->ps_txg < least)
				least = v->ps_txg;
		}
	}
	return (least);
}

/*
 * The foundations of the space OWN: of each, every version older than
 * the oldest one required (ruled 2026-11-03: required and forward).
 * With none required, the run's copy goes whole, and the lake keeps its
 * newest, until foundations are made on demand (sprints/future-work.md).
 */
static void
foundations(struct prune *p, int own)
{
	struct pspace *sp = &p->p_sp[own];
	char *root = join(p->p_root[own], "/foundations", "");
	struct pfs *t;
	uint64_t least;
	size_t i, k;

	for (i = 0; i < sp->pp_n; i++) {
		t = &sp->pp_fs[i];
		if (t->pf_gone || !child(t->pf_name, root))
			continue;
		least = required(p, own, t);
		if (least == UINT64_MAX && own == RUN) {
			if (tree_destroy(p, sp, t->pf_name) != 0)
				p->p_rc = -1;
			continue;
		}
		for (k = 0; k + 1 < t->pf_n && t->pf_snaps[k].ps_txg < least;
		    k++) {
			if (version_destroy(p, sp, t->pf_name,
			    strchr(t->pf_snaps[k].ps_name, '@')) != 0) {
				p->p_rc = -1;
				break;
			}
		}
	}
	free(root);
}

/*
 * A prune of the spaces LAKE and RUN: with BYLINE the houses' lines,
 * else the keeps, RUN_KEEP and LAKE_KEEP.
 */
static int
prune(struct sh_zfs *z, const char *lake, const char *run, int byline,
    int64_t run_keep, int64_t lake_keep, FILE *log, struct sh_err *e)
{
	struct prune p;

	(void) memset(&p, 0, sizeof (p));
	p.p_z = z;
	p.p_log = log;
	p.p_e = e;
	p.p_root[LAKE] = lake;
	p.p_root[RUN] = run;
	if (space_read(&p, lake, &p.p_sp[LAKE]) != 0 ||
	    space_read(&p, run, &p.p_sp[RUN]) != 0) {
		p.p_rc = -1;
	} else if (byline) {
		lines(&p);
	} else {
		houses(&p, run_keep, lake_keep);
		foundations(&p, RUN);
		foundations(&p, LAKE);
	}
	space_free(&p.p_sp[LAKE]);
	space_free(&p.p_sp[RUN]);
	return (p.p_rc);
}

int
sh_prune_line(struct sh_zfs *z, const char *lake, const char *run,
    FILE *log, struct sh_err *e)
{
	return (prune(z, lake, run, 1, 0, 0, log, e));
}

int
sh_prune(struct sh_zfs *z, const char *lake, const char *run,
    int64_t run_keep, int64_t lake_keep, FILE *log, struct sh_err *e)
{
	return (prune(z, lake, run, 0, run_keep, lake_keep, log, e));
}
