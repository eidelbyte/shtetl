/*
 * shtetl facts: the daemon's state as one JSON document, built as a
 * libucl object and emitted whole. With the parse, the one module that
 * knows the format.
 */

#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <ucl.h>

#include "core/crontab.h"
#include "core/facts.h"
#include "core/host.h"
#include "core/mem.h"
#include "core/recipe.h"
#include "core/roll.h"
#include "core/root.h"
#include "core/site.h"
#include "core/syntax.h"
#include "core/zfs.h"

/* The kinds, in the order their recipes are listed. */
static const enum sh_kind kinds[] = { SH_FOUNDATION, SH_CONTAINER,
	SH_SYSTEM };

/* S at KEY in O, where there is an S. */
static void
put(ucl_object_t *o, const char *key, const char *s)
{
	if (s != NULL)
		(void) ucl_object_insert_key(o, ucl_object_fromstring(s), key,
		    0, false);
}

/* X at KEY in O. */
static void
add(ucl_object_t *o, const char *key, ucl_object_t *x)
{
	(void) ucl_object_insert_key(o, x, key, 0, false);
}

/* N at KEY in O, where it is not 0. */
static void
num(ucl_object_t *o, const char *key, int64_t n)
{
	if (n != 0)
		add(o, key, ucl_object_fromint(n));
}

/* true at KEY in O, where Y. */
static void
yes(ucl_object_t *o, const char *key, int y)
{
	if (y)
		add(o, key, ucl_object_frombool(true));
}

/* The array A at KEY in O, where it holds something; else dropped. */
static void
list(ucl_object_t *o, const char *key, ucl_object_t *a)
{
	if (ucl_array_size(a) > 0)
		add(o, key, a);
	else
		ucl_object_unref(a);
}

/* Whether F is listed: as status, a first roll that failed has no version. */
static int
shown(const struct sh_foundation *f)
{
	return (f->f_state != SH_F_IDLE || f->f_newest != NULL);
}

/* A schedule of F's, WHEN, kept in the object ARG by F (crontab.h). */
static void
schedule(void *arg, const char *f, const char *when)
{
	ucl_object_t *s = arg, *a;

	if ((a = ucl_object_pop_key(s, f)) == NULL)
		a = ucl_object_typed_new(UCL_ARRAY);
	(void) ucl_array_append(a, ucl_object_fromstring(when));
	(void) ucl_object_insert_key(s, a, f, 0, true);
}

/*
 * F's, its newest version's creation read through Z, and its schedules
 * taken from SCHED; a creation ZFS refuses said to E: *RC 1.
 */
static ucl_object_t *
foundation(struct sh_zfs *z, const struct sh_foundation *f,
    ucl_object_t *sched, int *rc, struct sh_err *e)
{
	ucl_object_t *o = ucl_object_typed_new(UCL_OBJECT), *a;
	char snap[1024];
	int64_t made = 0;

	put(o, "name", f->f_name);
	put(o, "state", sh_fstates[f->f_state]);
	put(o, "version", f->f_newest);
	if (f->f_state == SH_F_ROLLING)
		put(o, "step", sh_roll_step(f->f_roll));
	if (f->f_state == SH_F_STALLED)
		put(o, "stall", f->f_stall);
	if (f->f_newest != NULL) {
		(void) snprintf(snap, sizeof (snap), "%s@%s", f->f_ds,
		    f->f_newest);
		if (sh_zfs_created(z, snap, &made, e) != 0)
			*rc = 1;
		num(o, "made", made);
	}
	if ((a = ucl_object_pop_key(sched, f->f_name)) != NULL)
		add(o, "schedule", a);
	return (o);
}

/*
 * H's versions, made, the active one's, and left (sh_house_kept), and
 * its saves (sh_house_saves), into O; a refusal said to E: -1.
 */
