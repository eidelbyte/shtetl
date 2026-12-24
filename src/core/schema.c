/*
 * The keys of a recipe (docs/configuration.md 4) and the check of one
 * layer.
 *
 * A layer is checked against the kind of the recipe it is merged
 * into, not against the file it is: an imported common/web.conf is a
 * layer of a foundation, a container or a system, and takes that
 * kind's keys (5.3: "keys that belong to another kind are errors").
 * root is the system's datasets, and data a container's own, which
 * it alone writes (plan 4, 7.5; ruled 2026-12-23, Q-S1).
 * The default's files (shtetl.conf and its imports) are a layer of
 * every kind, so they take every kind's keys, and each recipe takes
 * those of its own. Entries may be given in parts across files, a
 * dataset's properties or a patch source's fields; a derivation is
 * given whole, in one file.
 */

#include <string.h>

#include "core/err.h"
#include "core/schema.h"
#include "core/site.h"
#include "core/syntax.h"
#include "core/tree.h"

#define	F	SH_FOUNDATION
#define	C	SH_CONTAINER

/*
 * kernconf, a foundation's: a string is the kernel config to start
 * from (a name in the src tree's conf directory, GENERIC, or a path
 * in zconfig), and lines, a heredoc, are added to it; shtetl writes
 * the config itself (docs/configuration.md 4), as it writes the src.conf
 * buildopts goes into and the jail's block jailconf goes into.
 */
static const struct sh_rkey rkeys[] = {
	{ "import", SH_ALLKINDS, SH_V_IMPORT, SH_C_NONE, SH_M_LAYERS },
	{ "ver", SH_ALLKINDS, SH_V_VER, SH_C_NONE, SH_M_ALL },
	{ "src_branch", F, SH_V_BRANCH, SH_C_NONE, SH_M_AGREE },
	{ "kernconf", F, SH_V_KERNCONF, SH_C_NONE, SH_M_KERNCONF },
	{ "buildopts", F, SH_V_STRING, SH_C_NONE, SH_M_TEXT },
	{ "patches", F, SH_V_COLL, SH_C_PATCHES, SH_M_COLL },
	{ "root", SH_ALLKINDS, SH_V_COLL, SH_C_ROOT, SH_M_COLL },
	{ "data", C, SH_V_COLL, SH_C_DATA, SH_M_COLL },
	{ "pkg", SH_ALLKINDS, SH_V_COLL, SH_C_PKG, SH_M_COLL },
	{ "commands", SH_ALLKINDS, SH_V_COLL, SH_C_COMMANDS, SH_M_COLL },
	{ "commands-external", SH_ALLKINDS, SH_V_COLL, SH_C_COMMANDS,
	    SH_M_COLL },
	{ "derivations", SH_ALLKINDS, SH_V_COLL, SH_C_DERIVATIONS, SH_M_COLL },
	{ "requires", C, SH_V_COLL, SH_C_REQUIRES, SH_M_COLL },
	{ "jailconf", C, SH_V_STRING, SH_C_NONE, SH_M_TEXT },
	{ NULL, 0, SH_V_STRING, SH_C_NONE, SH_M_LAYERS }
};

#undef	F
#undef	C

/* The forms a collection's entry takes. */
#define	E_TRUE	0x1
#define	E_OBJ	0x2
#define	E_STR	0x4
#define	E_LIST	0x8	/* a list of dataset paths */

static const char *cd_location(const char *s);

/* Each collection: its keys, and what an entry may be. */
static const struct cdesc {
	const char	*cd_key;	/* what its keys are */
	const char	*(*cd_syn)(const char *);
	int		cd_list;	/* a list of keys may stand for it */
	unsigned	cd_entry;
	const char	*cd_forms;	/* the entry's forms, for messages */
} cdescs[] = {
	[SH_C_NONE] = { NULL, NULL, 0, 0, NULL },
	[SH_C_PKG] = { "package name", sh_syn_pkg, 1, E_TRUE, "true" },
	[SH_C_ROOT] = { "dataset path", sh_syn_dataset, 1,
	    E_TRUE | E_OBJ, "true or an object" },
	[SH_C_DATA] = { "dataset path", sh_syn_dataset, 1,
	    E_TRUE | E_OBJ, "true or an object" },
	[SH_C_COMMANDS] = { "label", sh_syn_label, 0, E_STR, "a string" },
	[SH_C_DERIVATIONS] = { "path", sh_syn_relpath, 0, E_OBJ,
	    "an object" },
	[SH_C_REQUIRES] = { "container name", sh_syn_name, 1,
	    E_TRUE | E_LIST, "true or a list of dataset paths" },
	[SH_C_PATCHES] = { "patch location", cd_location, 1,
	    E_TRUE | E_OBJ, "true or an object" }
};

