/*
 * The recipe cascade (docs/configuration.md 5, 6).
 *
 * Loading: every layer is parsed and checked against the target's
 * kind before anything merges, and a refused layer does not stop the
 * others from being read, so one run reports every layer's problems.
 * The default comes first: shtetl.conf, checked whole, its settings
 * too, and what it imports, checked as files of any kind. "import"
 * is followed in every layer, the default's included: a file's
 * imports merge before it, each recipe once, at the first place it
 * is reached. A cycle is refused.
 *
 * Merging, layer by layer, with everything stacking: nothing is
 * dropped, and no file redefines what another gave. A collection merges
 * entry by entry, a list of names standing for name = true: an entry
 * listed again adds nothing; its fields compose across files, each
 * given once, but for a dataset's properties, which a nearer file may
 * override (with a warning); a derivation is given whole, in one file;
 * a commands block's texts stack, a piece from each file. Every file's
 * ver is kept, to hold together, and the ranges they allow must meet;
 * buildopts, jailconf and kernconf's lines append, a piece from each
 * file, lower layers first; src_branch, one value, may be given again
 * only alike, and kernconf's config is given by one file. A recipe
 * takes from the default only its kind's keys, and what would redefine
 * the default's value overrides it instead. A file of the default may
 * hold a block of one kind's keys (foundation, container, system);
 * a recipe of that kind takes the block as a layer of its own, after
 * the file's, named "container in shtetl.conf", so that what it gives
 * stacks on what the file gives as a nearer file's would. A key keeps
 * the place where it was first added, so a commands block runs where
 * it was first defined.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/cascade.h"
#include "core/err.h"
#include "core/mem.h"
#include "core/parse.h"
#include "core/root.h"
#include "core/schema.h"
#include "core/site.h"
#include "core/syntax.h"
#include "core/tree.h"

/* The file of the default layer (docs/configuration.md 6). */
static const char cascade_default[] = "shtetl.conf";

/* One load: the stack of files being read, for cycles. */
struct ld {
	const char		*ld_root;
	struct sh_recipe	*ld_r;
	struct sh_err		*ld_err;
	const char		*ld_stack[SH_IMPORT_DEPTH];
	size_t			ld_depth;
	int			ld_default;	/* loading the default */
	int			ld_failed;
};

/* One merge: the layer going in, and where in it. */
struct mg {
	struct sh_recipe	*mg_r;
	const struct sh_layer	*mg_l;
	struct sh_err		*mg_err;
	struct sh_err		*mg_warn;	/* or NULL */
	struct sh_path		mg_path;
};

const struct sh_layer *
sh_recipe_layer(const struct sh_recipe *r, const char *from)
{
	size_t i;

	for (i = 0; i < r->sr_nlayers; i++) {
		if (r->sr_layers[i].sl_file == from)
			return (&r->sr_layers[i]);
	}
	return (NULL);
}

static void
ld_append(struct ld *x, char *file, struct sh_node *tree)
{
	struct sh_recipe *r = x->ld_r;
	struct sh_layer *nl;

	nl = sh_realloc(r->sr_layers, (r->sr_nlayers + 1) * sizeof (*nl));
	r->sr_layers = nl;
	nl[r->sr_nlayers].sl_file = file;
	nl[r->sr_nlayers].sl_tree = tree;
	nl[r->sr_nlayers].sl_default = x->ld_default;
	r->sr_nlayers++;
}

static int
ld_has(const struct sh_recipe *r, const char *file)
{
	size_t i;

	for (i = 0; i < r->sr_nlayers; i++) {
		if (strcmp(r->sr_layers[i].sl_file, file) == 0)
			return (1);
	}
	return (0);
}

/* A cycle: the files from stack entry I on, and NAME again. */
static void
ld_cycle(struct ld *x, size_t i, const char *name, const char *from,
    const struct sh_path *fpath)
{
	char buf[1024];
	size_t n;

	buf[0] = '\0';
	for (; i < x->ld_depth; i++) {
		n = strlen(buf);
		(void) snprintf(buf + n, sizeof (buf) - n, "%s, ",
		    x->ld_stack[i]);
	}
	n = strlen(buf);
	(void) snprintf(buf + n, sizeof (buf) - n, "%s", name);
	sh_err_at(x->ld_err, from, fpath, "import cycle: %s", buf);
}

static void ld_load(struct ld *x, const char *name, const char *from,
    const struct sh_path *fpath, int optional);

/*
 * NAME, an import FILE gives at PATH, loaded from the place FILE is
 * in: the recipe's root for the recipe's files, zconfig's top for the
 * default's. A path the schema refused it has reported.
 */