static int
kept(ucl_object_t *o, const struct sh_house *h, struct sh_err *e)
{
	ucl_object_t *a, *x;
	struct sh_hver *v;
	char **s;
	size_t i, n, left;

	if (sh_house_kept(h, &v, &n, &left, e) != 0)
		return (-1);
	a = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < n; i++) {
		if (h->h_active != NULL && strcmp(v[i].hv_name,
		    strrchr(h->h_active, '/') + 1) == 0)
			num(o, "made", v[i].hv_made);
		x = ucl_object_typed_new(UCL_OBJECT);
		put(x, "name", v[i].hv_name);
		num(x, "made", v[i].hv_made);
		num(x, "snapshots", (int64_t)v[i].hv_snaps);
		yes(x, "run", v[i].hv_run);
		yes(x, "lake", v[i].hv_lake);
		(void) ucl_array_append(a, x);
	}
	if (n > 0)
		add(o, "versions", a);
	else
		ucl_object_unref(a);
	num(o, "left", (int64_t)left);
	sh_hver_free(v, n);
	if (sh_house_saves(h, &s, &n, e) != 0)
		return (-1);
	a = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < n; i++) {
		(void) ucl_array_append(a, ucl_object_fromstring(s[i]));
		free(s[i]);
	}
	free(s);
	if (n > 0)
		add(o, "saves", a);
	else
		ucl_object_unref(a);
	return (0);
}

/* What H's jail sees (sh_house_sees), into O; refused, -1. */
static int
sees(ucl_object_t *o, struct sh_house *h, struct sh_err *e)
{
	ucl_object_t *a, *x;
	struct sh_seen *s;
	size_t i, n;

	if (sh_house_sees(h, &s, &n, e) != 0)
		return (-1);
	a = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < n; i++) {
		x = ucl_object_typed_new(UCL_OBJECT);
		put(x, "dataset", s[i].ss_ds);
		put(x, "house", s[i].ss_house);
		put(x, "data", s[i].ss_data);
		put(x, "at", s[i].ss_at);
		if (s[i].ss_in[0] != '\0')
			put(x, "in", s[i].ss_in);
		yes(x, "ro", s[i].ss_ro);
		(void) ucl_array_append(a, x);
	}
	if (n > 0)
		add(o, "sees", a);
	else
		ucl_object_unref(a);
	sh_seen_free(s, n);
	return (0);
}

/*
 * The layers of the recipe TARGET, nearest last, as shtetl show names
 * them, resolved from CONFIG and REPOS as it is now, into O; none where
 * it is refused, which a house's queue says, as status says it, and
 * page 2 shows (t-recipes).
 */
static void
layers(ucl_object_t *o, const char *target, const char *config,
    const char **repos)
{
	struct sh_rec r;
	ucl_object_t *a;
	struct sh_err q;
	char *buf = NULL;
	size_t i, len = 0;
	FILE *f;

	f = sh_memstream(&buf, &len);
	sh_err_init(&q, f, "");
	if (sh_rec_resolve(config, repos, target, NULL, &r, &q) == 0) {
		a = ucl_object_typed_new(UCL_ARRAY);
		for (i = 0; i < r.rc_nlayers; i++)
			(void) ucl_array_append(a,
			    ucl_object_fromstring(r.rc_layers[i].rl_dir));
		add(o, "layers", a);
	}
	sh_rec_free(&r);
	(void) fclose(f);
	free(buf);
}

/*
 * H's, with its queue, and its recipe's layers as they are now in
 * CONFIG with REPOS, where they are not NULL. A failed house, left out
 * at the start, is known by what status says of it; of any other, every
 * fact read where it lives, a refusal said to E as "house H: why": *RC
 * 1.
 */
static ucl_object_t *
house(struct sh_house *h, const char *config, const char **repos,
    int *rc, struct sh_err *e)
{
	ucl_object_t *o = ucl_object_typed_new(UCL_OBJECT), *q;
	char pfx[300], fd[256], v[256], root[1024], target[300];
	struct sh_err he;
	const char *step;
	char **qv;
	size_t i, n;
	int on, b = 0, k, s;

	put(o, "name", h->h_name);
	put(o, "kind", sh_kind_name(h->h_kind));
	put(o, "state", sh_house_state(h, &step));
	if (h->h_active != NULL)
		put(o, "version", strrchr(h->h_active, '/') + 1);
	put(o, "step", step);
	put(o, "stall", h->h_stall);
	if (h->h_state == SH_H_HELD)
		put(o, "by", h->h_hold->h_name);
	if (sh_house_queue(h, &qv, &n, e) != 0)
		*rc = 1;
	q = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < n; i++) {
		(void) ucl_array_append(q, ucl_object_fromstring(qv[i]));
		free(qv[i]);
	}
	free(qv);
	if (n > 0)
		add(o, "queued", q);
	else
		ucl_object_unref(q);
	if (h->h_state == SH_H_FAILED)
		return (o);
	(void) snprintf(pfx, sizeof (pfx), "%shouse %s: ", e->se_prefix,
	    h->h_name);
	sh_err_init(&he, e->se_out, pfx);
	yes(o, "frozen", sh_house_frozen(h));
	if ((on = sh_house_on(h, fd, sizeof (fd), v, sizeof (v), &he)) == 1) {
		put(o, "foundation", fd);
		put(o, "on", v);
	}
	if (h->h_kind == SH_SYSTEM &&
	    (b = sh_house_booted(h, root, sizeof (root), &he)) == 1)
		put(o, "booted", strrchr(root, '/') + 1);
	yes(o, "jail", sh_host_jail(h->h_name));
	k = kept(o, h, &he);
	s = sees(o, h, &he);
	if (on < 0 || b < 0 || k != 0 || s != 0)
		*rc = 1;
	(void) snprintf(target, sizeof (target), "%ss/%s",
	    sh_kind_name(h->h_kind), h->h_name);
	if (repos != NULL)
		layers(o, target, config, repos);
	return (o);
}

