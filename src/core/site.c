/*
 * shtetl.conf: its schema, the built-in settings, and the merge.
 */

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "core/err.h"
#include "core/mem.h"
#include "core/parse.h"
#include "core/root.h"
#include "core/schema.h"
#include "core/show.h"
#include "core/site.h"
#include "core/syntax.h"
#include "core/tree.h"

const char sh_site_builtin[] = "(built-in)";
const char sh_site_conf[] = "shtetl.conf";

/*
 * The built-in settings: the dataset properties (mountpoint and
 * canmount are shtetl's own and no setting's), a roll replaying every
 * save, and the counts of plan 8.2: the active version and the one
 * before it on zrun, five on zlake (PROPOSAL); and an hour in outer
 * space where shtetl cannot start there (Q-O1, PROPOSAL).
 */
static const char site_builtin_text[] =
	"properties {\n"
	"    default {\n"
	"        atime = \"off\";\n"
	"        compression = \"zstd\";\n"
	"        aclmode = \"passthrough\";\n"
	"    }\n"
	"}\n"
	"build {\n"
	"    make_jobs = 0;\n"
	"}\n"
	"roll {\n"
	"    depth = 0;\n"
	"}\n"
	"run {\n"
	"    keep = 2;\n"
	"}\n"
	"lake {\n"
	"    keep = 5;\n"
	"}\n"
	"remotes {\n"
	"    src = \"https://git.freebsd.org/src.git\";\n"
	"}\n"
	"outer {\n"
	"    wait = 3600;\n"
	"}\n";

enum sv {
	SV_SECTION,	/* an object of the keys in sk_sub */
	SV_PROPS,	/* ZFS properties */
	SV_COUNT,	/* an integer, 0 or more */
	SV_KEEP,	/* an integer, 1 or more: the active one counts */
	SV_DEPTH,	/* 0, a count, or a quoted interval */
	SV_REMOTE,	/* a URL, or a host and a path */
	SV_REPOS,	/* name = remote, each a directory of zconfig */
	SV_PROGRAM,	/* an absolute path, or a path in zconfig */
	SV_WAIT		/* an integer, -1 or more: seconds, or for ever */
};

struct skey {
	const char		*sk_name;
	enum sv			sk_type;
	const struct skey	*sk_sub;
};

#define	SK_END	{ NULL, SV_SECTION, NULL }

static const struct skey sk_properties[] = {
	{ "default", SV_PROPS, NULL },
	{ "lake", SV_PROPS, NULL },
	{ "run", SV_PROPS, NULL },
	{ "config", SV_PROPS, NULL },
	{ "build", SV_PROPS, NULL },
	SK_END
};
static const struct skey sk_build[] = {
	{ "make_jobs", SV_COUNT, NULL },
	SK_END
};
static const struct skey sk_roll[] = {
	{ "depth", SV_DEPTH, NULL },
	SK_END
};
static const struct skey sk_keep[] = {
	{ "keep", SV_KEEP, NULL },
	SK_END
};
static const struct skey sk_remotes[] = {
	{ "src", SV_REMOTE, NULL },
	{ "recipes", SV_REPOS, NULL },
	SK_END
};
static const struct skey sk_notify[] = {
	{ "program", SV_PROGRAM, NULL },
	SK_END
};
static const struct skey sk_outer[] = {
	{ "wait", SV_WAIT, NULL },
	SK_END
};
static const struct skey sk_top[] = {
	{ "properties", SV_SECTION, sk_properties },
	{ "build", SV_SECTION, sk_build },
	{ "roll", SV_SECTION, sk_roll },
	{ "run", SV_SECTION, sk_keep },
	{ "lake", SV_SECTION, sk_keep },
	{ "remotes", SV_SECTION, sk_remotes },
	{ "notify", SV_SECTION, sk_notify },
	{ "outer", SV_SECTION, sk_outer },
	SK_END
};

int
sh_site_section(const char *key)
{
	const struct skey *k;

	for (k = sk_top; k->sk_name != NULL; k++) {
		if (strcmp(k->sk_name, key) == 0)
			return (1);
	}
	return (0);
}

struct ck {
	const char	*ck_file;
	struct sh_err	*ck_err;
	struct sh_path	ck_path;
};

