/*
 * shtetl.conf: its schema, the built-in settings, and the merge.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "core/err.h"
#include "core/lines.h"
#include "core/mem.h"
#include "core/root.h"
#include "core/site.h"
#include "core/syntax.h"
#include "core/tree.h"

const char sh_site_conf[] = "shtetl.conf";

/*
 * The built-in settings: the dataset properties (mountpoint and
 * canmount are shtetl's own and no setting's), a roll replaying every
 * save, and the counts of plan 8.2: the active version and the one
 * before it on zrun, five on zlake (PROPOSAL); and an hour in outer
 * space where shtetl cannot start there (Q-O1, PROPOSAL).
 */
static const char builtin_text[] =
	"properties {\n"
	"    default {\n"
	"        atime: off\n"
	"        compression: zstd\n"
	"        aclmode: passthrough\n"
	"    }\n"
	"}\n"
	"build {\n"
	"    make_jobs: 0\n"
	"}\n"
	"roll {\n"
	"    depth: 0\n"
	"}\n"
	"run {\n"
	"    keep: 2\n"
	"}\n"
	"lake {\n"
	"    keep: 5\n"
	"}\n"
	"remotes {\n"
	"    src: https://git.freebsd.org/src.git\n"
	"}\n"
	"outer {\n"
	"    wait: 3600\n"
	"}\n";

static const char *
syn_least(const char *s, long least, const char *why)
{
	char *end;
	long n;

	errno = 0;
	n = strtol(s, &end, 10);
	return (end == s || *end != '\0' || errno != 0 || n < least ||
	    n > INT_MAX ? why : NULL);
}

static const char *
syn_count(const char *s)
{
	return (syn_least(s, 0, "must be a number, 0 or more"));
}

/* The active version counts, so one is the least kept. */
static const char *
syn_keep(const char *s)
{
	return (syn_least(s, 1, "must be a number, 1 or more"));
}

/* Seconds, or -1 for ever. */
static const char *
syn_wait(const char *s)
{
	return (syn_least(s, -1, "must be a number, -1 or more"));
}

static const char *
syn_depth(const char *s)
{
	return (syn_count(s) == NULL ? NULL : sh_syn_interval(s));
}

static const char *
syn_program(const char *s)
{
	return (s[0] == '/' ? NULL : sh_syn_relpath(s));
}

/* A repository is a directory of zconfig, beside the kinds' own. */
static const char *
syn_repo(const char *s)
{
	return (strcmp(s, "foundations") == 0 ||
	    strcmp(s, "containers") == 0 || strcmp(s, "systems") == 0 ?
	    "reserved" : sh_syn_name(s));
}

static const char *
syn_value(const char *s)
{
	(void) s;
	return (NULL);
}

/*
 * The keys. One with SK_SUB is a block of those; one with SK_NAME a
 * block of names SK_NAME takes; else, or in such a block, a value
 * SK_VALUE takes.
 */
struct skey {
	const char		*sk_key;
	const struct skey	*sk_sub;
	const char		*(*sk_name)(const char *);
	const char		*(*sk_value)(const char *);
};

#define	SK_END	{ NULL, NULL, NULL, NULL }

static const struct skey sk_properties[] = {
	{ "default", NULL, sh_syn_prop, syn_value },
	{ "lake", NULL, sh_syn_prop, syn_value },
	SK_END
};
static const struct skey sk_build[] = {
	{ "make_jobs", NULL, NULL, syn_count }, SK_END
};
static const struct skey sk_roll[] = {
	{ "depth", NULL, NULL, syn_depth }, SK_END
};
static const struct skey sk_keep[] = {
	{ "keep", NULL, NULL, syn_keep }, SK_END
};
static const struct skey sk_remotes[] = {
	{ "src", NULL, NULL, sh_syn_remote },
	{ "recipes", NULL, syn_repo, sh_syn_remote },
	SK_END
};
static const struct skey sk_notify[] = {
	{ "program", NULL, NULL, syn_program }, SK_END
};
static const struct skey sk_outer[] = {
	{ "wait", NULL, NULL, syn_wait }, SK_END
};
static const struct skey sk_jail[] = {
	{ "interface", NULL, NULL, sh_syn_name }, SK_END
};
static const struct skey sk_top[] = {
	{ "properties", sk_properties, NULL, NULL },
	{ "build", sk_build, NULL, NULL },
	{ "roll", sk_roll, NULL, NULL },
	{ "run", sk_keep, NULL, NULL },
	{ "lake", sk_keep, NULL, NULL },
	{ "remotes", sk_remotes, NULL, NULL },
	{ "notify", sk_notify, NULL, NULL },
	{ "outer", sk_outer, NULL, NULL },
	{ "jail", sk_jail, NULL, NULL },
	SK_END
};