/*
 * The recipe repositories SITE's remotes.recipes names, in its order,
 * into TOP: each its name, its remote, and cloned where it is in
 * zconfig CONFIG, as a foundation's build judges it (sh_src_recipes).
 */
static void
repositories(ucl_object_t *top, const struct sh_site *site,
    const char *config)
{
	const struct sh_node *r;
	const struct sh_pair *pr;
	ucl_object_t *a = ucl_object_typed_new(UCL_ARRAY), *x;
	size_t i;

	r = sh_obj_get(sh_obj_get(site->ss_merged, "remotes"), "recipes");
	for (i = 0; r != NULL && i < r->sn_obj.ob_n; i++) {
		pr = &r->sn_obj.ob_v[i];
		x = ucl_object_typed_new(UCL_OBJECT);
		put(x, "name", pr->pr_key);
		put(x, "remote", pr->pr_val->sn_str);
		yes(x, "cloned", sh_root_kind(config, pr->pr_key) != 0);
		(void) ucl_array_append(a, x);
	}
	list(top, "repositories", a);
}

/* A name a recipe can have. */
static int
recipe(const struct dirent *d)
{
	return (sh_syn_name(d->d_name) == NULL);
}

/*
 * The recipes of KIND in PLACE, a recipe repository of zconfig CONFIG
 * or "" for its top, appended to A by name: each a directory N of the
 * kind's directory there with a recipe file, with its name N, its kind,
 * the recipe as shtetl show takes it, the repository it is in, made
 * where a foundation of F or a house of H made from it is listed, and
 * its layers, resolved with REPOS (t-graph). A kind with no directory
 * there has none; a directory refused is said to E: *RC 1.
 */
static void
listed(ucl_object_t *a, const char *config, const char **repos,
    const char *place, enum sh_kind kind, struct sh_foundation *const *f,
    size_t nf, struct sh_house *const *h, size_t nh, int *rc,
    struct sh_err *e)
{
	struct dirent **names;
	ucl_object_t *x;
	char rel[600], target[300], file[300], *dir, *name;
	size_t k;
	int i, n, m;

	(void) snprintf(rel, sizeof (rel), "%s%s%ss", place,
	    place[0] != '\0' ? "/" : "", sh_kind_name(kind));
	dir = sh_root_path(config, rel);
	if ((n = scandir(dir, &names, recipe, alphasort)) < 0 &&
	    errno != ENOENT) {
		sh_errf(e, "%s: %s", rel, strerror(errno));
		*rc = 1;
	}
	for (i = 0; i < n; i++) {
		name = names[i]->d_name;
		(void) snprintf(file, sizeof (file), "%s/recipe", name);
		if (sh_root_kind(dir, file) == 'f') {
			for (m = 0, k = 0; kind == SH_FOUNDATION && k < nf; k++)
				m |= shown(f[k]) && strcmp(f[k]->f_name,
				    name) == 0;
			for (k = 0; kind != SH_FOUNDATION && k < nh; k++)
				m |= h[k]->h_kind == kind &&
				    strcmp(h[k]->h_name, name) == 0;
			(void) snprintf(target, sizeof (target), "%ss/%s",
			    sh_kind_name(kind), name);
			x = ucl_object_typed_new(UCL_OBJECT);
			put(x, "name", name);
			put(x, "kind", sh_kind_name(kind));
			put(x, "recipe", target);
			if (place[0] != '\0')
				put(x, "in", place);
			yes(x, "made", m);
			layers(x, target, config, repos);
			(void) ucl_array_append(a, x);
		}
		free(names[i]);
	}
	if (n >= 0)
		free(names);
	free(dir);
}