static void
ck_type(struct ck *x, const char *what)
{
	sh_err_at(x->ck_err, x->ck_file, &x->ck_path, "must be %s", what);
}

static void
ck_value(struct ck *x, const struct skey *k, const struct sh_node *v);

/*
 * Whether NAME is a directory of zconfig's own recipes, a kind's
 * (foundations, containers, systems): no repository's name.
 */
static int
kind_dir(const char *name)
{
	static const enum sh_kind kinds[] = { SH_FOUNDATION, SH_CONTAINER,
		SH_SYSTEM };
	char dir[32];
	size_t i;

	for (i = 0; i < sizeof (kinds) / sizeof (kinds[0]); i++) {
		(void) snprintf(dir, sizeof (dir), "%ss",
		    sh_kind_name(kinds[i]));
		if (strcmp(dir, name) == 0)
			return (1);
	}
	return (0);
}

/* A remote: a URL, or a host and a path, as a patch's location is. */
static void
ck_remote(struct ck *x, const struct sh_node *v)
{
	enum sh_loc kind;
	const char *why;

	if (v->sn_type != SH_STR) {
		ck_type(x, "a string");
		return;
	}
	if ((why = sh_syn_location(v->sn_str, &kind)) == NULL &&
	    kind == SH_LOC_DIR)
		why = "a URL, or a host and a path";
	if (why != NULL)
		sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
		    "invalid remote: %s", why);
}

/* The keys of one section, against TABLE. */
static void
ck_section(struct ck *x, const struct skey *table, const struct sh_node *v)
{
	const struct skey *k;
	const struct sh_pair *pr;
	size_t i, was;

	if (v->sn_type != SH_OBJECT) {
		ck_type(x, "an object");
		return;
	}
	for (i = 0; i < v->sn_obj.ob_n; i++) {
		pr = &v->sn_obj.ob_v[i];
		/* the default recipe's keys: sh_schema_default's to check */
		if (table == sk_top && !sh_site_section(pr->pr_key))
			continue;
		was = sh_path_push(&x->ck_path, pr->pr_key);
		for (k = table; k->sk_name != NULL; k++) {
			if (strcmp(k->sk_name, pr->pr_key) == 0)
				break;
		}
		if (k->sk_name != NULL)
			ck_value(x, k, pr->pr_val);
		else
			sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
			    "invalid key");
		sh_path_pop(&x->ck_path, was);
	}
}

static void
ck_value(struct ck *x, const struct skey *k, const struct sh_node *v)
{
	const struct sh_pair *pr;
	const char *why;
	char what[32];
	size_t i, was;
	int lo;

	switch (k->sk_type) {
	case SV_SECTION:
		ck_section(x, k->sk_sub, v);
		return;
	case SV_PROPS:
		(void) sh_schema_props(v, x->ck_file, &x->ck_path, x->ck_err);
		return;
	case SV_COUNT:
	case SV_KEEP:
	case SV_DEPTH:
	case SV_WAIT:
		lo = k->sk_type == SV_KEEP ? 1 : k->sk_type == SV_WAIT ? -1 : 0;
		if (v->sn_type == SH_INT && v->sn_int < lo) {
			(void) snprintf(what, sizeof (what), "%d or more", lo);
			ck_type(x, what);
			return;
		}
		if (v->sn_type == SH_INT)
			return;
		if (k->sk_type != SV_DEPTH) {
			ck_type(x, "an integer");
			return;
		}
		if (v->sn_type == SH_STR) {
			if ((why = sh_syn_interval(v->sn_str)) != NULL)
				sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
				    "invalid interval: %s", why);
			return;
		}
		/* UCL reads an unquoted 30d as a number of seconds */
		ck_type(x, "an integer or a quoted interval");
		return;
	case SV_REMOTE:
		ck_remote(x, v);
		return;
	case SV_PROGRAM:
		if (v->sn_type != SH_STR) {
			ck_type(x, "a string");
			return;
		}
		if (v->sn_str[0] != '/' &&
		    (why = sh_syn_relpath(v->sn_str)) != NULL)
			sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
			    "invalid path: %s", why);
		return;
	case SV_REPOS:
		if (v->sn_type != SH_OBJECT) {
			ck_type(x, "an object");
			return;
		}
		for (i = 0; i < v->sn_obj.ob_n; i++) {
			pr = &v->sn_obj.ob_v[i];
			was = sh_path_push(&x->ck_path, pr->pr_key);
			if ((why = sh_syn_name(pr->pr_key)) == NULL &&
			    kind_dir(pr->pr_key))
				why = "reserved";
			if (why != NULL)
				sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
				    "invalid name: %s", why);
			else
				ck_remote(x, pr->pr_val);
			sh_path_pop(&x->ck_path, was);
		}
		return;
	}
}

