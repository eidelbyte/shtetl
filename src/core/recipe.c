/*
 * A recipe of the new format: see src/core/recipe.h.
 *
 * Every layer is read and checked before anything merges, and one that
 * is refused does not stop the others from being read, so that one run
 * reports every layer's problems.
 *
 * Merging has one rule (merge): what two layers say alike is said
 * once, blocks are joined, and what they say differently is refused.
 * No layer redefines another's.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/err.h"
#include "core/lines.h"
#include "core/mem.h"
#include "core/recipe.h"
#include "core/root.h"
#include "core/shake.h"
#include "core/syntax.h"
#include "core/tree.h"

#define	F	SH_FOUNDATION
#define	C	SH_CONTAINER
#define	H	(SH_CONTAINER | SH_SYSTEM)

/* One resolution: the directories being read, for cycles. */
struct rs {
	const char		*rs_root;
	const char *const	*rs_repos;
	struct sh_rec		*rs_r;
	struct sh_err		*rs_err;
	int			rs_waits;	/* the quiz is not asked */
	int			rs_stored;	/* one stored, with answers */
	const char		*rs_stack[SH_REC_DEPTH];
	size_t			rs_depth;
};

/* One check: the file, its recipe's kind, and where in the tree. */
struct ck {
	const char	*ck_file;
	enum sh_kind	ck_kind;
	const struct rs	*ck_rs;
	struct sh_err	*ck_err;
	struct sh_path	ck_path;
};

static void ck_datasets(struct ck *x, const struct sh_node *v);
static void ck_requires(struct ck *x, const struct sh_node *v);
static void ck_derive(struct ck *x, const struct sh_node *v);
static void ck_quiz(struct ck *x, const struct sh_node *v);
static void ck_patches(struct ck *x, const struct sh_node *v);
static void ck_alone(struct ck *x, const struct sh_node *v);
static const char *syn_branch(const char *s);

/* How a key is written. */
enum form {
	WORDS,		/* one word or more */
	WORD,		/* one word */
	LIST,		/* a block, or words that stand for one */
	BLOCK		/* a block */
};

/*
 * The keys. ky_syn checks a word of a value, or the name of a block's
 * entry; ky_entry what the entry holds.
 */
static const struct key {
	const char	*ky_name;
	unsigned	ky_kinds;
	enum form	ky_form;
	const char	*ky_what;
	const char	*(*ky_syn)(const char *);
	void		(*ky_entry)(struct ck *, const struct sh_node *);
} keys[] = {
	{ "import", SH_ALLKINDS, WORDS, "path", sh_syn_relpath, NULL },
	{ "ver", SH_ALLKINDS, WORDS, "version constraint", sh_syn_ver, NULL },
	{ "branch", F, WORD, "branch", syn_branch, NULL },
	{ "kernel", F, WORD, "kernel config", sh_syn_label, NULL },
	{ "pkg", H, LIST, "package name", sh_syn_pkg, ck_alone },
	{ "datasets", F | C, LIST, "dataset path", sh_syn_dataset,
	    ck_datasets },
	{ "requires", C, LIST, "container name", sh_syn_name, ck_requires },
	{ "patches", F, LIST, "patch location", sh_syn_remote, ck_patches },
	{ "derive", H, BLOCK, "path", sh_syn_relpath, ck_derive },
	{ "quiz", H, BLOCK, "question name", sh_syn_var, ck_quiz }
};

/* What a recipe's directory holds beside its recipe file. */
static const struct part {
	const char	*pt_name;
	unsigned	pt_kinds;
	enum { ONE, FLAT, TREE } pt_form;
	int		pt_once;	/* a path given by one layer */
} parts[] = {
	{ "files", H, TREE, 1 },
	{ "setup", H, FLAT, 0 },
	{ "setup-host", H, FLAT, 0 },
	{ "derive", H, TREE, 1 },
	{ "jail.options", C, ONE, 0 },
	{ "kernel.conf", F, ONE, 0 },
	{ "src.conf", F, ONE, 0 },
	{ "patches", F, FLAT, 0 }
};

#undef	F
#undef	C
#undef	H

const char *
sh_kind_name(enum sh_kind kind)
{
	return (kind == SH_FOUNDATION ? "foundation" :
	    kind == SH_CONTAINER ? "container" : "system");
}

/* The next word of *S, allocated, *S moved past it; NULL, no more. */
static char *
word(const char **s)
{
	const char *b = *s + strspn(*s, " \t");
	size_t n = strcspn(b, " \t");
	char *w;

	*s = b + n;
	if (n == 0)
		return (NULL);
	w = sh_calloc(1, n + 1);
	(void) memcpy(w, b, n);
	return (w);
}

static const char *
syn_branch(const char *s)
{
	struct sh_branch b;

	return (sh_syn_branch(s, &b));
}

/* The answer @NAME@ at S names, its length in *N; or NULL. */
static char *
named(const char *s, const char *end, size_t *n)
{
	const char *t;
	char *name;

	if (*s != '@' || (t = memchr(s + 1, '@', (size_t)(end - s - 1))) ==
	    NULL)
		return (NULL);
	*n = (size_t)(t - s) + 1;
	name = sh_calloc(1, *n - 1);
	(void) memcpy(name, s + 1, *n - 2);
	if (sh_syn_var(name) == NULL)
		return (name);
	free(name);
	return (NULL);
}

/* Whether S waits for an answer. */
static int
waits(const char *s)
{
	const char *end = s + strlen(s);
	char *name;
	size_t n;

	for (; s < end; s++) {
		if ((name = named(s, end, &n)) != NULL) {
			free(name);
			return (1);
		}
	}
	return (0);
}

