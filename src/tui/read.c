/*
 * The facts read: shtetl facts' document parsed by libucl and copied
 * into the TUI's own structures, so that nothing past this file knows
 * the format. Every field is a string, "" where the document has none,
 * so that a daemon older than the TUI leaves a blank, not a NULL.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ucl.h>

#include "core/mem.h"
#include "tui/tui.h"

/* O's string at KEY, copied, or "". */
static char *
str(const ucl_object_t *o, const char *key)
{
	const char *s = ucl_object_tostring(ucl_object_lookup(o, key));

	return (sh_strdup(s != NULL ? s : ""));
}

/* O's number at KEY, or 0. */
static int64_t
num(const ucl_object_t *o, const char *key)
{
	int64_t n = 0;

	(void) ucl_object_toint_safe(ucl_object_lookup(o, key), &n);
	return (n);
}

/* O's flag at KEY: 1 where it is true. */
static int
flag(const ucl_object_t *o, const char *key)
{
	bool b = false;

	(void) ucl_object_toboolean_safe(ucl_object_lookup(o, key), &b);
	return (b);
}

/* O's array at KEY, its length in *NP: 0 where there is none. */
static const ucl_object_t *
array(const ucl_object_t *o, const char *key, size_t *np)
{
	const ucl_object_t *a = ucl_object_lookup(o, key);

	*np = a != NULL && ucl_object_type(a) == UCL_ARRAY ? a->len : 0;
	return (a);
}

/* O's array of strings at KEY, copied, its length in *NP. */
static char **
strs(const ucl_object_t *o, const char *key, size_t *np)
{
	const ucl_object_t *a = array(o, key, np);
	const char *s;
	char **v;
	size_t i;

	v = sh_calloc(*np + 1, sizeof (*v));
	for (i = 0; i < *np; i++) {
		s = ucl_object_tostring(ucl_array_find_index(a,
		    (unsigned int)i));
		v[i] = sh_strdup(s != NULL ? s : "");
	}
	return (v);
}

static void
strs_free(char **v, size_t n)
{
	while (n > 0)
		free(v[--n]);
	free(v);
}

/* The pools of TOP, into F. */
static void
pools(const ucl_object_t *top, struct tv_facts *f)
{
	const ucl_object_t *a, *o, *vs, *x;
	struct tv_pool *p;
	size_t i, k;

	a = array(top, "pools", &f->t_npool);
	f->t_pool = sh_calloc(f->t_npool + 1, sizeof (*f->t_pool));
	for (i = 0; i < f->t_npool; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		p = &f->t_pool[i];
		p->pl_name = str(o, "name");
		p->pl_health = str(o, "health");
		p->pl_size = num(o, "size");
		p->pl_alloc = num(o, "allocated");
		p->pl_spaces = strs(o, "spaces", &p->pl_nspaces);
		vs = array(o, "vdevs", &p->pl_nvdev);
		p->pl_vdev = sh_calloc(p->pl_nvdev + 1, sizeof (*p->pl_vdev));
		for (k = 0; k < p->pl_nvdev; k++) {
			x = ucl_array_find_index(vs, (unsigned int)k);
			p->pl_vdev[k].vd_type = str(x, "type");
			p->pl_vdev[k].vd_disks = strs(x, "disks",
			    &p->pl_vdev[k].vd_ndisks);
		}
	}
}

/* The spaces and the datasets of TOP, into F. */
static void
spaces(const ucl_object_t *top, struct tv_facts *f)
{
	const ucl_object_t *o = ucl_object_lookup(top, "spaces"), *x, *a;
	ucl_object_iter_t it = NULL;
	struct tv_dataset *d;
	const char *s;
	size_t i, n = 0;

	if (ucl_object_type(o) != UCL_OBJECT)
		o = NULL;
	while (ucl_object_iterate(o, &it, true) != NULL)
		n++;
	f->t_space = sh_calloc(n + 1, sizeof (*f->t_space));
	for (it = NULL; (x = ucl_object_iterate(o, &it, true)) != NULL;
	    f->t_nspace++) {
		s = ucl_object_tostring(x);
		f->t_space[f->t_nspace].sp_name = sh_strdup(ucl_object_key(x));
		f->t_space[f->t_nspace].sp_root = sh_strdup(s != NULL ? s : "");
	}
	a = array(top, "datasets", &f->t_ndataset);
	f->t_dataset = sh_calloc(f->t_ndataset + 1, sizeof (*f->t_dataset));
	for (i = 0; i < f->t_ndataset; i++) {
		x = ucl_array_find_index(a, (unsigned int)i);
		d = &f->t_dataset[i];
		d->ds_name = str(x, "name");
		d->ds_space = str(x, "space");
		d->ds_house = str(x, "house");
		d->ds_used = num(x, "used");
		d->ds_avail = num(x, "available");
		d->ds_refer = num(x, "referenced");
	}
}