static void
ld_import(struct ld *x, const char *name, const char *file,
    const struct sh_path *path)
{
	const char *rt = x->ld_default ? "" : x->ld_r->sr_root;
	char buf[1100];

	if (sh_syn_relpath(name) != NULL)
		return;
	if (rt[0] != '\0') {
		(void) snprintf(buf, sizeof (buf), "%s/%s", rt, name);
		name = buf;
	}
	ld_load(x, name, file, path, 0);
}

/* The imports of FILE, whose tree is TREE, each loaded before it. */
static void
ld_imports(struct ld *x, const char *file, const struct sh_node *tree)
{
	const struct sh_node *imp, *el;
	struct sh_path path;
	size_t i;

	imp = sh_obj_get(tree, "import");
	if (imp == NULL)
		return;
	sh_path_init(&path);
	(void) sh_path_push(&path, "import");
	if (imp->sn_type == SH_STR) {
		ld_import(x, imp->sn_str, file, &path);
		return;
	}
	if (imp->sn_type != SH_ARRAY)
		return;
	for (i = 0; i < imp->sn_arr.ar_n; i++) {
		el = imp->sn_arr.ar_v[i];
		if (el->sn_type != SH_STR)
			continue;
		(void) sh_path_index(&path, i);
		ld_import(x, el->sn_str, file, &path);
		sh_path_pop(&path, strlen("import"));
	}
}

/* The froms of N and below that are OLD made NEW. */
static void
ld_restamp(struct sh_node *n, const char *old, const char *new)
{
	size_t i;

	if (n->sn_from == old)
		n->sn_from = new;
	if (n->sn_type == SH_ARRAY) {
		for (i = 0; i < n->sn_arr.ar_n; i++)
			ld_restamp(n->sn_arr.ar_v[i], old, new);
	} else if (n->sn_type == SH_OBJECT) {
		for (i = 0; i < n->sn_obj.ob_n; i++) {
			if (n->sn_obj.ob_v[i].pr_from == old)
				n->sn_obj.ob_v[i].pr_from = new;
			ld_restamp(n->sn_obj.ob_v[i].pr_val, old, new);
		}
	}
}

/*
 * The block of the recipe's kind in FILE, a file of the default whose
 * tree is TREE, as a layer of its own after FILE's: "container in
 * shtetl.conf", which its values say they came from.
 */
static void
ld_block(struct ld *x, const char *file, const struct sh_node *tree)
{
	const struct sh_node *b;
	struct sh_node *copy;
	const char *kind;
	char *name;
	size_t len;

	kind = sh_kind_name(x->ld_r->sr_kind);
	if ((b = sh_obj_get(tree, kind)) == NULL || b->sn_type != SH_OBJECT)
		return;
	len = strlen(kind) + strlen(" in ") + strlen(file) + 1;
	name = sh_calloc(1, len);
	(void) snprintf(name, len, "%s in %s", kind, file);
	copy = sh_node_copy(b);
	ld_restamp(copy, file, name);
	ld_append(x, name, copy);
}

/*
 * UNDER, the shaken recipe of the foundation version a house stands on
 * (plan 5), as the first layer, named as its nodes are and taken as
 * the default's is: what the house gives again overrides it, with a
 * warning, and what stacks, stacks. Its keys of the foundation's kind
 * alone are no house's, and are left out as the default's are.
 */
static void
ld_under(struct ld *x, const struct sh_node *under)
{
	struct sh_node *copy = sh_node_copy(under);
	char *name = sh_strdup(under->sn_from);

	ld_restamp(copy, under->sn_from, name);
	ld_append(x, name, copy);
}

/*
 * Loads NAME, after what it imports. FROM and FPATH say where NAME
 * was named, for messages (FROM NULL: by shtetl itself). OPTIONAL: a
 * missing file is no layer rather than an error. A refusal sets
 * ld_failed, and loading goes on.
 */