/* TEXT, freed, *LEN bytes, with each @NAME@ of GIVEN its answer. */
static char *
fill(char *text, size_t *len, const struct sh_node *given)
{
	const char *s = text, *end = text + *len;
	const struct sh_node *a;
	char *out = NULL, *name;
	size_t n, olen = 0;
	FILE *f;

	f = sh_memstream(&out, &olen);
	while (s < end) {
		if ((name = named(s, end, &n)) != NULL &&
		    (a = sh_obj_get(given, name)) != NULL) {
			(void) fputs(a->sn_str, f);
			s += n;
		} else {
			(void) fputc(*s++, f);
		}
		free(name);
	}
	(void) fclose(f);
	free(text);
	*len = olen;
	return (out);
}

static void
ck_syn(struct ck *x, const char *what, const char *s, const char *why)
{
	if (why != NULL && !(x->ck_rs->rs_waits && waits(s)))
		sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
		    "invalid %s \"%s\": %s", what, s, why);
}

static void
ck_must(struct ck *x, const char *what)
{
	sh_err_at(x->ck_err, x->ck_file, &x->ck_path, "must be %s", what);
}

/* An entry that is its name and nothing more. */
static void
ck_alone(struct ck *x, const struct sh_node *v)
{
	if (v->sn_type != SH_ALONE)
		ck_must(x, "a name alone");
}

/* One word, which SYN takes for a WHAT. */
static void
ck_word(struct ck *x, const struct sh_node *v, const char *what,
    const char *(*syn)(const char *))
{
	if (v->sn_type != SH_STR || strpbrk(v->sn_str, " \t") != NULL)
		ck_must(x, "one word");
	else
		ck_syn(x, what, v->sn_str, syn(v->sn_str));
}

/* A foundation's is seen at its own path, a container's where it says. */
static void
ck_datasets(struct ck *x, const struct sh_node *v)
{
	if (x->ck_kind == SH_FOUNDATION)
		ck_alone(x, v);
	else if (v->sn_type != SH_STR)
		ck_must(x, "a mount point");
	else
		ck_syn(x, "mount point", v->sn_str, sh_syn_mount(v->sn_str));
}

/* Each entry of the block V: its name a WHAT, and what it holds. */
static void
ck_block(struct ck *x, const struct sh_node *v, const char *what,
    const char *(*syn)(const char *),
    void (*entry)(struct ck *, const struct sh_node *))
{
	const struct sh_pair *pr;
	size_t i, was;

	for (i = 0; i < v->sn_obj.ob_n; i++) {
		pr = &v->sn_obj.ob_v[i];
		ck_syn(x, what, pr->pr_key, syn(pr->pr_key));
		was = sh_path_push(&x->ck_path, pr->pr_key);
		entry(x, pr->pr_val);
		sh_path_pop(&x->ck_path, was);
	}
}

/* Alone, or the datasets of its this container sees, each and where. */
static void
ck_requires(struct ck *x, const struct sh_node *v)
{
	if (v->sn_type == SH_STR)
		ck_must(x, "a name alone, or a block");
	else if (v->sn_type == SH_OBJECT)
		ck_block(x, v, "dataset path", sh_syn_dataset, ck_datasets);
}

/* The files made from a source, words. */
static void
ck_derive(struct ck *x, const struct sh_node *v)
{
	const char *s;
	char *w;

	if (v->sn_type != SH_STR) {
		ck_must(x, "the files made from it");
		return;
	}
	for (s = v->sn_str; (w = word(&s)) != NULL; free(w))
		ck_syn(x, "path", w, sh_syn_relpath(w));
}

/* The fields of the block V, no other than NAMES, NULL-ended. */
static int
ck_fields(struct ck *x, const struct sh_node *v, const char *const *names)
{
	size_t i, k, was;
	int ok = 1;

	for (i = 0; i < v->sn_obj.ob_n; i++) {
		for (k = 0; names[k] != NULL; k++) {
			if (strcmp(names[k], v->sn_obj.ob_v[i].pr_key) == 0)
				break;
		}
		if (names[k] != NULL)
			continue;
		was = sh_path_push(&x->ck_path, v->sn_obj.ob_v[i].pr_key);
		sh_err_at(x->ck_err, x->ck_file, &x->ck_path, "invalid key");
		sh_path_pop(&x->ck_path, was);
		ok = 0;
	}
	return (ok);
}

/*
 * A question: ask, its words, and nostore, alone, or not there; one
 * stored, its answer.
 */
static void
ck_quiz(struct ck *x, const struct sh_node *v)
{
	const char *const names[] = { "ask", "nostore",
	    x->ck_rs->rs_stored ? "answer" : NULL, NULL };
	const struct sh_node *f;

	if (v->sn_type != SH_OBJECT) {
		ck_must(x, "a block");
		return;
	}
	if (!ck_fields(x, v, names))
		return;
	if ((f = sh_obj_get(v, "ask")) == NULL || f->sn_type != SH_STR)
		sh_err_at(x->ck_err, x->ck_file, &x->ck_path, "missing ask");
	if ((f = sh_obj_get(v, "nostore")) != NULL && f->sn_type != SH_ALONE)
		sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
		    "nostore takes no value");
}

/* Alone, or the ref to fetch and the directory the patches are in. */
static void
ck_patches(struct ck *x, const struct sh_node *v)
{
	static const char *const names[] = { "ref", "dir", NULL };
	const struct sh_node *f;
	size_t was;

	if (v->sn_type == SH_STR)
		ck_must(x, "a name alone, or a block");
	if (v->sn_type != SH_OBJECT || !ck_fields(x, v, names))
		return;
	if ((f = sh_obj_get(v, "ref")) != NULL) {
		was = sh_path_push(&x->ck_path, "ref");
		if (f->sn_type != SH_STR || strpbrk(f->sn_str, " \t") != NULL)
			ck_must(x, "one word");
		sh_path_pop(&x->ck_path, was);
	}
	if ((f = sh_obj_get(v, "dir")) != NULL) {
		was = sh_path_push(&x->ck_path, "dir");
		ck_word(x, f, "path", sh_syn_relpath);
		sh_path_pop(&x->ck_path, was);
	}
}