/* H's versions and what its jail sees, from O. */
static void
kept(const ucl_object_t *o, struct tv_house *h)
{
	const ucl_object_t *a, *x;
	size_t i;

	a = array(o, "versions", &h->h_nver);
	h->h_ver = sh_calloc(h->h_nver + 1, sizeof (*h->h_ver));
	for (i = 0; i < h->h_nver; i++) {
		x = ucl_array_find_index(a, (unsigned int)i);
		h->h_ver[i].vr_name = str(x, "name");
		h->h_ver[i].vr_made = num(x, "made");
		h->h_ver[i].vr_snaps = num(x, "snapshots");
		h->h_ver[i].vr_run = flag(x, "run");
		h->h_ver[i].vr_lake = flag(x, "lake");
	}
	a = array(o, "sees", &h->h_nsees);
	h->h_sees = sh_calloc(h->h_nsees + 1, sizeof (*h->h_sees));
	for (i = 0; i < h->h_nsees; i++) {
		x = ucl_array_find_index(a, (unsigned int)i);
		h->h_sees[i].se_ds = str(x, "dataset");
		h->h_sees[i].se_house = str(x, "house");
		h->h_sees[i].se_data = str(x, "data");
		h->h_sees[i].se_at = str(x, "at");
		h->h_sees[i].se_in = str(x, "in");
		h->h_sees[i].se_ro = flag(x, "ro");
	}
}

int
tv_read(const char *doc, struct tv_facts *f, char *err, size_t errlen)
{
	const ucl_object_t *a, *o;
	struct ucl_parser *p;
	const char *b;
	ucl_object_t *top = NULL;
	size_t i, n;
	int rc = -1;

	(void) memset(f, 0, sizeof (*f));
	if ((p = ucl_parser_new(0)) == NULL)
		sh_nomem();
	if (!ucl_parser_add_string(p, doc, strlen(doc))) {
		(void) snprintf(err, errlen, "facts: %s",
		    ucl_parser_get_error(p));
		goto out;
	}
	top = ucl_parser_get_object(p);
	if (ucl_object_type(top) != UCL_OBJECT) {
		(void) snprintf(err, errlen, "facts: not a document");
		goto out;
	}
	a = array(top, "foundations", &n);
	f->t_found = sh_calloc(n + 1, sizeof (*f->t_found));
	for (i = 0; i < n; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		f->t_found[i].f_name = str(o, "name");
		f->t_found[i].f_state = str(o, "state");
		f->t_found[i].f_step = str(o, "step");
		f->t_found[i].f_version = str(o, "version");
		f->t_found[i].f_stall = str(o, "stall");
		f->t_found[i].f_made = num(o, "made");
		f->t_found[i].f_sched = strs(o, "schedule",
		    &f->t_found[i].f_nsched);
	}
	f->t_nfound = n;
	a = array(top, "houses", &n);
	f->t_house = sh_calloc(n + 1, sizeof (*f->t_house));
	for (i = 0; i < n; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		f->t_house[i].h_name = str(o, "name");
		f->t_house[i].h_kind = str(o, "kind");
		f->t_house[i].h_state = str(o, "state");
		f->t_house[i].h_step = str(o, "step");
		f->t_house[i].h_stall = str(o, "stall");
		f->t_house[i].h_by = str(o, "by");
		f->t_house[i].h_version = str(o, "version");
		f->t_house[i].h_foundation = str(o, "foundation");
		f->t_house[i].h_on = str(o, "on");
		f->t_house[i].h_booted = str(o, "booted");
		f->t_house[i].h_queued = strs(o, "queued",
		    &f->t_house[i].h_nqueued);
		f->t_house[i].h_frozen = flag(o, "frozen");
		f->t_house[i].h_jail = flag(o, "jail");
		f->t_house[i].h_made = num(o, "made");
		f->t_house[i].h_left = num(o, "left");
		f->t_house[i].h_saves = strs(o, "saves",
		    &f->t_house[i].h_nsaves);
		f->t_house[i].h_layers = strs(o, "layers",
		    &f->t_house[i].h_nlayers);
		kept(o, &f->t_house[i]);
	}
	f->t_nhouse = n;
	a = array(top, "repositories", &n);
	f->t_repo = sh_calloc(n + 1, sizeof (*f->t_repo));
	for (i = 0; i < n; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		f->t_repo[i].rp_name = str(o, "name");
		f->t_repo[i].rp_remote = str(o, "remote");
		f->t_repo[i].rp_cloned = flag(o, "cloned");
	}
	f->t_nrepo = n;
	a = array(top, "recipes", &n);
	f->t_recipe = sh_calloc(n + 1, sizeof (*f->t_recipe));
	for (i = 0; i < n; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		f->t_recipe[i].rc_name = str(o, "name");
		f->t_recipe[i].rc_kind = str(o, "kind");
		f->t_recipe[i].rc_recipe = str(o, "recipe");
		f->t_recipe[i].rc_in = str(o, "in");
		f->t_recipe[i].rc_layers = strs(o, "layers",
		    &f->t_recipe[i].rc_nlayers);
	}
	f->t_nrecipe = n;
	pools(top, f);
	spaces(top, f);
	f->t_outer = flag(top, "outer");
	b = ucl_object_tostring(ucl_object_lookup_path(top, "beam.state"));
	(void) snprintf(f->t_beam, sizeof (f->t_beam), "%s",
	    b != NULL ? b : "");
	rc = 0;
out:
	if (top != NULL)
		ucl_object_unref(top);
	ucl_parser_free(p);
	return (rc);
}