static void
ld_load(struct ld *x, const char *name, const char *from,
    const struct sh_path *fpath, int optional)
{
	struct sh_node *tree;
	char *file;
	size_t i;
	unsigned n;
	int missing;

	if (ld_has(x->ld_r, name))
		return;
	for (i = 0; i < x->ld_depth; i++) {
		if (strcmp(x->ld_stack[i], name) == 0) {
			ld_cycle(x, i, name, from, fpath);
			x->ld_failed = 1;
			return;
		}
	}
	if (x->ld_depth == SH_IMPORT_DEPTH) {
		sh_err_at(x->ld_err, from, fpath, "imports nested deeper than "
		    "%d", SH_IMPORT_DEPTH);
		x->ld_failed = 1;
		return;
	}
	file = sh_strdup(name);
	tree = sh_root_parse(x->ld_root, file, &missing, x->ld_err);
	if (tree == NULL) {
		if (missing && from != NULL)
			sh_err_at(x->ld_err, from, fpath, "%s: no such file",
			    name);
		else if (missing && !optional)
			sh_errf(x->ld_err, "%s: no such file", name);
		if (!missing || !optional)
			x->ld_failed = 1;
		free(file);
		return;
	}
	/*
	 * shtetl.conf is checked whole, its settings too, wherever it is
	 * read; the rest of the default as files of any kind, and every
	 * other file as one of the recipe's kind.
	 */
	if (x->ld_default && strcmp(file, cascade_default) == 0)
		n = sh_site_check(tree, file, x->ld_err);
	else if (x->ld_default)
		n = sh_schema_default(tree, file, 0, x->ld_err);
	else
		n = sh_schema_recipe(tree, x->ld_r->sr_kind, file, x->ld_err);
	if (n != 0)
		x->ld_failed = 1;
	x->ld_stack[x->ld_depth++] = file;
	ld_imports(x, file, tree);
	x->ld_depth--;
	ld_append(x, file, tree);
	if (x->ld_default)
		ld_block(x, file, tree);
}

/* TARGET's kind, name and file, into R. */
static int
rs_target(const char *target, struct sh_recipe *r, struct sh_err *e)
{
	static const struct {
		const char	*t_dir;
		enum sh_kind	t_kind;
	} dirs[] = {
		{ "foundations", SH_FOUNDATION },
		{ "containers", SH_CONTAINER },
		{ "systems", SH_SYSTEM }
	};
	const char *slash, *name, *why;
	size_t i, dlen, nlen, flen;

	slash = strchr(target, '/');
	for (i = 0; slash != NULL && i < sizeof (dirs) / sizeof (dirs[0]);
	    i++) {
		dlen = strlen(dirs[i].t_dir);
		if ((size_t)(slash - target) == dlen &&
		    strncmp(target, dirs[i].t_dir, dlen) == 0)
			break;
	}
	if (slash == NULL || i == sizeof (dirs) / sizeof (dirs[0])) {
		sh_errf(e, "%s: invalid recipe: use foundations/NAME, "
		    "containers/NAME or systems/NAME", target);
		return (-1);
	}
	r->sr_kind = dirs[i].t_kind;
	name = slash + 1;
	nlen = strlen(name);
	if (nlen > 5 && strcmp(name + nlen - 5, ".conf") == 0)
		nlen -= 5;
	r->sr_name = sh_calloc(1, nlen + 1);
	(void) memcpy(r->sr_name, name, nlen);
	if ((why = sh_syn_name(r->sr_name)) != NULL) {
		sh_errf(e, "%s: invalid recipe name: %s", target, why);
		return (-1);
	}
	flen = strlen(dirs[i].t_dir) + 1 + nlen + strlen(".conf") + 1;
	r->sr_file = sh_calloc(1, flen);
	(void) snprintf(r->sr_file, flen, "%s/%s.conf", dirs[i].t_dir,
	    r->sr_name);
	return (0);
}

/* REL in the place RT of zconfig: rt/rel, or rel at its top. */
static char *
rs_in(const char *rt, const char *rel)
{
	return (rt[0] != '\0' ? sh_root_path(rt, rel) : sh_strdup(rel));
}

/*
 * R's file looked for at zconfig's top and in each repository: found
 * in one, R's file and root say where; a second is a redefinition,
 * refused as one in a recipe is.
 */
static int
rs_find(const char *root, const char *const *repos, struct sh_recipe *r,
    struct sh_err *e)
{
	char *found = NULL, *path;
	const char *rt;
	int i;

	for (i = -1; i < 0 || repos[i] != NULL; i++) {
		rt = i < 0 ? "" : repos[i];
		path = rs_in(rt, r->sr_file);
		if (sh_root_kind(root, path) != 'f') {
			free(path);
		} else if (found == NULL) {
			found = path;
			r->sr_root = sh_strdup(rt);
		} else {
			sh_errf(e, "%s: already defined in %s", path, found);
			free(path);
			free(found);
			return (-1);
		}
	}
	if (found == NULL) {
		sh_errf(e, "%s: no such file", r->sr_file);
		return (-1);
	}
	free(r->sr_file);
	r->sr_file = found;
	return (0);
}

char *
sh_recipe_rel(const struct sh_recipe *r, const char *from, const char *rel)
{
	const struct sh_layer *l = sh_recipe_layer(r, from);

	return (rs_in(l != NULL && l->sl_default ? "" : r->sr_root, rel));
}

/*
 * What a path REL a layer FROM gives is in zconfig ROOT: 'f', 'd', '?'
 * or 0 as sh_root_kind says.
 */