/* The words of V as the block they stand for: each a name alone. */
static struct sh_node *
listed(struct ck *x, const struct sh_node *v)
{
	struct sh_node *o = sh_node_new(SH_OBJECT, v->sn_from), *t;
	const char *s;
	char *w;

	for (s = v->sn_str; (w = word(&s)) != NULL; free(w)) {
		if (sh_obj_find(o, w) != NULL) {
			sh_err_at(x->ck_err, x->ck_file, &x->ck_path,
			    "%s: given twice", w);
			continue;
		}
		t = sh_node_new(SH_ALONE, v->sn_from);
		sh_obj_set(o, w, t, v->sn_from);
	}
	return (o);
}

static const struct key *
key_named(const char *name)
{
	size_t i;

	for (i = 0; i < sizeof (keys) / sizeof (keys[0]); i++) {
		if (strcmp(keys[i].ky_name, name) == 0)
			return (&keys[i]);
	}
	return (NULL);
}

/*
 * One layer's TREE checked against the keys its kind of recipe takes, a
 * list written as words made the block it stands for.
 */
static void
ck_layer(const struct rs *rs, struct sh_node *tree, const char *file)
{
	const enum sh_kind kind = rs->rs_r->rc_kind;
	struct sh_err *e = rs->rs_err;
	struct ck x;
	const struct key *k;
	struct sh_pair *pr;
	struct sh_node *o;
	const char *s;
	char *w;
	size_t i;

	x.ck_file = file;
	x.ck_kind = kind;
	x.ck_rs = rs;
	x.ck_err = e;
	for (i = 0; i < tree->sn_obj.ob_n; i++) {
		pr = &tree->sn_obj.ob_v[i];
		sh_path_init(&x.ck_path);
		(void) sh_path_push(&x.ck_path, pr->pr_key);
		if ((k = key_named(pr->pr_key)) == NULL) {
			sh_err_at(e, file, &x.ck_path, "invalid key");
			continue;
		}
		if ((k->ky_kinds & kind) == 0) {
			sh_err_at(e, file, &x.ck_path,
			    "not valid in a %s's recipe", sh_kind_name(kind));
			continue;
		}
		if (k->ky_form == WORD) {
			ck_word(&x, pr->pr_val, k->ky_what, k->ky_syn);
			continue;
		}
		if (k->ky_form == WORDS) {
			if (pr->pr_val->sn_type != SH_STR) {
				ck_must(&x, "words");
				continue;
			}
			for (s = pr->pr_val->sn_str; (w = word(&s)) != NULL;
			    free(w))
				ck_syn(&x, k->ky_what, w, k->ky_syn(w));
			continue;
		}
		if (k->ky_form == LIST && pr->pr_val->sn_type == SH_STR) {
			o = listed(&x, pr->pr_val);
			sh_node_free(pr->pr_val);
			pr->pr_val = o;
		}
		if (pr->pr_val->sn_type != SH_OBJECT)
			ck_must(&x, "a block");
		else
			ck_block(&x, pr->pr_val, k->ky_what, k->ky_syn,
			    k->ky_entry);
	}
}

static int
by_name(const struct dirent **a, const struct dirent **b)
{
	return (strcmp((*a)->d_name, (*b)->d_name));
}

static int
not_dots(const struct dirent *d)
{
	return (strcmp(d->d_name, ".") != 0 && strcmp(d->d_name, "..") != 0);
}

/* Notes for people, and what an editor or a system leaves. */
static int
passed_over(const char *name)
{
	return (name[0] == '.' || strncmp(name, "README", 6) == 0);
}

/* The file REL of the part P of the layer at DIR, put in R's files. */
static void
file_add(struct rs *x, const struct part *p, const char *dir,
    const char *rel)
{
	struct sh_rec *r = x->rs_r;
	struct sh_rfile *f;
	size_t i;

	for (i = 0; p->pt_once && i < r->rc_nfiles; i++) {
		f = &r->rc_files[i];
		if (strcmp(f->rf_part, p->pt_name) == 0 &&
		    strcmp(f->rf_rel, rel) == 0) {
			sh_errf(x->rs_err, "%s/%s/%s: already in %s", dir,
			    p->pt_name, rel, f->rf_dir);
			return;
		}
	}
	r->rc_files = sh_realloc(r->rc_files,
	    (r->rc_nfiles + 1) * sizeof (*f));
	f = &r->rc_files[r->rc_nfiles++];
	f->rf_part = p->pt_name;
	f->rf_rel = sh_strdup(rel);
	f->rf_dir = dir;
}

/*
 * What is at REL, "" or a path, below the part P of the layer at DIR:
 * a file, added; or a directory, where P may hold one, walked.
 */
static void
walk(struct rs *x, const struct part *p, const char *dir, const char *rel)
{
	struct dirent **d;
	struct stat st;
	char at[1024], sub[1024];
	char *path;
	int i, n;

	(void) snprintf(at, sizeof (at), "%s/%s%s%s", dir, p->pt_name,
	    rel[0] != '\0' ? "/" : "", rel);
	path = sh_root_path(x->rs_root, at);
	n = lstat(path, &st);
	if (n != 0) {
		sh_errf(x->rs_err, "%s: %s", at, strerror(errno));
	} else if (S_ISREG(st.st_mode) && (rel[0] != '\0') ==
	    (p->pt_form != ONE)) {
		file_add(x, p, dir, rel);
	} else if (!S_ISDIR(st.st_mode) || p->pt_form == ONE ||
	    (p->pt_form == FLAT && rel[0] != '\0')) {
		sh_errf(x->rs_err, "%s: not a %s", at, p->pt_form != ONE &&
		    rel[0] == '\0' ? "directory" : "regular file");
	} else if ((n = scandir(path, &d, not_dots, by_name)) < 0) {
		sh_errf(x->rs_err, "%s: %s", at, strerror(errno));
	} else {
		for (i = 0; i < n; i++) {
			(void) snprintf(sub, sizeof (sub), "%s%s%s", rel,
			    rel[0] != '\0' ? "/" : "", d[i]->d_name);
			if (p->pt_form != FLAT || !passed_over(d[i]->d_name))
				walk(x, p, dir, sub);
			free(d[i]);
		}
		free(d);
	}
	free(path);
}