/* One check's place: the file, the kind, where in the tree. */
struct sc {
	const char	*sc_file;
	unsigned	sc_kind;	/* kinds taken: one, or all */
	struct sh_err	*sc_err;
	struct sh_path	sc_path;
};

static const char *
cd_location(const char *s)
{
	enum sh_loc kind;

	return (sh_syn_location(s, &kind));
}

const char *
sh_kind_name(enum sh_kind kind)
{
	switch (kind) {
	case SH_FOUNDATION:
		return ("foundation");
	case SH_CONTAINER:
		return ("container");
	case SH_SYSTEM:
		return ("system");
	}
	return ("recipe");
}

const struct sh_rkey *
sh_rkey(const char *key)
{
	const struct sh_rkey *rk;

	for (rk = rkeys; rk->rk_name != NULL; rk++) {
		if (strcmp(rk->rk_name, key) == 0)
			return (rk);
	}
	return (NULL);
}

/*
 * "must be WHAT". QUOTE: a string would do, and UCL read an unquoted
 * word as a number or a boolean.
 */
static void
sc_type(struct sc *x, const char *what, const struct sh_node *v, int quote)
{
	if (quote && (v->sn_type == SH_INT || v->sn_type == SH_NUM ||
	    v->sn_type == SH_BOOL))
		what = "a quoted string";
	sh_err_at(x->sc_err, x->sc_file, &x->sc_path, "must be %s", what);
}

/* WHY, from a syntax check, refusing a WHAT. 1 if it passed. */
static int
sc_syn(struct sc *x, const char *what, const char *why)
{
	if (why == NULL)
		return (1);
	sh_err_at(x->sc_err, x->sc_file, &x->sc_path, "invalid %s: %s", what,
	    why);
	return (0);
}

/* A non-empty string. 1 if V is one. */
static int
sc_string(struct sc *x, const struct sh_node *v)
{
	if (v->sn_type != SH_STR) {
		sc_type(x, "a string", v, 1);
		return (0);
	}
	if (v->sn_str[0] == '\0') {
		sh_err_at(x->sc_err, x->sc_file, &x->sc_path, "empty");
		return (0);
	}
	return (1);
}

static void
sc_relpath(struct sc *x, const struct sh_node *v, const char *what)
{
	if (sc_string(x, v))
		(void) sc_syn(x, what, sh_syn_relpath(v->sn_str));
}

/* ver: a version constraint, or a list of them, all to hold. */
static void
sc_ver_one(struct sc *x, const struct sh_node *v)
{
	if (sc_string(x, v))
		(void) sc_syn(x, "version constraint", sh_syn_ver(v->sn_str));
}

static void
sc_ver(struct sc *x, const struct sh_node *v)
{
	size_t i, was;

	if (v->sn_type != SH_ARRAY) {
		sc_ver_one(x, v);
		return;
	}
	for (i = 0; i < v->sn_arr.ar_n; i++) {
		was = sh_path_index(&x->sc_path, i);
		sc_ver_one(x, v->sn_arr.ar_v[i]);
		sh_path_pop(&x->sc_path, was);
	}
}

/* import: a recipe's path, or a list of them. */
static void
sc_import(struct sc *x, const struct sh_node *v)
{
	size_t i, was;

	if (v->sn_type == SH_STR) {
		sc_relpath(x, v, "path");
		return;
	}
	if (v->sn_type != SH_ARRAY) {
		sc_type(x, "a path or a list of paths", v, 0);
		return;
	}
	for (i = 0; i < v->sn_arr.ar_n; i++) {
		was = sh_path_index(&x->sc_path, i);
		sc_relpath(x, v->sn_arr.ar_v[i], "path");
		sh_path_pop(&x->sc_path, was);
	}
}