static int
rs_kind(const char *root, const struct sh_recipe *r, const char *from,
    const char *rel)
{
	char *path;
	int k;

	path = sh_recipe_rel(r, from, rel);
	k = sh_root_kind(root, path);
	free(path);
	return (k);
}

/* Whether the value V came from the default layer. */
static int
mg_default(const struct mg *m, const struct sh_node *v)
{
	const struct sh_layer *l;

	l = sh_recipe_layer(m->mg_r, v->sn_from);
	return (l != NULL && l->sl_default);
}

static void
mg_set(struct mg *m, struct sh_node *obj, const char *key,
    const struct sh_node *v)
{
	sh_obj_set(obj, key, sh_node_copy(v), m->mg_l->sl_file);
}

/* The object KEY of OBJ, made there if it is not yet. */
static struct sh_node *
mg_obj(struct mg *m, struct sh_node *obj, const char *key)
{
	struct sh_node *o;

	if ((o = sh_obj_get(obj, key)) == NULL) {
		o = sh_node_new(SH_OBJECT, m->mg_l->sl_file);
		sh_obj_set(obj, key, o, m->mg_l->sl_file);
	}
	return (o);
}

/* A value as a message shows it. */
static const char *
mg_said(const struct sh_node *v)
{
	if (v->sn_type == SH_STR)
		return (v->sn_str);
	if (v->sn_type == SH_BOOL)
		return (v->sn_bool ? "true" : "false");
	return (sh_type_name(v->sn_type));
}

/*
 * A commands block's text EV, one more piece of the block EK: the
 * block is an object of its pieces, each keyed by the file that gives
 * it, in the order the files merge. A file gives a block once, so a
 * key is never given twice; and the key is what a house needs to run
 * each piece once (plan 7.2 step 4).
 */
static void
mg_piece(struct mg *m, struct sh_node *coll, struct sh_pair *cur,
    const char *ek, const struct sh_node *ev)
{
	struct sh_node *block;
	size_t i;

	if (cur != NULL) {
		block = cur->pr_val;
	} else {
		block = sh_node_new(SH_OBJECT, m->mg_l->sl_file);
		sh_obj_set(coll, ek, block, m->mg_l->sl_file);
	}
	if (ev->sn_type != SH_OBJECT) {
		mg_set(m, block, m->mg_l->sl_file, ev);
		return;
	}
	/* a shaken recipe's block: its pieces keyed by their files already */
	for (i = 0; i < ev->sn_obj.ob_n; i++)
		mg_set(m, block, ev->sn_obj.ob_v[i].pr_key,
		    ev->sn_obj.ob_v[i].pr_val);
}

/*
 * One entry, EV under key EK of the collection RK, into the merged
 * COLL. Listing an entry again adds nothing and is no redefinition.
 * What an entry holds is given once: a field a file
 * gives a second time is refused, and so is a derivation given in two
 * files; two files giving one entry different parts of it compose.
 * But a dataset's property a nearer file may override, with a
 * warning, the default's as any other's, though not a data entry's
 * in; a commands block's texts stack, each a piece of its own; and a
 * required container's lists of datasets are their union (Q-S1).
 * What the default gives, a recipe overrides, always with a warning.
 */