/* What the layer at DIR holds beside its recipe file. */
static void
scan(struct rs *x, const char *dir)
{
	const size_t np = sizeof (parts) / sizeof (parts[0]);
	struct dirent **d;
	const char *name;
	char *path;
	size_t k;
	int i, n;

	path = sh_root_path(x->rs_root, dir);
	if ((n = scandir(path, &d, not_dots, by_name)) < 0) {
		sh_errf(x->rs_err, "%s: %s", dir, strerror(errno));
		free(path);
		return;
	}
	for (i = 0; i < n; i++) {
		name = d[i]->d_name;
		for (k = 0; k < np && strcmp(parts[k].pt_name, name) != 0; k++)
			;
		if (k < np && (parts[k].pt_kinds & x->rs_r->rc_kind) == 0)
			sh_errf(x->rs_err, "%s/%s: not valid in a %s's recipe",
			    dir, name, sh_kind_name(x->rs_r->rc_kind));
		else if (k < np)
			walk(x, &parts[k], dir, "");
		else if (strcmp(name, "recipe") != 0 && !passed_over(name))
			sh_errf(x->rs_err, "%s/%s: not part of a recipe", dir,
			    name);
		free(d[i]);
	}
	free(d);
	free(path);
}

/* PLACE/REL, or REL where PLACE is zconfig's top, "". */
static char *
in_place(const char *place, const char *rel)
{
	return (place[0] != '\0' ? sh_root_path(place, rel) : sh_strdup(rel));
}

/* Whether DIR is a recipe: a directory of ROOT with a recipe file. */
static int
is_recipe(const char *root, const char *dir)
{
	char *file = sh_root_path(dir, "recipe");
	int k = sh_root_kind(root, file);

	free(file);
	return (k == 'f');
}

/*
 * The file NAME of ROOT, allocated, a NUL after its *LEN bytes, and in
 * *RUNS the bits of its mode that let it run; or NULL, said to E.
 */
static char *
text_of(const char *root, const char *name, size_t *len, mode_t *runs,
    struct sh_err *e)
{
	char *path = sh_root_path(root, name), *text = NULL;
	struct stat st;
	int fd;

	if ((fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)) < 0 ||
	    fstat(fd, &st) != 0) {
		sh_errf(e, "%s: %s", name, strerror(errno));
		if (fd >= 0)
			(void) close(fd);
	} else {
		*runs = st.st_mode & 0111;
		text = sh_lines_read(fd, name, len, e);
	}
	free(path);
	return (text);
}

static void load(struct rs *x, const char *place, const char *rel);

/* What the layer FILE of PLACE, whose tree is TREE, imports. */
static void
imports(struct rs *x, const char *place, const char *file,
    const struct sh_node *tree)
{
	const struct sh_node *imp = sh_obj_get(tree, "import");
	struct sh_path path;
	char buf[1024];
	const char *s;
	char *dir, *w;
	size_t i, k;

	if (imp == NULL || imp->sn_type != SH_STR)
		return;
	sh_path_init(&path);
	(void) sh_path_push(&path, "import");
	for (s = imp->sn_str; (w = word(&s)) != NULL; free(w)) {
		if (sh_syn_relpath(w) != NULL)
			continue;
		dir = in_place(place, w);
		for (i = 0; i < x->rs_depth; i++) {
			if (strcmp(x->rs_stack[i], dir) == 0)
				break;
		}
		if (i < x->rs_depth) {
			for (buf[0] = '\0'; i < x->rs_depth; i++) {
				k = strlen(buf);
				(void) snprintf(buf + k, sizeof (buf) - k,
				    "%s, ", x->rs_stack[i]);
			}
			sh_err_at(x->rs_err, file, &path,
			    "import cycle: %s%s", buf, dir);
		} else if (!is_recipe(x->rs_root, dir)) {
			sh_err_at(x->rs_err, file, &path, "%s: no such recipe",
			    dir);
		} else if (x->rs_depth == SH_REC_DEPTH) {
			sh_err_at(x->rs_err, file, &path,
			    "imports nested deeper than %d", SH_REC_DEPTH);
		} else {
			load(x, place, w);
		}
		free(dir);
	}
}

/*
 * The recipe REL of PLACE, which is there, a layer after what it
 * imports, once. One the top names in a repository is of that place.
 */
static void
load(struct rs *x, const char *place, const char *rel)
{
	struct sh_rec *r = x->rs_r;
	struct sh_rlayer l;
	size_t i, n;
	mode_t runs;
	char *text;

	l.rl_dir = in_place(place, rel);
	for (i = 0; i < r->rc_nlayers; i++) {
		if (strcmp(r->rc_layers[i].rl_dir, l.rl_dir) == 0) {
			free(l.rl_dir);
			return;
		}
	}
	for (i = 0; place[0] == '\0' && x->rs_repos[i] != NULL; i++) {
		n = strlen(x->rs_repos[i]);
		if (strncmp(rel, x->rs_repos[i], n) == 0 && rel[n] == '/')
			place = x->rs_repos[i];
	}
	l.rl_file = sh_root_path(l.rl_dir, "recipe");
	l.rl_tree = NULL;
	if ((text = text_of(x->rs_root, l.rl_file, &n, &runs,
	    x->rs_err)) != NULL) {
		if (r->rc_given != NULL)
			text = fill(text, &n, r->rc_given);
		l.rl_tree = sh_lines_parse(text, n, l.rl_file, x->rs_err);
		free(text);
	}
	if (l.rl_tree != NULL) {
		ck_layer(x, l.rl_tree, l.rl_file);
		x->rs_stack[x->rs_depth++] = l.rl_dir;
		imports(x, place, l.rl_file, l.rl_tree);
		x->rs_depth--;
	}
	r->rc_layers = sh_realloc(r->rc_layers,
	    (r->rc_nlayers + 1) * sizeof (l));
	r->rc_layers[r->rc_nlayers++] = l;
	scan(x, l.rl_dir);
}