/*
 * Every recipe of zconfig CONFIG, into TOP: by kind, and in each kind
 * those at its top first, then each of the repositories REPOS', in
 * their order (listed).
 */
static void
recipes(ucl_object_t *top, const char *config, const char **repos,
    struct sh_foundation *const *f, size_t nf, struct sh_house *const *h,
    size_t nh, int *rc, struct sh_err *e)
{
	ucl_object_t *a = ucl_object_typed_new(UCL_ARRAY);
	size_t k, i;

	for (k = 0; k < sizeof (kinds) / sizeof (kinds[0]); k++) {
		listed(a, config, repos, "", kinds[k], f, nf, h, nh, rc, e);
		for (i = 0; repos[i] != NULL; i++)
			listed(a, config, repos, repos[i], kinds[k], f, nf, h,
			    nh, rc, e);
	}
	list(top, "recipes", a);
}

/* The vdevs of a pool being read, its last one's disks. */
struct vdevs {
	ucl_object_t	*vd_list;
	ucl_object_t	*vd_disks;
	int		vd_top;
};

/* A disk of a pool's top-level vdev TOP, into the vdevs ARG. */
static int
disk(void *arg, int top, const char *type, const char *path)
{
	struct vdevs *d = arg;
	ucl_object_t *v;

	if (d->vd_disks == NULL || top != d->vd_top) {
		v = ucl_object_typed_new(UCL_OBJECT);
		put(v, "type", type);
		d->vd_disks = ucl_object_typed_new(UCL_ARRAY);
		add(v, "disks", d->vd_disks);
		(void) ucl_array_append(d->vd_list, v);
		d->vd_top = top;
	}
	(void) ucl_array_append(d->vd_disks, ucl_object_fromstring(path));
	return (0);
}

/*
 * The pools the spaces of SP are on, each once, into TOP, in the order
 * of the first space on each; one that cannot be read said, *RC 1.
 */
static void
pools(ucl_object_t *top, struct sh_zfs *z, const struct sh_spaces *sp,
    int *rc, struct sh_err *e)
{
	ucl_object_t *a = ucl_object_typed_new(UCL_ARRAY), *o, *on[SH_SP_N];
	char seen[SH_SP_N][256];
	struct sh_zpool p;
	struct vdevs d;
	size_t i, k, n = 0;

	for (i = 0; i < SH_SP_N; i++) {
		if (sp->ss_root[i] == NULL)
			continue;
		d.vd_list = ucl_object_typed_new(UCL_ARRAY);
		d.vd_disks = NULL;
		if (sh_zpool_of(z, sp->ss_root[i], &p, disk, &d, e) != 0) {
			ucl_object_unref(d.vd_list);
			*rc = 1;
			continue;
		}
		for (k = 0; k < n && strcmp(seen[k], p.zp_name) != 0; k++)
			;
		if (k == n) {
			(void) snprintf(seen[n], sizeof (seen[n]), "%s",
			    p.zp_name);
			o = ucl_object_typed_new(UCL_OBJECT);
			put(o, "name", p.zp_name);
			put(o, "health", p.zp_health);
			add(o, "size", ucl_object_fromint((int64_t)p.zp_size));
			add(o, "allocated",
			    ucl_object_fromint((int64_t)p.zp_alloc));
			add(o, "free", ucl_object_fromint((int64_t)p.zp_free));
			on[n] = ucl_object_typed_new(UCL_ARRAY);
			add(o, "spaces", on[n++]);
			list(o, "vdevs", d.vd_list);
			(void) ucl_array_append(a, o);
		} else {
			ucl_object_unref(d.vd_list);
		}
		(void) ucl_array_append(on[k], ucl_object_fromstring(
		    sh_space_name((enum sh_space)i)));
	}
	list(top, "pools", a);
}

/* A walk of a space's datasets. */
struct walk {
	struct sh_zfs	*wk_z;
	ucl_object_t	*wk_list;
	const char	*wk_space;
	struct sh_err	*wk_err;
};