struct ck {
	struct sh_err	*ck_err;
	struct sh_path	ck_path;
};

static void
ck_said(struct ck *x, const char *why)
{
	sh_err_at(x->ck_err, sh_site_conf, &x->ck_path, "%s", why);
}

/* V, what the key K, or a name in its block, holds. */
static void
ck_value(struct ck *x, const struct skey *k, const struct sh_node *v)
{
	const char *why;

	if (v->sn_type != SH_STR)
		ck_said(x, "must be a value");
	else if ((why = k->sk_value(v->sn_str)) != NULL)
		sh_err_at(x->ck_err, sh_site_conf, &x->ck_path,
		    "invalid value \"%s\": %s", v->sn_str, why);
}

/* A block of names K takes, a value each. */
static void
ck_names(struct ck *x, const struct skey *k, const struct sh_node *v)
{
	const char *why;
	size_t i, was;

	for (i = 0; i < v->sn_obj.ob_n; i++) {
		was = sh_path_push(&x->ck_path, v->sn_obj.ob_v[i].pr_key);
		if ((why = k->sk_name(v->sn_obj.ob_v[i].pr_key)) != NULL)
			sh_err_at(x->ck_err, sh_site_conf, &x->ck_path,
			    "invalid name: %s", why);
		else
			ck_value(x, k, v->sn_obj.ob_v[i].pr_val);
		sh_path_pop(&x->ck_path, was);
	}
}

/* A block of the keys of TABLE. */
static void
ck_keys(struct ck *x, const struct skey *table, const struct sh_node *v)
{
	const struct skey *k;
	const struct sh_node *in;
	size_t i, was;

	for (i = 0; i < v->sn_obj.ob_n; i++) {
		in = v->sn_obj.ob_v[i].pr_val;
		was = sh_path_push(&x->ck_path, v->sn_obj.ob_v[i].pr_key);
		for (k = table; k->sk_key != NULL; k++) {
			if (strcmp(k->sk_key, v->sn_obj.ob_v[i].pr_key) == 0)
				break;
		}
		if (k->sk_key == NULL)
			ck_said(x, "invalid key");
		else if (k->sk_sub == NULL && k->sk_name == NULL)
			ck_value(x, k, in);
		else if (in->sn_type != SH_OBJECT)
			ck_said(x, "must be a block");
		else if (k->sk_sub != NULL)
			ck_keys(x, k->sk_sub, in);
		else
			ck_names(x, k, in);
		sh_path_pop(&x->ck_path, was);
	}
}

/* SITE, shtetl.conf's own settings, checked: 0, or -1, each said to E. */
static int
check(const struct sh_node *site, struct sh_err *e)
{
	struct ck x;
	unsigned before = e->se_count;

	x.ck_err = e;
	sh_path_init(&x.ck_path);
	ck_keys(&x, sk_top, site);
	return (e->se_count == before ? 0 : -1);
}

/*
 * LAYER over DST, key by key: blocks on both sides merge, anything
 * else is replaced. A key keeps its place and the layer that added
 * it; the values copied keep the layer they came from.
 */
static void
merge(struct sh_node *dst, const struct sh_node *layer)
{
	const struct sh_pair *pr;
	struct sh_node *have;
	size_t i;

	for (i = 0; i < layer->sn_obj.ob_n; i++) {
		pr = &layer->sn_obj.ob_v[i];
		have = sh_obj_get(dst, pr->pr_key);
		if (have != NULL && have->sn_type == SH_OBJECT)
			merge(have, pr->pr_val);
		else
			sh_obj_set(dst, pr->pr_key, sh_node_copy(pr->pr_val),
			    pr->pr_from);
	}
}