/*
 * FROM, a block of a layer, into INTO, at PATH. What both have alike
 * is there already; a name alone gives way to a block; blocks are
 * joined; anything else that differs is refused. But a question two
 * layers ask is asked in the first one's words.
 */
static void
merge(struct sh_node *into, const struct sh_node *from, struct sh_path *path,
    struct sh_err *e)
{
	const struct sh_pair *pr;
	struct sh_pair *have;
	size_t i, was;

	for (i = 0; i < from->sn_obj.ob_n; i++) {
		pr = &from->sn_obj.ob_v[i];
		was = sh_path_push(path, pr->pr_key);
		have = sh_obj_find(into, pr->pr_key);
		if (have == NULL || (have->pr_val->sn_type == SH_ALONE &&
		    pr->pr_val->sn_type == SH_OBJECT))
			sh_obj_set(into, pr->pr_key, sh_node_copy(pr->pr_val),
			    pr->pr_from);
		else if (have->pr_val->sn_type == SH_OBJECT &&
		    pr->pr_val->sn_type == SH_OBJECT)
			merge(have->pr_val, pr->pr_val, path, e);
		else if (!sh_node_equal(have->pr_val, pr->pr_val) &&
		    !(have->pr_val->sn_type == SH_OBJECT &&
		    pr->pr_val->sn_type == SH_ALONE) &&
		    !(strncmp(path->pa_buf, "quiz.", 5) == 0 &&
		    strcmp(pr->pr_key, "ask") == 0))
			sh_err_at(e, pr->pr_from, path,
			    "already different in %s", have->pr_val->sn_from);
		sh_path_pop(path, was);
	}
}

/* A layer's ver, words, after those INTO has. */
static void
merge_ver(struct sh_node *into, const struct sh_node *ver)
{
	const struct sh_node *have = sh_obj_get(into, "ver");
	char *s;
	size_t n;

	n = (have != NULL ? strlen(have->sn_str) + 1 : 0) +
	    strlen(ver->sn_str) + 1;
	s = sh_calloc(1, n);
	(void) snprintf(s, n, "%s%s%s", have != NULL ? have->sn_str : "",
	    have != NULL ? " " : "", ver->sn_str);
	sh_obj_set(into, "ver", sh_node_str(s, n - 1, ver->sn_from),
	    ver->sn_from);
	free(s);
}

/* Every ver must hold together: the ranges they allow must meet. */
static void
ck_ver(const struct sh_rec *r, struct sh_err *e)
{
	char *low = NULL, *high = NULL, *w;
	const char *lowin = NULL, *highin = NULL, *s;
	long lo, hi, maxlo = SH_VER_LOW, minhi = SH_VER_HIGH;
	const struct sh_node *ver;
	size_t i;

	for (i = 0; i < r->rc_nlayers; i++) {
		if ((ver = sh_obj_get(r->rc_layers[i].rl_tree, "ver")) == NULL)
			continue;
		for (s = ver->sn_str; (w = word(&s)) != NULL; free(w)) {
			/* a word that waits for its answer allows any */
			if (waits(w))
				continue;
			sh_ver_range(w, &lo, &hi);
			if (lo > maxlo) {
				maxlo = lo;
				free(low);
				low = sh_strdup(w);
				lowin = ver->sn_from;
			}
			if (hi < minhi) {
				minhi = hi;
				free(high);
				high = sh_strdup(w);
				highin = ver->sn_from;
			}
		}
	}
	if (low != NULL && high != NULL && maxlo > minhi)
		sh_errf(e, "%s: ver: %s in %s conflicts with %s in %s",
		    r->rc_name, low, lowin, high, highin);
	free(low);
	free(high);
}

/*
 * The mount points of a container, its own and those it borrows: no
 * two the same. SEEN is an object of those so far, each its place.
 */
static void
ck_mounts(const struct sh_node *block, const char *of, struct sh_node *seen,
    struct sh_err *e)
{
	const struct sh_pair *pr;
	const struct sh_node *have;
	char name[1024];
	size_t i;

	for (i = 0; block->sn_type == SH_OBJECT && i < block->sn_obj.ob_n;
	    i++) {
		pr = &block->sn_obj.ob_v[i];
		(void) snprintf(name, sizeof (name), "%s.%s", of, pr->pr_key);
		if ((have = sh_obj_get(seen, pr->pr_val->sn_str)) != NULL)
			sh_errf(e, "%s: %s: %s is %s too", pr->pr_from, name,
			    pr->pr_val->sn_str, have->sn_str);
		else
			sh_obj_set(seen, pr->pr_val->sn_str, sh_node_str(name,
			    strlen(name), pr->pr_from), pr->pr_from);
	}
}

int
sh_rec_found(const char *root, const char *const *repos, const char *target)
{
	const char *place = "";
	char *at;
	size_t i = 0;
	int r;

	do {
		at = in_place(place, target);
		r = is_recipe(root, at);
		free(at);
		place = repos[i++];
	} while (!r && place != NULL);
	return (r);
}