/* DS, a dataset of the walk ARG, and every filesystem below it. */
static int
dataset(void *arg, const char *ds)
{
	struct walk *w = arg;
	struct sh_zsize s;
	ucl_object_t *x;
	char h[256];
	int r;

	if (sh_zfs_sizes(w->wk_z, ds, &s, w->wk_err) != 0 ||
	    (r = sh_zfs_user(w->wk_z, ds, "shtetl:house", h, sizeof (h),
	    w->wk_err)) == -1)
		return (-1);
	x = ucl_object_typed_new(UCL_OBJECT);
	put(x, "name", ds);
	put(x, "space", w->wk_space);
	add(x, "used", ucl_object_fromint((int64_t)s.zs_used));
	add(x, "available", ucl_object_fromint((int64_t)s.zs_avail));
	add(x, "referenced", ucl_object_fromint((int64_t)s.zs_refer));
	if (r == 0)
		put(x, "house", h);
	(void) ucl_array_append(w->wk_list, x);
	return (sh_zfs_children(w->wk_z, ds, dataset, w, w->wk_err));
}

static ucl_object_t *
beam(const struct sh_beam *b)
{
	ucl_object_t *o = ucl_object_typed_new(UCL_OBJECT), *w;
	struct sh_bstate s;
	size_t i;

	sh_beam_state(b, &s);
	if (s.bs_busy) {
		put(o, "state", "converging");
		put(o, "step", s.bs_step);
		add(o, "left", ucl_object_fromint((int64_t)s.bs_left));
	} else if (s.bs_nwhy == 0) {
		put(o, "state", "converged");
	} else {
		put(o, "state", "retrying");
		w = ucl_object_typed_new(UCL_ARRAY);
		for (i = 0; i < s.bs_nwhy; i++)
			(void) ucl_array_append(w,
			    ucl_object_fromstring(s.bs_why[i]));
		add(o, "failing", w);
		add(o, "at", ucl_object_fromint((int64_t)s.bs_due));
	}
	return (o);
}

int
sh_facts(struct sh_zfs *z, const struct sh_spaces *sp,
    struct sh_foundation *const *f, size_t nf, struct sh_house *const *h,
    size_t nh, const struct sh_beam *b, const char *config,
    const char *crontab, int outer, FILE *out, struct sh_err *e)
{
	ucl_object_t *top = ucl_object_typed_new(UCL_OBJECT), *o, *sched;
	const char **repos = NULL;
	struct sh_site site;
	struct walk w;
	unsigned char *doc;
	char pfx[300];
	struct sh_err q;
	size_t i;
	int rc = 0;

	o = ucl_object_typed_new(UCL_OBJECT);
	for (i = 0; i < SH_SP_N; i++)
		put(o, sh_space_name((enum sh_space)i), sp->ss_root[i]);
	add(top, "spaces", o);
	yes(top, "outer", outer);
	/* the schedules, where there is a foundation to roll */
	sched = ucl_object_typed_new(UCL_OBJECT);
	if (nf > 0 && sh_crontab_read(crontab, schedule, sched, e) != 0)
		rc = 1;
	o = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < nf; i++) {
		if (shown(f[i]))
			(void) ucl_array_append(o, foundation(z, f[i], sched,
			    &rc, e));
	}
	add(top, "foundations", o);
	ucl_object_unref(sched);
	/* the repositories, for the layers and page 2's recipes */
	(void) snprintf(pfx, sizeof (pfx), "%srecipes: ", e->se_prefix);
	sh_err_init(&q, e->se_out, pfx);
	if (config != NULL && sh_site_load(config, &site, &q) == 0)
		repos = sh_site_repos(&site);
	else if (config != NULL)
		rc = 1;
	o = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < nh; i++)
		(void) ucl_array_append(o, house(h[i], config, repos, &rc, e));
	add(top, "houses", o);
	pools(top, z, sp, &rc, e);
	w.wk_z = z;
	w.wk_list = ucl_object_typed_new(UCL_ARRAY);
	w.wk_err = e;
	for (i = 0; i < SH_SP_N; i++) {
		w.wk_space = sh_space_name((enum sh_space)i);
		if (sp->ss_root[i] != NULL &&
		    dataset(&w, sp->ss_root[i]) != 0)
			rc = 1;
	}
	list(top, "datasets", w.wk_list);
	if (repos != NULL) {
		repositories(top, &site, config);
		recipes(top, config, repos, f, nf, h, nh, &rc, e);
		free(repos);
		sh_site_free(&site);
	}
	if (b != NULL)
		add(top, "beam", beam(b));
	if ((doc = ucl_object_emit(top, UCL_EMIT_JSON)) == NULL)
		sh_nomem();
	(void) fprintf(out, "%s\n", doc);
	free(doc);
	ucl_object_unref(top);
	return (rc);
}