/*
 * ZFS properties: of a dataset entry here, of a space in shtetl.conf.
 * Values are strings, or true and false for on and off; a number is
 * refused, since UCL reads 1M as 1000000 and recordsize means 1 MiB.
 */
static void
sc_prop(struct sc *x, const struct sh_pair *pr)
{
	if (!sc_syn(x, "property", sh_syn_prop(pr->pr_key)))
		return;
	if (pr->pr_val->sn_type == SH_STR)
		(void) sc_string(x, pr->pr_val);
	else if (pr->pr_val->sn_type != SH_BOOL)
		sc_type(x, "a string or a boolean", pr->pr_val, 1);
}

/* PROPS, and in where IN: a data entry's place (sh_syn_in). */
static void
sc_props(struct sc *x, const struct sh_node *props, int in)
{
	const struct sh_pair *pr;
	size_t i, was;

	for (i = 0; i < props->sn_obj.ob_n; i++) {
		pr = &props->sn_obj.ob_v[i];
		was = sh_path_push(&x->sc_path, pr->pr_key);
		if (in && strcmp(pr->pr_key, "in") == 0) {
			if (sc_string(x, pr->pr_val))
				(void) sc_syn(x, "placement",
				    sh_syn_in(pr->pr_val->sn_str));
		} else {
			sc_prop(x, pr);
		}
		sh_path_pop(&x->sc_path, was);
	}
}

unsigned
sh_schema_props(const struct sh_node *props, const char *file,
    const struct sh_path *path, struct sh_err *e)
{
	struct sc x;
	unsigned before;

	before = e->se_count;
	x.sc_file = file;
	x.sc_kind = SH_FOUNDATION;
	x.sc_err = e;
	x.sc_path = *path;
	if (props->sn_type != SH_OBJECT)
		sc_type(&x, "an object", props, 0);
	else
		sc_props(&x, props, 0);
	return (e->se_count - before);
}

/*
 * A required container's datasets (m5-nest, plan 7.5): a list of
 * dataset paths, each as a root key is, none twice.
 */
static void
sc_required(struct sc *x, const struct sh_node *v)
{
	const struct sh_node *el;
	size_t i, j, was;

	for (i = 0; i < v->sn_arr.ar_n; i++) {
		el = v->sn_arr.ar_v[i];
		was = sh_path_index(&x->sc_path, i);
		if (sc_string(x, el) && sc_syn(x, "dataset path",
		    sh_syn_dataset(el->sn_str))) {
			for (j = 0; j < i; j++) {
				if (v->sn_arr.ar_v[j]->sn_type == SH_STR &&
				    strcmp(v->sn_arr.ar_v[j]->sn_str,
				    el->sn_str) == 0)
					break;
			}
			if (j < i)
				sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
				    "duplicate entry \"%s\"", el->sn_str);
		}
		sh_path_pop(&x->sc_path, was);
	}
}

/*
 * The fields of a derivation, or of a patch source. A derivation is
 * given whole, in one file.
 */
static void
sc_fields(struct sc *x, enum sh_coll coll, const struct sh_node *entry)
{
	const struct sh_pair *pr;
	const char *p;
	size_t i, was;

	for (i = 0; i < entry->sn_obj.ob_n; i++) {
		pr = &entry->sn_obj.ob_v[i];
		was = sh_path_push(&x->sc_path, pr->pr_key);
		if (coll == SH_C_DERIVATIONS &&
		    strcmp(pr->pr_key, "source") == 0) {
			sc_relpath(x, pr->pr_val, "path");
		} else if (coll == SH_C_DERIVATIONS &&
		    strcmp(pr->pr_key, "command") == 0) {
			(void) sc_string(x, pr->pr_val);
		} else if (coll == SH_C_PATCHES &&
		    strcmp(pr->pr_key, "dir") == 0) {
			sc_relpath(x, pr->pr_val, "path");
		} else if (coll == SH_C_PATCHES &&
		    strcmp(pr->pr_key, "ref") == 0) {
			if (sc_string(x, pr->pr_val)) {
				for (p = pr->pr_val->sn_str; *p != '\0'; p++) {
					if ((unsigned char)*p <= 0x20 ||
					    *p == 0x7f)
						break;
				}
				if (*p != '\0')
					(void) sc_syn(x, "git ref",
					    "space or control character");
			}
		} else {
			sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
			    "invalid key");
		}
		sh_path_pop(&x->sc_path, was);
	}
	if (coll != SH_C_DERIVATIONS)
		return;
	if (sh_obj_get(entry, "source") == NULL)
		sh_err_at(x->sc_err, x->sc_file, &x->sc_path, "missing source");
	if (sh_obj_get(entry, "command") == NULL)
		sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
		    "missing command");
}