/*
 * shtetl.conf whole: its sections of settings here, and the keys of
 * the default recipe it holds beside them by the recipe's schema.
 */
unsigned
sh_site_check(const struct sh_node *site, const char *file,
    struct sh_err *e)
{
	struct ck x;
	unsigned before;

	before = e->se_count;
	x.ck_file = file;
	x.ck_err = e;
	sh_path_init(&x.ck_path);
	ck_section(&x, sk_top, site);
	if (site->sn_type == SH_OBJECT)
		(void) sh_schema_default(site, file, 1, e);
	return (e->se_count - before);
}

/*
 * LAYER over DST, key by key: objects on both sides merge, anything
 * else is replaced. A key keeps its place and the layer that added
 * it; the values copied keep the layer they came from.
 */
static void
site_merge(struct sh_node *dst, const struct sh_node *layer, int top)
{
	const struct sh_pair *pr;
	struct sh_node *have;
	size_t i;

	for (i = 0; i < layer->sn_obj.ob_n; i++) {
		pr = &layer->sn_obj.ob_v[i];
		/* the settings only: the default recipe is the cascade's */
		if (top && !sh_site_section(pr->pr_key))
			continue;
		have = sh_obj_get(dst, pr->pr_key);
		if (have != NULL && have->sn_type == SH_OBJECT &&
		    pr->pr_val->sn_type == SH_OBJECT)
			site_merge(have, pr->pr_val, 0);
		else
			sh_obj_set(dst, pr->pr_key, sh_node_copy(pr->pr_val),
			    pr->pr_from);
	}
}

struct sh_node *
sh_site_builtins(struct sh_err *e)
{
	struct sh_node *built;

	built = sh_parse_buf(site_builtin_text, sizeof (site_builtin_text) - 1,
	    sh_site_builtin, e);
	if (built != NULL && sh_site_check(built, sh_site_builtin, e) != 0) {
		sh_node_free(built);
		return (NULL);
	}
	return (built);
}

static int64_t
keep(const struct sh_node *merged, const char *section)
{
	return (sh_obj_get(sh_obj_get(merged, section), "keep")->sn_int);
}

int64_t
sh_site_keep(const struct sh_site *s, const char *section)
{
	return (keep(s->ss_merged, section));
}

int64_t
sh_site_wait(const struct sh_site *s)
{
	return (sh_obj_get(sh_obj_get(s->ss_merged, "outer"), "wait")->sn_int);
}

void
sh_site_depth(const struct sh_site *s, int64_t now, int64_t *count,
    int64_t *since)
{
	const struct sh_node *d;
	struct tm tm;
	time_t t = (time_t)now;
	long n;

	d = sh_obj_get(sh_obj_get(s->ss_merged, "roll"), "depth");
	*count = 0;
	*since = 0;
	if (d->sn_type == SH_INT) {
		*count = d->sn_int;
		return;
	}
	/* checked at the load: a count above 0 and one unit letter */
	n = strtol(d->sn_str, NULL, 10);
	(void) localtime_r(&t, &tm);
	switch (d->sn_str[strlen(d->sn_str) - 1]) {
	case 'y':
		tm.tm_year -= (int)n;
		break;
	case 'm':
		tm.tm_mon -= (int)n;
		break;
	case 'w':
		tm.tm_mday -= 7 * (int)n;
		break;
	case 'd':
		tm.tm_mday -= (int)n;
		break;
	case 'H':
		tm.tm_hour -= (int)n;
		break;
	case 'M':
		tm.tm_min -= (int)n;
		break;
	default:
		tm.tm_sec -= (int)n;
		break;
	}
	tm.tm_isdst = -1;
	*since = (int64_t)mktime(&tm);
}