static void
mg_entry(struct mg *m, struct sh_node *coll, const struct sh_rkey *rk,
    const char *ek, const struct sh_node *ev)
{
	struct sh_pair *cur, *have;
	const struct sh_pair *f;
	size_t i, was;

	cur = sh_obj_find(coll, ek);
	if (rk->rk_coll == SH_C_COMMANDS) {
		mg_piece(m, coll, cur, ek, ev);
		return;
	}
	if (rk->rk_coll == SH_C_DERIVATIONS && cur != NULL) {
		if (mg_default(m, cur->pr_val)) {
			if (m->mg_warn != NULL &&
			    !sh_node_equal(cur->pr_val, ev))
				sh_err_at(m->mg_warn, m->mg_l->sl_file,
				    &m->mg_path, "overrides %s",
				    cur->pr_val->sn_from);
			mg_set(m, coll, ek, ev);
		} else
			sh_err_at(m->mg_err, m->mg_l->sl_file, &m->mg_path,
			    "already defined in %s", cur->pr_from);
		return;
	}
	if (ev->sn_type == SH_BOOL) {
		if (cur == NULL)
			mg_set(m, coll, ek, ev);
		return;
	}
	if (ev->sn_type == SH_ARRAY && cur != NULL &&
	    cur->pr_val->sn_type == SH_ARRAY) {
		for (i = 0; i < ev->sn_arr.ar_n; i++) {
			for (was = 0; was < cur->pr_val->sn_arr.ar_n; was++) {
				if (sh_node_equal(cur->pr_val->sn_arr.ar_v[was],
				    ev->sn_arr.ar_v[i]))
					break;
			}
			if (was == cur->pr_val->sn_arr.ar_n)
				sh_arr_push(cur->pr_val,
				    sh_node_copy(ev->sn_arr.ar_v[i]));
		}
		return;
	}
	if (cur == NULL || cur->pr_val->sn_type != SH_OBJECT) {
		mg_set(m, coll, ek, ev);
		return;
	}
	for (i = 0; i < ev->sn_obj.ob_n; i++) {
		f = &ev->sn_obj.ob_v[i];
		have = sh_obj_find(cur->pr_val, f->pr_key);
		was = sh_path_push(&m->mg_path, f->pr_key);
		if (have != NULL && !mg_default(m, have->pr_val) &&
		    ((rk->rk_coll != SH_C_ROOT && rk->rk_coll != SH_C_DATA) ||
		    strcmp(f->pr_key, "in") == 0)) {
			sh_err_at(m->mg_err, m->mg_l->sl_file, &m->mg_path,
			    "already defined in %s", have->pr_val->sn_from);
		} else {
			if (have != NULL && m->mg_warn != NULL &&
			    !sh_node_equal(have->pr_val, f->pr_val))
				sh_err_at(m->mg_warn, m->mg_l->sl_file,
				    &m->mg_path, "%s overrides %s from %s",
				    mg_said(f->pr_val), mg_said(have->pr_val),
				    have->pr_val->sn_from);
			mg_set(m, cur->pr_val, f->pr_key, f->pr_val);
		}
		sh_path_pop(&m->mg_path, was);
	}
}

static void
mg_coll(struct mg *m, const struct sh_rkey *rk, const struct sh_node *v)
{
	struct sh_node *coll, yes;
	const struct sh_node *el;
	const struct sh_pair *pr;
	size_t i, was;

	coll = mg_obj(m, m->mg_r->sr_merged, rk->rk_name);
	if (v->sn_type == SH_ARRAY) {
		/* a list of names: name = true, from this layer */
		(void) memset(&yes, 0, sizeof (yes));
		yes.sn_type = SH_BOOL;
		yes.sn_bool = 1;
		yes.sn_from = m->mg_l->sl_file;
		for (i = 0; i < v->sn_arr.ar_n; i++) {
			el = v->sn_arr.ar_v[i];
			was = sh_path_push(&m->mg_path, el->sn_str);
			mg_entry(m, coll, rk, el->sn_str, &yes);
			sh_path_pop(&m->mg_path, was);
		}
		return;
	}
	for (i = 0; i < v->sn_obj.ob_n; i++) {
		pr = &v->sn_obj.ob_v[i];
		was = sh_path_push(&m->mg_path, pr->pr_key);
		mg_entry(m, coll, rk, pr->pr_key, pr->pr_val);
		sh_path_pop(&m->mg_path, was);
	}
}

/* V onto the list KEY of the merged recipe, made where it is not yet. */
static void
mg_append(struct mg *m, const char *key, struct sh_node *v)
{
	struct sh_node *list;

	if ((list = sh_obj_get(m->mg_r->sr_merged, key)) == NULL) {
		list = sh_node_new(SH_ARRAY, m->mg_l->sl_file);
		sh_obj_set(m->mg_r->sr_merged, key, list, m->mg_l->sl_file);
	}
	sh_arr_push(list, v);
}

/*
 * A piece of text (buildopts, jailconf, kernconf's lines) from this
 * layer onto the key KEY of OBJ: an object of its pieces, each keyed
 * by the file that gives it, lower files first, a file giving one.
 */
static void
mg_text(struct mg *m, struct sh_node *obj, const char *key,
    const struct sh_node *v)
{
	mg_set(m, mg_obj(m, obj, key), m->mg_l->sl_file, v);
}

/*
 * kernconf, merged as { file; lines { FILE = TEXT; ... } }: lines, a
 * heredoc, stack, a piece from each file; a string is the config they
 * are added to, given by one file of the stack, the default's being
 * overridden with a warning.
 */
static void
mg_kernconf(struct mg *m, const struct sh_node *v)
{
	struct sh_node *kc;
	const struct sh_pair *have;

	kc = mg_obj(m, m->mg_r->sr_merged, "kernconf");
	if (v->sn_block) {
		mg_text(m, kc, "lines", v);
		return;
	}
	have = sh_obj_find(kc, "file");
	if (have != NULL && !mg_default(m, have->pr_val)) {
		sh_err_at(m->mg_err, m->mg_l->sl_file, &m->mg_path,
		    "already defined in %s", have->pr_val->sn_from);
		return;
	}
	if (have != NULL && m->mg_warn != NULL &&
	    !sh_node_equal(have->pr_val, v))
		sh_err_at(m->mg_warn, m->mg_l->sl_file, &m->mg_path,
		    "%s overrides %s from %s", mg_said(v),
		    mg_said(have->pr_val), have->pr_val->sn_from);
	mg_set(m, kc, "file", v);
}