/* One entry of a collection: its key is on the path already. */
static void
sc_entry(struct sc *x, const struct sh_rkey *rk, const struct sh_node *v)
{
	const struct cdesc *cd = &cdescs[rk->rk_coll];

	switch (v->sn_type) {
	case SH_BOOL:
		if (!v->sn_bool) {
			sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
			    "dropping values is illegal");
			return;
		}
		if ((cd->cd_entry & E_TRUE) != 0)
			return;
		break;
	case SH_OBJECT:
		if ((cd->cd_entry & E_OBJ) == 0)
			break;
		if (rk->rk_coll == SH_C_ROOT || rk->rk_coll == SH_C_DATA)
			sc_props(x, v, rk->rk_coll == SH_C_DATA);
		else
			sc_fields(x, rk->rk_coll, v);
		return;
	case SH_ARRAY:
		if ((cd->cd_entry & E_LIST) == 0)
			break;
		sc_required(x, v);
		return;
	case SH_STR:
		if ((cd->cd_entry & E_STR) == 0)
			break;
		(void) sc_string(x, v);
		return;
	default:
		break;
	}
	sc_type(x, cd->cd_forms, v, (cd->cd_entry & E_STR) != 0);
}

static void
sc_coll(struct sc *x, const struct sh_rkey *rk, const struct sh_node *v)
{
	const struct cdesc *cd = &cdescs[rk->rk_coll];
	const struct sh_node *el;
	const struct sh_pair *pr;
	size_t i, j, was;

	if (v->sn_type == SH_OBJECT) {
		for (i = 0; i < v->sn_obj.ob_n; i++) {
			pr = &v->sn_obj.ob_v[i];
			was = sh_path_push(&x->sc_path, pr->pr_key);
			if (sc_syn(x, cd->cd_key, cd->cd_syn(pr->pr_key)))
				sc_entry(x, rk, pr->pr_val);
			sh_path_pop(&x->sc_path, was);
		}
		return;
	}
	if (v->sn_type != SH_ARRAY || !cd->cd_list) {
		sh_err_at(x->sc_err, x->sc_file, &x->sc_path, "must be %s",
		    cd->cd_list ? "an object or a list" : "an object");
		return;
	}
	for (i = 0; i < v->sn_arr.ar_n; i++) {
		el = v->sn_arr.ar_v[i];
		was = sh_path_index(&x->sc_path, i);
		if (el->sn_type != SH_STR) {
			sc_type(x, "a string", el, 1);
		} else if (sc_syn(x, cd->cd_key, cd->cd_syn(el->sn_str))) {
			for (j = 0; j < i; j++) {
				if (v->sn_arr.ar_v[j]->sn_type == SH_STR &&
				    strcmp(v->sn_arr.ar_v[j]->sn_str,
				    el->sn_str) == 0)
					break;
			}
			if (j < i)
				sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
				    "duplicate entry \"%s\"", el->sn_str);
		}
		sh_path_pop(&x->sc_path, was);
	}
}