struct sh_node *
sh_site_builtins(struct sh_err *e)
{
	return (sh_lines_parse(builtin_text, sizeof (builtin_text) - 1,
	    "(built-in)", e));
}

/*
 * ROOT's own shtetl.conf, checked; one that is not there is empty. NULL
 * with the reasons reported to E.
 */
static struct sh_node *
conf_read(const char *root, struct sh_err *e)
{
	struct sh_node *conf;
	struct stat st;
	char *path = sh_root_path(root, sh_site_conf);

	if (stat(path, &st) != 0 && errno == ENOENT)
		conf = sh_node_new(SH_OBJECT, sh_site_conf);
	else
		conf = sh_lines_file(path, sh_site_conf, e);
	free(path);
	if (conf != NULL && check(conf, e) != 0) {
		sh_node_free(conf);
		conf = NULL;
	}
	return (conf);
}

/* The number KEY of SECTION, which the check took. */
static int64_t
number(const struct sh_node *merged, const char *section, const char *key)
{
	return (strtol(sh_obj_get(sh_obj_get(merged, section), key)->sn_str,
	    NULL, 10));
}

int64_t
sh_site_keep(const struct sh_site *s, const char *section)
{
	return (number(s->ss_merged, section, "keep"));
}

long
sh_site_jobs(const struct sh_site *s)
{
	return ((long)number(s->ss_merged, "build", "make_jobs"));
}

int64_t
sh_site_wait(const struct sh_site *s)
{
	return (number(s->ss_merged, "outer", "wait"));
}

void
sh_site_depth(const struct sh_site *s, int64_t now, int64_t *count,
    int64_t *since)
{
	const char *d;
	struct tm tm;
	time_t t = (time_t)now;
	long n;

	d = sh_obj_get(sh_obj_get(s->ss_merged, "roll"), "depth")->sn_str;
	/* checked at the load: a count, or a count and one unit letter */
	n = strtol(d, NULL, 10);
	*count = 0;
	*since = 0;
	if (syn_count(d) == NULL) {
		*count = n;
		return;
	}
	(void) localtime_r(&t, &tm);
	switch (d[strlen(d) - 1]) {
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
	struct sh_node *conf;
	struct sh_path p;

	s->ss_merged = NULL;
	if ((conf = conf_read(root, e)) == NULL)
		return (-1);
	s->ss_merged = sh_site_builtins(e);
	merge(s->ss_merged, conf);
	sh_node_free(conf);
	/*
	 * zlake keeps deeper than zrun (ruled, plan 8.2): a house version
	 * the lake pruned while the run held it would be beamed back. The
	 * built-in keeps hold to it, so only shtetl.conf can break it.
	 */
	if (sh_site_keep(s, "run") >= sh_site_keep(s, "lake")) {
		sh_path_init(&p);
		(void) sh_path_push(&p, "run");
		(void) sh_path_push(&p, "keep");
		sh_err_at(e, sh_site_conf, &p, "must be less than lake.keep");
		sh_site_free(s);
		return (-1);
	}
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
	int k, r = -1;

	if ((conf = conf_read(root, e)) == NULL)
		return (-1);
	/* remotes { recipes { NAME: REMOTE } }, from REMOTE out */
	add = sh_node_str(remote, strlen(remote), sh_site_conf);
	for (k = 3; k > 0; k--) {
		o = sh_node_new(SH_OBJECT, sh_site_conf);
		sh_obj_set(o, at[k - 1], add, sh_site_conf);
		add = o;
	}
	path = sh_root_path(root, sh_site_conf);
	to = sh_root_path(root, "shtetl.conf.new");
	if (check(add, e) != 0)
		goto out;
	merge(conf, add);
	if ((f = fopen(to, "w")) == NULL) {
		sh_errf(e, "shtetl.conf.new: %s", strerror(errno));
		goto out;
	}
	sh_lines_write(f, conf, 0);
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
sh_site_interface(const struct sh_site *s)
{
	const struct sh_node *p;

	p = sh_obj_get(sh_obj_get(s->ss_merged, "jail"), "interface");
	return (p != NULL ? p->sn_str : NULL);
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