/* One layer into the merged recipe. */
static void
mg_layer(struct mg *m)
{
	const struct sh_node *tree = m->mg_l->sl_tree;
	const struct sh_rkey *rk;
	const struct sh_pair *pr, *have;
	const char *into;
	size_t i, j, was;

	for (i = 0; i < tree->sn_obj.ob_n; i++) {
		pr = &tree->sn_obj.ob_v[i];
		/*
		 * The default gives any kind's keys and shtetl.conf's
		 * settings besides; a recipe takes the keys of its kind.
		 */
		if ((rk = sh_rkey(pr->pr_key)) == NULL ||
		    (rk->rk_kinds & m->mg_r->sr_kind) == 0)
			continue;
		into = rk->rk_name;
		was = sh_path_push(&m->mg_path, rk->rk_name);
		switch (rk->rk_merge) {
		case SH_M_LAYERS:
			break;
		case SH_M_COLL:
			mg_coll(m, rk, pr->pr_val);
			break;
		case SH_M_ALL:
			/* one constraint, or a list of them */
			if (pr->pr_val->sn_type != SH_ARRAY) {
				mg_append(m, into, sh_node_copy(pr->pr_val));
				break;
			}
			for (j = 0; j < pr->pr_val->sn_arr.ar_n; j++)
				mg_append(m, into,
				    sh_node_copy(pr->pr_val->sn_arr.ar_v[j]));
			break;
		case SH_M_TEXT:
			mg_text(m, m->mg_r->sr_merged, rk->rk_name,
			    pr->pr_val);
			break;
		case SH_M_KERNCONF:
			mg_kernconf(m, pr->pr_val);
			break;
		case SH_M_AGREE:
			have = sh_obj_find(m->mg_r->sr_merged, rk->rk_name);
			if (have != NULL && mg_default(m, have->pr_val) &&
			    m->mg_warn != NULL &&
			    !sh_node_equal(have->pr_val, pr->pr_val))
				sh_err_at(m->mg_warn, m->mg_l->sl_file,
				    &m->mg_path, "%s overrides %s from %s",
				    mg_said(pr->pr_val), mg_said(have->pr_val),
				    have->pr_val->sn_from);
			if (have == NULL || mg_default(m, have->pr_val))
				mg_set(m, m->mg_r->sr_merged, rk->rk_name,
				    pr->pr_val);
			else if (!sh_node_equal(have->pr_val, pr->pr_val))
				sh_err_at(m->mg_err, m->mg_l->sl_file,
				    &m->mg_path, "%s conflicts with %s in %s",
				    mg_said(pr->pr_val), mg_said(have->pr_val),
				    have->pr_val->sn_from);
			break;
		}
		sh_path_pop(&m->mg_path, was);
	}
}

/*
 * Every ver must hold together: the ranges they
 * allow must meet. Refused, naming the two that do not.
 */
static void
ck_ver(const struct sh_recipe *r, struct sh_err *e)
{
	const struct sh_node *ver, *c, *low, *high;
	long lo, hi, maxlo, minhi;
	size_t i;

	if ((ver = sh_obj_get(r->sr_merged, "ver")) == NULL)
		return;
	maxlo = SH_VER_LOW;
	minhi = SH_VER_HIGH;
	low = high = NULL;
	for (i = 0; i < ver->sn_arr.ar_n; i++) {
		c = ver->sn_arr.ar_v[i];
		sh_ver_range(c->sn_str, &lo, &hi);
		if (lo > maxlo) {
			maxlo = lo;
			low = c;
		}
		if (hi < minhi) {
			minhi = hi;
			high = c;
		}
	}
	if (low != NULL && high != NULL && maxlo > minhi)
		sh_errf(e, "%s: ver: %s in %s conflicts with %s in %s",
		    r->sr_file, low->sn_str, low->sn_from, high->sn_str,
		    high->sn_from);
}

/* Whether the recipe REL is at zconfig's top or in one of REPOS. */
static int
ck_any(const char *root, const char *const *repos, const char *rel)
{
	char *path;
	int i, k = 0;

	for (i = -1; k != 'f' && (i < 0 || repos[i] != NULL); i++) {
		path = rs_in(i < 0 ? "" : repos[i], rel);
		k = sh_root_kind(root, path);
		free(path);
	}
	return (k == 'f');
}