/* What only the merged recipe can answer. */
static void
ck_merged(const struct rs *x)
{
	const struct sh_rec *r = x->rs_r;
	const struct sh_node *req = sh_obj_get(r->rc_merged, "requires");
	const struct sh_node *own = sh_obj_get(r->rc_merged, "datasets");
	const struct sh_node *derive = sh_obj_get(r->rc_merged, "derive");
	const struct sh_pair *pr;
	struct sh_node *seen;
	char name[1024];
	size_t i, k;

	if (r->rc_kind == SH_FOUNDATION) {
		if (sh_obj_get(r->rc_merged, "branch") == NULL)
			sh_errf(x->rs_err, "%s: missing branch", r->rc_name);
		if (sh_obj_get(r->rc_merged, "kernel") == NULL)
			sh_errf(x->rs_err, "%s: missing kernel", r->rc_name);
	}
	ck_ver(r, x->rs_err);
	seen = sh_node_new(SH_OBJECT, r->rc_name);
	if (r->rc_kind == SH_CONTAINER && own != NULL)
		ck_mounts(own, "datasets", seen, x->rs_err);
	for (i = 0; req != NULL && i < req->sn_obj.ob_n; i++) {
		pr = &req->sn_obj.ob_v[i];
		(void) snprintf(name, sizeof (name), "containers/%s",
		    pr->pr_key);
		if (strcmp(pr->pr_key, r->rc_name) == 0)
			sh_errf(x->rs_err, "%s: requires itself", pr->pr_from);
		else if (!sh_rec_found(x->rs_root, x->rs_repos, name))
			sh_errf(x->rs_err, "%s: requires.%s: no such container",
			    pr->pr_from, pr->pr_key);
		(void) snprintf(name, sizeof (name), "requires.%s",
		    pr->pr_key);
		ck_mounts(pr->pr_val, name, seen, x->rs_err);
	}
	sh_node_free(seen);
	/* a source and its script, neither without the other */
	for (i = 0; i < r->rc_nfiles; i++) {
		if (strcmp(r->rc_files[i].rf_part, "derive") == 0 &&
		    (derive == NULL || sh_obj_get(derive,
		    r->rc_files[i].rf_rel) == NULL))
			sh_errf(x->rs_err, "%s/derive/%s: not in derive",
			    r->rc_files[i].rf_dir, r->rc_files[i].rf_rel);
	}
	for (i = 0; derive != NULL && i < derive->sn_obj.ob_n; i++) {
		pr = &derive->sn_obj.ob_v[i];
		for (k = 0; k < r->rc_nfiles; k++) {
			if (strcmp(r->rc_files[k].rf_part, "derive") == 0 &&
			    strcmp(r->rc_files[k].rf_rel, pr->pr_key) == 0)
				break;
		}
		if (k == r->rc_nfiles)
			sh_errf(x->rs_err, "%s: derive: no derive/%s",
			    pr->pr_from, pr->pr_key);
	}
}

/* TARGET's kind and name, into R; its directory's place, or NULL. */
static const char *
target_place(const struct rs *x, const char *target)
{
	static const enum sh_kind kinds[] = { SH_FOUNDATION, SH_CONTAINER,
	    SH_SYSTEM };
	const char *place = "", *at = NULL, *why;
	char pre[32];
	char *dir;
	size_t i, n = 0;

	for (i = 0; i < sizeof (kinds) / sizeof (kinds[0]); i++) {
		n = (size_t)snprintf(pre, sizeof (pre), "%ss/",
		    sh_kind_name(kinds[i]));
		if (strncmp(target, pre, n) == 0)
			break;
	}
	if (i == sizeof (kinds) / sizeof (kinds[0])) {
		sh_errf(x->rs_err, "%s: invalid recipe: use foundations/NAME, "
		    "containers/NAME or systems/NAME", target);
		return (NULL);
	}
	x->rs_r->rc_kind = kinds[i];
	x->rs_r->rc_name = sh_strdup(target + n);
	if ((why = sh_syn_name(target + n)) != NULL) {
		sh_errf(x->rs_err, "%s: invalid recipe name: %s", target, why);
		return (NULL);
	}
	for (i = 0; place != NULL; place = x->rs_repos[i++]) {
		dir = in_place(place, target);
		if (is_recipe(x->rs_root, dir)) {
			if (at != NULL) {
				sh_errf(x->rs_err, "%s: already in %s", dir,
				    at[0] != '\0' ? at : "the top");
				free(dir);
				return (NULL);
			}
			at = place;
		}
		free(dir);
	}
	if (at == NULL)
		sh_errf(x->rs_err, "%s: no such recipe", target);
	return (at);
}

/* The layer REL of PLACE and all it imports, read and merged into R. */
static int
resolve(struct rs *x, const char *place, const char *rel)
{
	const unsigned before = x->rs_err->se_count;
	struct sh_rec *r = x->rs_r;
	const struct sh_node *tree;
	const struct sh_pair *pr;
	struct sh_path path;
	struct sh_node *one;
	size_t i, k;

	load(x, place, rel);
	if (x->rs_err->se_count != before)
		return (-1);
	r->rc_merged = sh_node_new(SH_OBJECT, r->rc_name);
	for (i = 0; i < r->rc_nlayers; i++) {
		tree = r->rc_layers[i].rl_tree;
		for (k = 0; k < tree->sn_obj.ob_n; k++) {
			pr = &tree->sn_obj.ob_v[k];
			if (strcmp(pr->pr_key, "import") == 0)
				continue;
			if (strcmp(pr->pr_key, "ver") == 0) {
				merge_ver(r->rc_merged, pr->pr_val);
				continue;
			}
			one = sh_node_new(SH_OBJECT, pr->pr_from);
			sh_obj_set(one, pr->pr_key, sh_node_copy(pr->pr_val),
			    pr->pr_from);
			sh_path_init(&path);
			merge(r->rc_merged, one, &path, x->rs_err);
			sh_node_free(one);
		}
	}
	return (x->rs_err->se_count == before ? 0 : -1);
}