int
sh_site_load(const char *root, struct sh_site *s, struct sh_err *e)
{
	struct sh_node *built, *conf;
	struct sh_path p;
	int missing;

	s->ss_merged = NULL;
	s->ss_has_conf = 0;
	if ((built = sh_site_builtins(e)) == NULL)
		return (-1);
	conf = sh_root_parse(root, sh_site_conf, &missing, e);
	if (conf == NULL && !missing) {
		sh_node_free(built);
		return (-1);
	}
	if (conf != NULL && sh_site_check(conf, sh_site_conf, e) != 0) {
		sh_node_free(conf);
		sh_node_free(built);
		return (-1);
	}
	if (conf != NULL)
		site_merge(built, conf, 1);
	s->ss_has_conf = conf != NULL;
	sh_node_free(conf);
	/*
	 * zlake keeps deeper than zrun (ruled, plan 8.2): a house version
	 * the lake pruned while the run held it would be beamed back. The
	 * built-in keeps hold to it, so only shtetl.conf can break it.
	 */
	if (keep(built, "run") >= keep(built, "lake")) {
		sh_path_init(&p);
		(void) sh_path_push(&p, "run");
		(void) sh_path_push(&p, "keep");
		sh_err_at(e, sh_site_conf, &p, "must be less than lake.keep");
		sh_node_free(built);
		return (-1);
	}
	s->ss_merged = built;
	return (0);
}

int
sh_site_add(const char *root, const char *name, const char *remote,
    struct sh_err *e)
{
	const char *at[] = { "remotes", "recipes", name };
	struct sh_node *conf, *add, *o;
	char *path, *to;
	FILE *f;
	int missing, k, r = -1;

	conf = sh_root_parse(root, sh_site_conf, &missing, e);
	if (conf == NULL && !missing)
		return (-1);
	if (conf == NULL)
		conf = sh_node_new(SH_OBJECT, sh_site_conf);
	/* { remotes { recipes { NAME = REMOTE } } }, from REMOTE out */
	add = sh_node_str(remote, strlen(remote), sh_site_conf);
	for (k = 3; k > 0; k--) {
		o = sh_node_new(SH_OBJECT, sh_site_conf);
		sh_obj_set(o, at[k - 1], add, sh_site_conf);
		add = o;
	}
	path = sh_root_path(root, sh_site_conf);
	to = sh_root_path(root, "shtetl.conf.new");
	/* the file as it is, then with the repository */
	if (sh_site_check(conf, sh_site_conf, e) != 0)
		goto out;
	site_merge(conf, add, 0);
	if (sh_site_check(conf, sh_site_conf, e) != 0)
		goto out;
	if ((f = fopen(to, "w")) == NULL) {
		sh_errf(e, "shtetl.conf.new: %s", strerror(errno));
		goto out;
	}
	sh_show_conf(f, conf);
	if (fclose(f) != 0 || rename(to, path) != 0) {
		sh_errf(e, "%s: %s", sh_site_conf, strerror(errno));
		(void) unlink(to);
		goto out;
	}
	r = 0;
out:
	free(to);
	free(path);
	sh_node_free(add);
	sh_node_free(conf);
	return (r);
}

const char **
sh_site_repos(const struct sh_site *s)
{
	const struct sh_node *repos;
	const char **names;
	size_t i, n;

	repos = sh_obj_get(sh_obj_get(s->ss_merged, "remotes"), "recipes");
	n = repos != NULL ? repos->sn_obj.ob_n : 0;
	names = sh_calloc(n + 1, sizeof (*names));
	for (i = 0; i < n; i++)
		names[i] = repos->sn_obj.ob_v[i].pr_key;
	return (names);
}

const char *
sh_site_notify(const struct sh_site *s)
{
	const struct sh_node *p;

	p = sh_obj_get(sh_obj_get(s->ss_merged, "notify"), "program");
	return (p != NULL ? p->sn_str : NULL);
}

void
sh_site_free(struct sh_site *s)
{
	sh_node_free(s->ss_merged);
	s->ss_merged = NULL;
}