/* 1 where the path A lies below the path B. */
static int
ck_below(const char *a, const char *b)
{
	size_t n = strlen(b);

	return (strncmp(a, b, n) == 0 && a[n] == '/');
}

/* Whether REQ, a merged requires, asks O for its dataset D. */
static int
ck_wants(const struct sh_node *req, const char *o, size_t olen,
    const char *d)
{
	const struct sh_node *l;
	size_t i, k;

	for (i = 0; req != NULL && i < req->sn_obj.ob_n; i++) {
		l = req->sn_obj.ob_v[i].pr_val;
		if (strlen(req->sn_obj.ob_v[i].pr_key) != olen ||
		    strncmp(req->sn_obj.ob_v[i].pr_key, o, olen) != 0 ||
		    l->sn_type != SH_ARRAY)
			continue;
		for (k = 0; k < l->sn_arr.ar_n; k++) {
			if (strcmp(l->sn_arr.ar_v[k]->sn_str, d) == 0)
				return (1);
		}
	}
	return (0);
}

/*
 * The merged data's places (plan 7.5, Q-S1): an in that names a
 * dataset requires asks for, on no entry below another entry; and no
 * entry left below a required dataset unplaced, which would sit in
 * another house's view unseen by it.
 */
static void
ck_data(const struct sh_node *merged, struct sh_err *e)
{
	const struct sh_node *data = sh_obj_get(merged, "data");
	const struct sh_node *req = sh_obj_get(merged, "requires");
	const struct sh_node *in, *l;
	const struct sh_pair *pr, *up;
	struct sh_path path;
	const char *c;
	size_t i, k, n, at;
	int placed;

	sh_path_init(&path);
	(void) sh_path_push(&path, "data");
	for (i = 0; data != NULL && i < data->sn_obj.ob_n; i++) {
		pr = &data->sn_obj.ob_v[i];
		at = sh_path_push(&path, pr->pr_key);
		in = sh_obj_get(pr->pr_val, "in");
		placed = in != NULL;
		if (in != NULL)
			(void) sh_path_push(&path, "in");
		for (k = 0; k < data->sn_obj.ob_n; k++) {
			up = &data->sn_obj.ob_v[k];
			if (!ck_below(pr->pr_key, up->pr_key))
				continue;
			if (in != NULL)
				sh_err_at(e, in->sn_from, &path,
				    "below data.%s", up->pr_key);
			placed |= sh_obj_get(up->pr_val, "in") != NULL;
		}
		if (in != NULL) {
			c = strchr(in->sn_str, ':');
			if (!ck_wants(req, in->sn_str, (size_t)(c - in->sn_str),
			    c + 1))
				sh_err_at(e, in->sn_from, &path,
				    "%s: not required", in->sn_str);
		}
		for (k = 0; !placed && req != NULL && k < req->sn_obj.ob_n;
		    k++) {
			l = req->sn_obj.ob_v[k].pr_val;
			for (n = 0; l->sn_type == SH_ARRAY &&
			    n < l->sn_arr.ar_n; n++) {
				if (ck_below(pr->pr_key,
				    l->sn_arr.ar_v[n]->sn_str)) {
					sh_err_at(e, pr->pr_from, &path,
					    "below a required dataset");
					placed = 1;
					break;
				}
			}
		}
		sh_path_pop(&path, at);
	}
}

/*
 * The checks only the merged recipe can answer: what a kind needs,
 * entries made whole across layers, and what zconfig must hold.
 */