/* One key PR of a layer against the keys of the kinds in KINDS. */
static void
sc_key(struct sc *x, const struct sh_pair *pr, unsigned kinds)
{
	const struct sh_rkey *rk;
	struct sh_branch br;

	rk = sh_rkey(pr->pr_key);
	if (rk == NULL) {
		sh_err_at(x->sc_err, x->sc_file, &x->sc_path, "invalid key");
		return;
	}
	if ((rk->rk_kinds & kinds) == 0) {
		sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
		    "valid only in %s recipe",
		    sh_kind_name((enum sh_kind)rk->rk_kinds));
		return;
	}
	switch (rk->rk_vt) {
	case SH_V_IMPORT:
		sc_import(x, pr->pr_val);
		break;
	case SH_V_VER:
		sc_ver(x, pr->pr_val);
		break;
	case SH_V_STRING:
		(void) sc_string(x, pr->pr_val);
		break;
	case SH_V_BRANCH:
		if (sc_string(x, pr->pr_val))
			(void) sc_syn(x, "branch",
			    sh_syn_branch(pr->pr_val->sn_str, &br));
		break;
	case SH_V_KERNCONF:
		/* lines, or the config they are added to */
		if (pr->pr_val->sn_type != SH_STR || !pr->pr_val->sn_block)
			sc_relpath(x, pr->pr_val, "path");
		else
			(void) sc_string(x, pr->pr_val);
		break;
	case SH_V_COLL:
		sc_coll(x, rk, pr->pr_val);
		break;
	}
}

/*
 * A kind's block of the default, V: the keys of that kind, KIND, which
 * only its recipes take; an import is the file's, not a block's.
 */
static void
sc_block(struct sc *x, unsigned kind, const struct sh_node *v)
{
	const struct sh_pair *pr;
	size_t i, was;

	if (v->sn_type != SH_OBJECT) {
		sc_type(x, "an object", v, 0);
		return;
	}
	x->sc_kind = kind;
	for (i = 0; i < v->sn_obj.ob_n; i++) {
		pr = &v->sn_obj.ob_v[i];
		was = sh_path_push(&x->sc_path, pr->pr_key);
		if (strcmp(pr->pr_key, "import") == 0)
			sh_err_at(x->sc_err, x->sc_file, &x->sc_path,
			    "not valid in a kind's block");
		else
			sc_key(x, pr, kind);
		sh_path_pop(&x->sc_path, was);
	}
	x->sc_kind = SH_ALLKINDS;
}

unsigned
sh_schema_block(const char *key)
{
	static const enum sh_kind kinds[] = { SH_FOUNDATION, SH_CONTAINER,
	    SH_SYSTEM };
	size_t i;

	for (i = 0; i < sizeof (kinds) / sizeof (kinds[0]); i++) {
		if (strcmp(key, sh_kind_name(kinds[i])) == 0)
			return ((unsigned)kinds[i]);
	}
	return (0);
}

/*
 * One layer against the keys of the kinds in KINDS: one kind for a
 * recipe's own files, all of them for the default's, which may hold
 * a block of each kind's keys besides. SETTINGS: the file is
 * shtetl.conf, whose site settings are not recipe keys.
 */
static unsigned
sc_layer(const struct sh_node *layer, unsigned kinds, const char *file,
    int settings, struct sh_err *e)
{
	const struct sh_pair *pr;
	struct sc x;
	unsigned before, kb;
	size_t i, was;

	before = e->se_count;
	x.sc_file = file;
	x.sc_kind = kinds;
	x.sc_err = e;
	sh_path_init(&x.sc_path);
	if (layer->sn_type != SH_OBJECT) {
		sc_type(&x, "an object", layer, 0);
		return (e->se_count - before);
	}
	for (i = 0; i < layer->sn_obj.ob_n; i++) {
		pr = &layer->sn_obj.ob_v[i];
		if (settings && sh_site_section(pr->pr_key))
			continue;
		was = sh_path_push(&x.sc_path, pr->pr_key);
		if (kinds == SH_ALLKINDS &&
		    (kb = sh_schema_block(pr->pr_key)) != 0)
			sc_block(&x, kb, pr->pr_val);
		else
			sc_key(&x, pr, kinds);
		sh_path_pop(&x.sc_path, was);
	}
	return (e->se_count - before);
}

unsigned
sh_schema_recipe(const struct sh_node *layer, enum sh_kind kind,
    const char *file, struct sh_err *e)
{
	return (sc_layer(layer, (unsigned)kind, file, 0, e));
}

unsigned
sh_schema_default(const struct sh_node *layer, const char *file,
    int settings, struct sh_err *e)
{
	return (sc_layer(layer, SH_ALLKINDS, file, settings, e));
}