/* Whether the answers are filled in in the files of PART. */
static int
filled(const char *part)
{
	return (strcmp(part, "files") == 0 ||
	    strcmp(part, "jail.options") == 0);
}

/* The quiz's answers that are not stored, looked for in TEXT, NAME's. */
static void
ck_text(const struct rs *x, const char *text, size_t len, const char *name)
{
	const struct sh_node *q = sh_obj_get(x->rs_r->rc_merged, "quiz"), *a;
	const char *s, *end = text + len;
	char *at;
	size_t n;

	for (s = text; q != NULL && s < end; s++) {
		if ((at = named(s, end, &n)) == NULL)
			continue;
		if ((a = sh_obj_get(q, at)) != NULL &&
		    sh_obj_get(a, "nostore") != NULL)
			sh_errf(x->rs_err, "%s: @%s@ is nostore: only setup "
			    "scripts take it", name, at);
		free(at);
	}
}

/*
 * The quiz of the merged recipe: before it is asked, no answer that is
 * not stored used where it would be; after, each other kept with its
 * question.
 */
static void
quiz(const struct rs *x)
{
	const struct sh_rec *r = x->rs_r;
	const struct sh_node *q = sh_obj_get(r->rc_merged, "quiz"), *a;
	const struct sh_rfile *f;
	const struct sh_pair *pr;
	char name[1024], *text;
	size_t i, len;
	mode_t runs;

	for (i = 0; q != NULL && !x->rs_waits && i < q->sn_obj.ob_n; i++) {
		pr = &q->sn_obj.ob_v[i];
		if (sh_obj_get(pr->pr_val, "nostore") == NULL &&
		    (a = sh_obj_get(r->rc_given, pr->pr_key)) != NULL)
			sh_obj_set(pr->pr_val, "answer", sh_node_copy(a),
			    pr->pr_from);
	}
	if (q == NULL || !x->rs_waits)
		return;
	for (i = 0; i < r->rc_nlayers; i++) {
		if ((text = text_of(r->rc_root, r->rc_layers[i].rl_file, &len,
		    &runs, x->rs_err)) != NULL)
			ck_text(x, text, len, r->rc_layers[i].rl_file);
		free(text);
	}
	for (i = 0; i < r->rc_nfiles; i++) {
		f = &r->rc_files[i];
		if (!filled(f->rf_part) || (text = sh_rec_text(r, f, &len,
		    &runs, x->rs_err)) == NULL)
			continue;
		(void) snprintf(name, sizeof (name), "%s/%s%s%s", f->rf_dir,
		    f->rf_part, f->rf_rel[0] != '\0' ? "/" : "", f->rf_rel);
		ck_text(x, text, len, name);
		free(text);
	}
}

int
sh_rec_resolve(const char *root, const char *const *repos,
    const char *target, const struct sh_node *given, struct sh_rec *r,
    struct sh_err *e)
{
	const unsigned before = e->se_count;
	const char *place;
	struct rs x;

	(void) memset(r, 0, sizeof (*r));
	(void) memset(&x, 0, sizeof (x));
	r->rc_root = sh_strdup(root);
	r->rc_given = given;
	x.rs_root = root;
	x.rs_repos = repos;
	x.rs_r = r;
	x.rs_err = e;
	if ((place = target_place(&x, target)) == NULL)
		return (-1);
	x.rs_waits = given == NULL && r->rc_kind != SH_FOUNDATION;
	if (resolve(&x, place, target) != 0)
		return (-1);
	ck_merged(&x);
	quiz(&x);
	return (e->se_count == before ? 0 : -1);
}

int
sh_rec_stored(const char *dir, const char *snap, const char *rel,
    enum sh_kind kind, const char *name, struct sh_rec *r,
    struct sh_err *e)
{
	static const char *const none[] = { NULL };
	char at[1024];
	struct rs x;

	(void) memset(r, 0, sizeof (*r));
	(void) memset(&x, 0, sizeof (x));
	(void) snprintf(at, sizeof (at), "%s%s%s", dir,
	    snap != NULL ? "/.zfs/snapshot/" : "", snap != NULL ? snap : "");
	r->rc_kind = kind;
	r->rc_name = sh_strdup(name);
	r->rc_root = sh_strdup(at);
	x.rs_root = r->rc_root;
	x.rs_repos = none;
	x.rs_stored = 1;
	x.rs_r = r;
	x.rs_err = e;
	if (sh_shaken_isdir(at, rel, e) != 0)
		return (-1);
	return (resolve(&x, "", rel));
}

char *
sh_rec_text(const struct sh_rec *r, const struct sh_rfile *f, size_t *len,
    mode_t *runs, struct sh_err *e)
{
	char name[1024];
	char *text;

	(void) snprintf(name, sizeof (name), "%s/%s%s%s", f->rf_dir,
	    f->rf_part, f->rf_rel[0] != '\0' ? "/" : "", f->rf_rel);
	text = text_of(r->rc_root, name, len, runs, e);
	if (text != NULL && r->rc_given != NULL && filled(f->rf_part))
		text = fill(text, len, r->rc_given);
	return (text);
}

char *
sh_rec_piece(const struct sh_rec *r, const char *part, size_t *len,
    struct sh_err *e)
{
	char *text, *all = sh_calloc(1, 1);
	size_t i, n;
	mode_t runs;

	*len = 0;
	for (i = 0; i < r->rc_nfiles; i++) {
		if (strcmp(r->rc_files[i].rf_part, part) != 0)
			continue;
		if ((text = sh_rec_text(r, &r->rc_files[i], &n, &runs,
		    e)) == NULL) {
			free(all);
			return (NULL);
		}
		all = sh_realloc(all, *len + n + 2);
		(void) memcpy(all + *len, text, n);
		*len += n;
		if (n > 0 && all[*len - 1] != '\n')
			all[(*len)++] = '\n';
		all[*len] = '\0';
		free(text);
	}
	return (all);
}