void
tv_facts_free(struct tv_facts *f)
{
	struct tv_house *h;
	size_t i, k;

	for (i = 0; i < f->t_nfound; i++) {
		free(f->t_found[i].f_name);
		free(f->t_found[i].f_state);
		free(f->t_found[i].f_step);
		free(f->t_found[i].f_version);
		free(f->t_found[i].f_stall);
		strs_free(f->t_found[i].f_sched, f->t_found[i].f_nsched);
	}
	for (i = 0; i < f->t_nhouse; i++) {
		h = &f->t_house[i];
		free(h->h_name);
		free(h->h_kind);
		free(h->h_state);
		free(h->h_step);
		free(h->h_stall);
		free(h->h_by);
		free(h->h_version);
		free(h->h_foundation);
		free(h->h_on);
		free(h->h_booted);
		strs_free(h->h_queued, h->h_nqueued);
		strs_free(h->h_layers, h->h_nlayers);
		strs_free(h->h_saves, h->h_nsaves);
		for (k = 0; k < h->h_nver; k++)
			free(h->h_ver[k].vr_name);
		free(h->h_ver);
		for (k = 0; k < h->h_nsees; k++) {
			free(h->h_sees[k].se_ds);
			free(h->h_sees[k].se_house);
			free(h->h_sees[k].se_data);
			free(h->h_sees[k].se_at);
			free(h->h_sees[k].se_in);
		}
		free(h->h_sees);
	}
	for (i = 0; i < f->t_nrepo; i++) {
		free(f->t_repo[i].rp_name);
		free(f->t_repo[i].rp_remote);
	}
	for (i = 0; i < f->t_nrecipe; i++) {
		free(f->t_recipe[i].rc_name);
		free(f->t_recipe[i].rc_kind);
		free(f->t_recipe[i].rc_recipe);
		free(f->t_recipe[i].rc_in);
		strs_free(f->t_recipe[i].rc_layers, f->t_recipe[i].rc_nlayers);
	}
	for (i = 0; i < f->t_nspace; i++) {
		free(f->t_space[i].sp_name);
		free(f->t_space[i].sp_root);
	}
	for (i = 0; i < f->t_npool; i++) {
		free(f->t_pool[i].pl_name);
		free(f->t_pool[i].pl_health);
		strs_free(f->t_pool[i].pl_spaces, f->t_pool[i].pl_nspaces);
		for (k = 0; k < f->t_pool[i].pl_nvdev; k++) {
			free(f->t_pool[i].pl_vdev[k].vd_type);
			strs_free(f->t_pool[i].pl_vdev[k].vd_disks,
			    f->t_pool[i].pl_vdev[k].vd_ndisks);
		}
		free(f->t_pool[i].pl_vdev);
	}
	for (i = 0; i < f->t_ndataset; i++) {
		free(f->t_dataset[i].ds_name);
		free(f->t_dataset[i].ds_space);
		free(f->t_dataset[i].ds_house);
	}
	free(f->t_found);
	free(f->t_house);
	free(f->t_repo);
	free(f->t_recipe);
	free(f->t_space);
	free(f->t_pool);
	free(f->t_dataset);
	(void) memset(f, 0, sizeof (*f));
}