static void
ck_merged(const struct sh_recipe *r, const char *root,
    const char *const *repos, struct sh_err *e)
{
	const struct sh_node *merged = r->sr_merged;
	const struct sh_node *v, *coll, *dir;
	const struct sh_pair *pr;
	struct sh_path path;
	enum sh_loc loc;
	char *sub, rel[1100];
	size_t i;

	sh_path_init(&path);
	if (r->sr_kind == SH_FOUNDATION &&
	    sh_obj_get(merged, "src_branch") == NULL)
		sh_errf(e, "%s: missing src_branch", r->sr_file);
	/* kernconf's file: a name is the src tree's, a path zconfig's */
	if ((v = sh_obj_get(sh_obj_get(merged, "kernconf"), "file")) !=
	    NULL && strchr(v->sn_str, '/') != NULL &&
	    rs_kind(root, r, v->sn_from, v->sn_str) != 'f') {
		(void) sh_path_push(&path, "kernconf");
		sh_err_at(e, v->sn_from, &path, "%s: no such file",
		    v->sn_str);
		sh_path_pop(&path, 0);
	}
	ck_ver(r, e);
	coll = sh_obj_get(merged, "patches");
	for (i = 0; coll != NULL && i < coll->sn_obj.ob_n; i++) {
		pr = &coll->sn_obj.ob_v[i];
		if (sh_syn_location(pr->pr_key, &loc) != NULL ||
		    loc != SH_LOC_DIR)
			continue;
		(void) sh_path_push(&path, "patches");
		(void) sh_path_push(&path, pr->pr_key);
		dir = sh_obj_get(pr->pr_val, "dir");
		if (dir != NULL) {
			(void) snprintf(rel, sizeof (rel), "%s/%s",
			    pr->pr_key, dir->sn_str);
			sub = rel;
		} else {
			sub = pr->pr_key;
		}
		if (rs_kind(root, r, pr->pr_from, sub) != 'd')
			sh_err_at(e, pr->pr_from, &path, "%s: no such "
			    "directory", sub);
		sh_path_pop(&path, 0);
	}
	coll = sh_obj_get(merged, "requires");
	for (i = 0; coll != NULL && i < coll->sn_obj.ob_n; i++) {
		pr = &coll->sn_obj.ob_v[i];
		(void) sh_path_push(&path, "requires");
		(void) sh_path_push(&path, pr->pr_key);
		(void) snprintf(rel, sizeof (rel), "containers/%s.conf",
		    pr->pr_key);
		if (strcmp(pr->pr_key, r->sr_name) == 0)
			sh_err_at(e, pr->pr_from, &path, "requires itself");
		else if (!ck_any(root, repos, rel))
			sh_err_at(e, pr->pr_from, &path, "no such container");
		sh_path_pop(&path, 0);
	}
	ck_data(merged, e);
}

int
sh_recipe_resolve(const char *root, const char *const *repos,
    const char *target, const struct sh_node *under, struct sh_recipe *r,
    struct sh_err *e, struct sh_err *w)
{
	struct ld x;
	struct mg m;
	unsigned before;
	size_t i;

	(void) memset(r, 0, sizeof (*r));
	before = e->se_count;
	if (rs_target(target, r, e) != 0 || rs_find(root, repos, r, e) != 0)
		return (-1);
	(void) memset(&x, 0, sizeof (x));
	x.ld_root = root;
	x.ld_r = r;
	x.ld_err = e;
	x.ld_default = 1;
	if (under != NULL)
		ld_under(&x, under);
	ld_load(&x, cascade_default, NULL, NULL, 1);
	x.ld_default = 0;
	ld_load(&x, r->sr_file, NULL, NULL, 0);
	if (x.ld_failed)
		return (-1);

	r->sr_merged = sh_node_new(SH_OBJECT, r->sr_file);
	(void) memset(&m, 0, sizeof (m));
	m.mg_r = r;
	m.mg_err = e;
	m.mg_warn = w;
	for (i = 0; i < r->sr_nlayers; i++) {
		m.mg_l = &r->sr_layers[i];
		sh_path_init(&m.mg_path);
		mg_layer(&m);
	}
	if (e->se_count == before)
		ck_merged(r, root, repos, e);
	return (e->se_count == before ? 0 : -1);
}

void
sh_recipe_free(struct sh_recipe *r)
{
	size_t i;

	sh_node_free(r->sr_merged);
	for (i = 0; i < r->sr_nlayers; i++) {
		sh_node_free(r->sr_layers[i].sl_tree);
		free(r->sr_layers[i].sl_file);
	}
	free(r->sr_layers);
	free(r->sr_name);
	free(r->sr_file);
	free(r->sr_root);
	(void) memset(r, 0, sizeof (*r));
}

int
sh_recipe_ver(const struct sh_recipe *r, long lo, long hi,
    const char *named, struct sh_err *e)
{
	const struct sh_node *ver, *c;
	long clo, chi;
	size_t i;

	ver = sh_obj_get(r->sr_merged, "ver");
	for (i = 0; ver != NULL && i < ver->sn_arr.ar_n; i++) {
		c = ver->sn_arr.ar_v[i];
		sh_ver_range(c->sn_str, &clo, &chi);
		if (chi < lo || clo > hi) {
			sh_errf(e, "%s: ver: %s is not %s", c->sn_from, named,
			    c->sn_str);
			return (-1);
		}
	}
	return (0);
}

int
sh_recipe_branch(const struct sh_recipe *r, const struct sh_branch *b,
    const char *named, struct sh_err *e)
{
	long v = b->br_major * SH_VER_MINORS;

	if (b->br_type == SH_BR_RELENG)
		return (sh_recipe_ver(r, v + b->br_minor, v + b->br_minor,
		    named, e));
	if (b->br_type == SH_BR_STABLE)
		return (sh_recipe_ver(r, v, v + SH_VER_MINORS - 1, named, e));
	return (0);
}
