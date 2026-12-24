/*
 * The trim (trim.h): the line read from the run's copy of the active
 * version's foundation, and a dataset cut back to a mark, the house's
 * start on the run and the houses' lines on the lake alike.
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/err.h"
#include "core/mem.h"
#include "core/trim.h"
#include "core/zfs.h"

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
	n->n_v = NULL;
}

static char *
join(const char *a, const char *b, const char *c)
{
	size_t n = strlen(a) + strlen(b) + strlen(c) + 1;
	char *s = sh_calloc(1, n);

	(void) snprintf(s, n, "%s%s%s", a, b, c);
	return (s);
}

int
sh_line_read(struct sh_zfs *z, const char *active, struct sh_line *l,
    struct sh_err *e)
{
	struct names s = { NULL, 0 };
	char o[1024], *fs, *snap;
	uint64_t g;
	size_t i;
	int r;

	(void) memset(l, 0, sizeof (*l));
	if ((r = sh_zfs_origin(z, active, o, sizeof (o), e)) != 1)
		return (r);
	if (sh_zfs_snapinfo(z, o, &g, &l->sl_end, e) != 0)
		return (-1);
	fs = sh_strdup(o);
	*strchr(fs, '@') = '\0';
	r = sh_zfs_snapshots(z, fs, name_add, &s, e);
	l->sl_guid = sh_calloc(s.n_n + 1, sizeof (*l->sl_guid));
	l->sl_txg = sh_calloc(s.n_n + 1, sizeof (*l->sl_txg));
	for (i = 0; r == 0 && i < s.n_n; i++) {
		snap = join(fs, "@", s.n_v[i]);
		r = sh_zfs_snapinfo(z, snap, &l->sl_guid[i], &l->sl_txg[i],
		    e);
		free(snap);
	}
	l->sl_n = s.n_n;
	names_free(&s);
	free(fs);
	return (r == 0 ? 1 : -1);
}

void
sh_line_free(struct sh_line *l)
{
	free(l->sl_guid);
	free(l->sl_txg);
	(void) memset(l, 0, sizeof (*l));
}

int
sh_line_later(struct sh_zfs *z, void *arg, const char *snap,
    struct sh_err *e)
{
	const struct sh_line *l = arg;
	char v[32], *end;
	uint64_t g;
	size_t i;
	int r;

	if ((r = sh_zfs_user(z, snap, "shtetl:on", v, sizeof (v), e)) != 0)
		return (r < 0 ? -1 : 0);
	g = strtoull(v, &end, 10);
	for (i = 0; *end == '\0' && i < l->sl_n; i++) {
		if (l->sl_guid[i] == g)
			return (l->sl_txg[i] > l->sl_end);
	}
	return (0);
}

/* A walk of a dataset's own properties: its shtetl:trim, into *ARG. */
static int
marker(void *arg, const char *prop, const char *value)
{
	char **m = arg;

	if (strcmp(prop, "shtetl:trim") == 0)
		*m = sh_strdup(value);
	return (0);
}

/*
 * DS trimmed as sh_trim says; or, where TO is not NULL, nothing done,
 * the snapshot the trim would go to named in TO, LEN bytes, as
 * sh_trim_to says.
 */
static int
trim(struct sh_zfs *z, const char *ds, sh_trim_later *later, void *arg,
    char *to_name, size_t len, struct sh_err *e)
{
	struct names s = { NULL, 0 };
	char *mk = NULL, *snap, v[32];
	uint64_t g, txg, want;
	size_t k, to = 0;
	int r, got = 0, past;

	if ((r = sh_zfs_props(z, ds, marker, &mk, e)) == 0)
		r = sh_zfs_snapshots(z, ds, name_add, &s, e);
	/* a trim cut short: the snapshot its marker names */
	want = mk != NULL ? strtoull(mk, NULL, 10) : 0;
	for (k = 0; r == 0 && mk != NULL && k < s.n_n; k++) {
		snap = join(ds, "@", s.n_v[k]);
		if ((r = sh_zfs_snapinfo(z, snap, &g, &txg, e)) == 0 &&
		    g == want) {
			got = 1;
			to = k;
		}
		free(snap);
	}
	/* else the newest before the first past the mark */
	for (k = 0; r == 0 && !got && k < s.n_n; k++) {
		snap = join(ds, "@", s.n_v[k]);
		if ((r = later(z, arg, snap, e)) == 0)
			to = k;
		free(snap);
	}
	/* the first past the mark, at K - 1, after one before it: marked */
	past = r == 1 && k > 1;
	if (r == 1)
		r = 0;
	if (to_name != NULL) {
		if (r == 0 && (got || past))
			(void) snprintf(to_name, len, "%s", s.n_v[to]);
		free(mk);
		names_free(&s);
		return (r == 0 ? got || past : -1);
	}
	if (past) {
		snap = join(ds, "@", s.n_v[to]);
		if ((r = sh_zfs_snapinfo(z, snap, &g, &txg, e)) == 0) {
			(void) snprintf(v, sizeof (v), "%" PRIu64, g);
			r = sh_zfs_set(z, ds, "shtetl:trim", v, e);
		}
		free(snap);
		got = r == 0;
		free(mk);
		mk = r == 0 ? sh_strdup(v) : NULL;
	}
	for (k = s.n_n; r == 0 && got && k > to + 1; k--) {
		snap = join(ds, "@", s.n_v[k - 1]);
		r = sh_zfs_destroy(z, snap, e);
		free(snap);
	}
	if (r == 0 && got)
		r = sh_zfs_rollback(z, ds, s.n_v[to], e);
	if (r == 0 && mk != NULL)
		r = sh_zfs_inherit(z, ds, "shtetl:trim", e);
	free(mk);
	names_free(&s);
	return (r);
}

int
sh_trim(struct sh_zfs *z, const char *ds, sh_trim_later *later, void *arg,
    struct sh_err *e)
{
	return (trim(z, ds, later, arg, NULL, 0, e));
}

int
sh_trim_to(struct sh_zfs *z, const char *ds, sh_trim_later *later,
    void *arg, char *to, size_t len, struct sh_err *e)
{
	return (trim(z, ds, later, arg, to, len, e));
}