const struct sh_rfile *
sh_rec_derives(const struct sh_rec *r, const char *path)
{
	const struct sh_node *d = sh_obj_get(r->rc_merged, "derive");
	const char *s;
	char *w;
	size_t i, k;
	int is = 0;

	for (i = 0; d != NULL && i < d->sn_obj.ob_n; i++) {
		for (s = d->sn_obj.ob_v[i].pr_val->sn_str; !is &&
		    (w = word(&s)) != NULL; free(w))
			is = strcmp(w, path) == 0;
		for (k = 0; is && k < r->rc_nfiles; k++) {
			if (strcmp(r->rc_files[k].rf_part, "derive") == 0 &&
			    strcmp(r->rc_files[k].rf_rel,
			    d->sn_obj.ob_v[i].pr_key) == 0)
				return (&r->rc_files[k]);
		}
	}
	return (NULL);
}

int
sh_ver_holds(const char *vers, long lo, long hi, const char *named,
    const char *from, struct sh_err *e)
{
	long clo, chi;
	char *w;
	int r = 0;

	for (; r == 0 && vers != NULL && (w = word(&vers)) != NULL; free(w)) {
		sh_ver_range(w, &clo, &chi);
		if (chi < lo || clo > hi) {
			sh_errf(e, "%s: ver: %s is not %s", from, named, w);
			r = -1;
		}
	}
	return (r);
}

int
sh_ver_branch(const char *vers, const struct sh_branch *b,
    const char *named, const char *from, struct sh_err *e)
{
	long v = b->br_major * SH_VER_MINORS;

	if (b->br_type == SH_BR_RELENG)
		return (sh_ver_holds(vers, v + b->br_minor, v + b->br_minor,
		    named, from, e));
	if (b->br_type == SH_BR_STABLE)
		return (sh_ver_holds(vers, v, v + SH_VER_MINORS - 1, named,
		    from, e));
	return (0);
}

/* R's file I into REL of the tree at DIR; a piece, all of its part. */
static int
part_write(const struct sh_rec *r, size_t i, const char *dir,
    const char *rel, unsigned long flags, struct sh_err *e)
{
	const struct sh_rfile *f = &r->rc_files[i];
	const struct part *p = parts;
	char to[1024], num[8] = "";
	size_t k, len;
	mode_t runs = 0;
	char *text;
	int rc;

	while (strcmp(p->pt_name, f->rf_part) != 0)
		p++;
	if (p->pt_form == FLAT && r->rc_nlayers > 1) {
		for (k = 0; r->rc_layers[k].rl_dir != f->rf_dir; k++)
			;
		(void) snprintf(num, sizeof (num), "%03u-", (unsigned)k + 1);
	}
	(void) snprintf(to, sizeof (to), "%s/%s%s%s%s", rel, p->pt_name,
	    f->rf_rel[0] != '\0' ? "/" : "", num, f->rf_rel);
	text = p->pt_form == ONE ? sh_rec_piece(r, p->pt_name, &len, e) :
	    sh_rec_text(r, f, &len, &runs, e);
	if (text == NULL)
		return (-1);
	rc = sh_shaken_write(dir, to, text, len, 0444 | runs, flags, e);
	free(text);
	return (rc);
}

int
sh_rec_write(const struct sh_rec *r, const char *dir, const char *rel,
    const char *said, unsigned long flags, struct sh_err *e)
{
	char to[1024], *buf = NULL;
	size_t i, k, len = 0;
	FILE *f;
	int rc;

	f = sh_memstream(&buf, &len);
	(void) fputs(said != NULL ? said : "", f);
	sh_lines_write(f, r->rc_merged, 0);
	(void) fclose(f);
	(void) snprintf(to, sizeof (to), "%s/recipe", rel);
	rc = sh_shaken_write(dir, to, buf, len, 0444, flags, e);
	free(buf);
	for (i = 0; rc == 0 && i < r->rc_nfiles; i++) {
		/* a piece was written with the first of its part */
		for (k = 0; k < i && (r->rc_files[i].rf_rel[0] != '\0' ||
		    strcmp(r->rc_files[k].rf_part,
		    r->rc_files[i].rf_part) != 0); k++)
			;
		if (k == i)
			rc = part_write(r, i, dir, rel, flags, e);
	}
	return (rc);
}

void
sh_rec_free(struct sh_rec *r)
{
	size_t i;

	sh_node_free(r->rc_merged);
	for (i = 0; i < r->rc_nlayers; i++) {
		sh_node_free(r->rc_layers[i].rl_tree);
		free(r->rc_layers[i].rl_file);
		free(r->rc_layers[i].rl_dir);
	}
	free(r->rc_layers);
	for (i = 0; i < r->rc_nfiles; i++)
		free(r->rc_files[i].rf_rel);
	free(r->rc_files);
	free(r->rc_name);
	free(r->rc_root);
	(void) memset(r, 0, sizeof (*r));
}

void
sh_rec_show(FILE *out, const struct sh_rec *r)
{
	const struct sh_rfile *f;
	size_t i;

	(void) fprintf(out, "# %s: a %s's recipe, its imports merged\n",
	    r->rc_name, sh_kind_name(r->rc_kind));
	sh_lines_write(out, r->rc_merged, 1);
	for (i = 0; i < r->rc_nfiles; i++) {
		f = &r->rc_files[i];
		(void) fprintf(out, "# %s%s%s from %s\n", f->rf_part,
		    f->rf_rel[0] != '\0' ? "/" : "", f->rf_rel, f->rf_dir);
	}
}
