/*
 * zfs_rebase's resolution: see src/core/resolution.h. The reading is
 * the tool's, step for step (zfs_rebase_tool src/manifest.c: zp_readline,
 * zp_next, zp_version, zp_header and zp_named, zp_tree, zr_name_line
 * and zp_name_ok, zr_tail, zr_finish and zp_repeats; src/vis.c,
 * zr_vis_decode), so that what it would refuse is refused here, in its
 * words, before the run is taken on.
 */

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/err.h"
#include "core/mem.h"
#include "core/resolution.h"

/* A name line's path, to find a name given twice. */
struct seen {
	char	*s_path;
	size_t	s_line;
};

/* A read under way. */
struct rp {
	struct sh_res	*p_r;
	size_t		p_pos;		/* where the next line starts */
	size_t		p_line;		/* the last line read, from 1 */
	const char	*p_s;		/* what it says, trimmed */
	size_t		p_n;
	char		**p_dirs;	/* the open directories, "/" first */
	size_t		p_depth;
	struct seen	*p_seen;
	size_t		p_nseen;
	size_t		p_nline;	/* where #names is */
	size_t		p_uline;	/* and #unanswered */
	uint32_t	p_names;	/* what they say */
	uint32_t	p_unans;
	char		p_why[256];
};

static int rp_err(struct rp *p, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/* Why, "line N: ...", the line the reader must go and look at: -1. */
static int
rp_err(struct rp *p, const char *fmt, ...)
{
	char msg[192];
	va_list ap;

	va_start(ap, fmt);
	(void) vsnprintf(msg, sizeof (msg), fmt, ap);
	va_end(ap);
	(void) snprintf(p->p_why, sizeof (p->p_why), "line %zu: %s",
	    p->p_line, msg);
	return (-1);
}

/* The next line into S, N, no newline, the last needing none: 1, 0. */
static int
rp_readline(struct rp *p, const char **s, size_t *n)
{
	const struct sh_res *r = p->p_r;
	const char *nl;

	if (p->p_pos == r->rs_len)
		return (0);
	*s = r->rs_text + p->p_pos;
	nl = memchr(*s, '\n', r->rs_len - p->p_pos);
	*n = nl != NULL ? (size_t)(nl - *s) : r->rs_len - p->p_pos;
	p->p_pos += *n + (nl != NULL);
	p->p_line++;
	return (1);
}

/* S, N without its leading and trailing blanks. */
static void
rp_trim(const char **s, size_t *n)
{
	while (*n > 0 && (**s == ' ' || **s == '\t')) {
		(*s)++;
		(*n)--;
	}
	while (*n > 0 && ((*s)[*n - 1] == ' ' || (*s)[*n - 1] == '\t'))
		(*n)--;
}

/*
 * The next line that says something into P_S, P_N, blank lines
 * skipped, and comments where SKIP: 1, 0 at the end.
 */
static int
rp_next(struct rp *p, int skip)
{
	for (;;) {
		if (rp_readline(p, &p->p_s, &p->p_n) == 0)
			return (0);
		rp_trim(&p->p_s, &p->p_n);
		if (p->p_n > 0 && (!skip || *p->p_s != '#'))
			return (1);
	}
}

/* The next blank separated field of S, N from *POS into F, FL: 1, 0. */
static int
rp_field(const char *s, size_t n, size_t *pos, const char **f, size_t *fl)
{
	size_t i = *pos;

	while (i < n && (s[i] == ' ' || s[i] == '\t'))
		i++;
	if (i == n)
		return (0);
	*f = s + i;
	while (i < n && s[i] != ' ' && s[i] != '\t')
		i++;
	*fl = (size_t)(s + i - *f);
	*pos = i;
	return (1);
}

/* A count: one to nine decimal digits. 0, or -1. */
static int
rp_uint(const char *s, size_t n, uint32_t *v)
{
	size_t i;

	if (n == 0 || n > 9)
		return (-1);
	for (*v = 0, i = 0; i < n; i++) {
		if (s[i] < '0' || s[i] > '9')
			return (-1);
		*v = *v * 10 + (uint32_t)(s[i] - '0');
	}
	return (0);
}

/* KEY's "NAME GUID", the guid the last field, decimal, 64 bits. */
static int
rp_named(struct rp *p, const char *key, const char *v, size_t n)
{
	size_t cut = n, end, i;
	uint64_t g = 0, d;

	while (cut > 0 && v[cut - 1] != ' ' && v[cut - 1] != '\t')
		cut--;
	end = cut > 0 ? cut - 1 : 0;
	while (end > 0 && (v[end - 1] == ' ' || v[end - 1] == '\t'))
		end--;
	if (cut == 0 || end == 0)
		return (rp_err(p, "%s wants a name and a guid", key));
	if (n - cut > 20)
		return (rp_err(p, "%s wants a decimal guid", key));
	for (i = cut; i < n; i++) {
		d = (uint64_t)(v[i] - '0');
		if (v[i] < '0' || v[i] > '9' || g > UINT64_MAX / 10 ||
		    g * 10 > UINT64_MAX - d)
			return (rp_err(p, "%s wants a decimal guid", key));
		g = g * 10 + d;
	}
	return (0);
}

/* The version line, the file's first, and the header after it. */
static int
rp_header(struct rp *p)
{
	static const char *const keys[] = { "#base", "#from", "#onto",
		"#mode", "#names", "#unanswered" };
	static const char ver[] = "#rebase-resolution";
	struct sh_res *r = p->p_r;
	const char *s = NULL, *v;
	size_t i, k = sizeof (ver) - 1, n = 0;
	uint32_t u;

	if (rp_readline(p, &s, &n) == 1)
		rp_trim(&s, &n);
	if (n <= k || s[k] != ' ' || memcmp(s, ver, k) != 0 ||
	    rp_uint(s + k + 1, n - k - 1, &u) != 0)
		return (rp_err(p, "expected #rebase-resolution 5"));
	if (u != 5)
		return (rp_err(p, "resolution version %u is not this tool's, "
		    "which is 5", (unsigned)u));
	for (i = 0; i < sizeof (keys) / sizeof (keys[0]); i++) {
		k = strlen(keys[i]);
		if (rp_next(p, 0) == 0 || p->p_n <= k || p->p_s[k] != ' ' ||
		    memcmp(p->p_s, keys[i], k) != 0)
			return (rp_err(p, "expected %s", keys[i]));
		v = p->p_s + k + 1;
		n = p->p_n - k - 1;
		if (i < 3 && rp_named(p, keys[i], v, n) != 0)
			return (-1);
		if (i == 3 && !(n == 6 && memcmp(v, "strict", 6) == 0) &&
		    !(n == 16 && memcmp(v, "permissive-merge", 16) == 0))
			return (rp_err(p, "the mode is strict or "
			    "permissive-merge"));
		if (i == 4) {
			p->p_nline = p->p_line;
			if (rp_uint(v, n, &p->p_names) != 0)
				return (rp_err(p, "#names wants a count"));
		}
		if (i == 5) {
			p->p_uline = p->p_line;
			r->rs_at = (size_t)(v - r->rs_text);
			r->rs_alen = n;
			if (rp_uint(v, n, &p->p_unans) != 0)
				return (rp_err(p, "#unanswered wants a count"));
		}
	}
	return (0);
}

/*
 * F, FL, an escaped name, decoded into OUT, its length into *N: 0, or
 * -1 at an escape that runs off the end, holds a digit not octal or
 * names more than 0377.
 */
static int
rp_decode(const char *f, size_t fl, char *out, size_t *n)
{
	size_t i, k;
	int v;

	for (i = 0, *n = 0; i < fl; (*n)++) {
		if (f[i] != '\\') {
			out[*n] = f[i++];
			continue;
		}
		if (fl - i < 4)
			return (-1);
		for (v = 0, k = i + 1; k <= i + 3; k++) {
			if (f[k] < '0' || f[k] > '7')
				return (-1);
			v = v * 8 + (f[k] - '0');
		}
		if (v > 0377)
			return (-1);
		out[*n] = (char)v;
		i += 4;
	}
	return (0);
}

/* A name one plain component: no "/", no NUL, not "." or "..". */
static int
rp_name_ok(struct rp *p, const char *name, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		if (name[i] == '/')
			return (rp_err(p, "a name cannot hold a \"/\""));
		if (name[i] == '\0')
			return (rp_err(p, "a name cannot hold a \"\\000\""));
	}
	if (n == 1 && name[0] == '.')
		return (rp_err(p, "a name cannot be \".\""));
	if (n == 2 && name[0] == '.' && name[1] == '.')
		return (rp_err(p, "a name cannot be \"..\""));
	return (0);
}

/* PATH, a name line's, kept to find a repeat. */
static void
rp_seen(struct rp *p, const char *path)
{
	p->p_seen = sh_realloc(p->p_seen, (p->p_nseen + 1) *
	    sizeof (*p->p_seen));
	p->p_seen[p->p_nseen].s_path = sh_strdup(path);
	p->p_seen[p->p_nseen++].s_line = p->p_line;
}

/* PATH, a directory, opened. */
static void
rp_open(struct rp *p, const char *path)
{
	p->p_dirs = sh_realloc(p->p_dirs, (p->p_depth + 1) *
	    sizeof (*p->p_dirs));
	p->p_dirs[p->p_depth++] = sh_strdup(path);
}

/*
 * One name line: the name, a trailing slash a directory's, opened;
 * then nothing, a directory's that only scopes, or "conflict N CHOICE"
 * or "drift CHOICE", a line of R.
 */
static int
rp_name(struct rp *p)
{
	static const char *const acts[] = { "rm", "ln", "cp", "dup",
		"write" };
	static const char *const choices[] = { "-", "keep", "onto",
		"from" };
	struct sh_res *r = p->p_r;
	const char *f, *dir = p->p_dirs[p->p_depth - 1];
	struct sh_resline l;
	size_t fl, k, n, pos = 0;
	char *path;
	int isdir;
	uint32_t g;

	(void) rp_field(p->p_s, p->p_n, &pos, &f, &fl);
	isdir = f[fl - 1] == '/';
	fl -= isdir;
	if (fl == 0)
		return (rp_err(p, "a name line needs a name"));
	k = strlen(dir) > 1 ? strlen(dir) : 0;
	path = sh_calloc(1, k + fl + 2);
	(void) memcpy(path, dir, k);
	path[k] = '/';
	if (rp_decode(f, fl, path + k + 1, &n) != 0) {
		free(path);
		return (rp_err(p, "bad escape in the name"));
	}
	if (rp_name_ok(p, path + k + 1, n) != 0) {
		free(path);
		return (-1);
	}
	memset(&l, 0, sizeof (l));
	l.rl_path = path;
	if (rp_field(p->p_s, p->p_n, &pos, &f, &fl) == 0) {
		if (!isdir) {
			free(path);
			return (rp_err(p, "a name with no choice needs a "
			    "trailing slash"));
		}
		rp_seen(p, path);
		rp_open(p, path);
		free(path);
		return (0);
	}
	if (fl == 8 && memcmp(f, "conflict", 8) == 0) {
		l.rl_conflict = 1;
	} else if (!(fl == 5 && memcmp(f, "drift", 5) == 0)) {
		free(path);
		for (k = 0; k < sizeof (acts) / sizeof (acts[0]); k++) {
			if (strlen(acts[k]) == fl && memcmp(acts[k], f,
			    fl) == 0)
				return (rp_err(p, "\"%.*s\" is an action; a "
				    "resolution holds choices", (int)fl, f));
		}
		return (rp_err(p, "a name is conflict or drift, not \"%.*s\"",
		    (int)fl, f));
	}
	if (l.rl_conflict && (rp_field(p->p_s, p->p_n, &pos, &f, &fl) == 0 ||
	    rp_uint(f, fl, &g) != 0 || g == 0)) {
		free(path);
		return (rp_err(p, "conflict wants a group number"));
	}
	if (rp_field(p->p_s, p->p_n, &pos, &f, &fl) == 0) {
		free(path);
		return (rp_err(p, "this name has no choice"));
	}
	for (k = 0; k < sizeof (choices) / sizeof (choices[0]); k++) {
		if (strlen(choices[k]) == fl && memcmp(choices[k], f, fl) == 0)
			break;
	}
	if (k == sizeof (choices) / sizeof (choices[0])) {
		free(path);
		return (rp_err(p, "\"%.*s\" is no choice: -, keep, onto or "
		    "from", (int)fl, f));
	}
	l.rl_at = (size_t)(f - r->rs_text);
	l.rl_len = fl;
	(void) memcpy(l.rl_choice, f, fl);
	if (rp_field(p->p_s, p->p_n, &pos, &f, &fl) != 0) {
		free(path);
		return (rp_err(p, "too many fields on a name line"));
	}
	rp_seen(p, path);
	if (isdir)
		rp_open(p, path);
	r->rs_v = sh_realloc(r->rs_v, (r->rs_n + 1) * sizeof (*r->rs_v));
	r->rs_v[r->rs_n++] = l;
	r->rs_left += strcmp(l.rl_choice, "-") == 0;
	return (0);
}

/*
 * The tree: the root line, then name lines and the ".." closing each
 * open directory, until the root's; nothing after it.
 */
static int
rp_tree(struct rp *p)
{
	if (rp_next(p, 1) == 0 || p->p_n != 1 || *p->p_s != '/')
		return (rp_err(p, "expected the root line \"/\""));
	rp_open(p, "/");
	while (p->p_depth > 0) {
		if (rp_next(p, 1) == 0)
			return (rp_err(p, "end of input inside the tree "
			    "section"));
		if (p->p_n == 2 && p->p_s[0] == '.' && p->p_s[1] == '.')
			free(p->p_dirs[--p->p_depth]);
		else if (rp_name(p) != 0)
			return (-1);
	}
	if (rp_next(p, 1) != 0)
		return (rp_err(p, "nothing follows the tree section of a "
		    "resolution"));
	return (0);
}

static int
seen_cmp(const void *a, const void *b)
{
	const struct seen *x = a, *y = b;
	int c = strcmp(x->s_path, y->s_path);

	if (c != 0)
		return (c);
	return (x->s_line < y->s_line ? -1 : x->s_line > y->s_line);
}

/*
 * What only the whole file says: a name twice, blamed on the earliest
 * line that repeats one; the two counts, on the line that gave each.
 */
static int
rp_finish(struct rp *p)
{
	const struct sh_res *r = p->p_r;
	size_t bad = 0, i;

	qsort(p->p_seen, p->p_nseen, sizeof (*p->p_seen), seen_cmp);
	for (i = 1; i < p->p_nseen; i++) {
		if (strcmp(p->p_seen[i - 1].s_path, p->p_seen[i].s_path) ==
		    0 && (bad == 0 || p->p_seen[i].s_line < bad))
			bad = p->p_seen[i].s_line;
	}
	if (bad != 0) {
		p->p_line = bad;
		return (rp_err(p, "this name is already in the tree section"));
	}
	if (r->rs_n != p->p_names) {
		p->p_line = p->p_nline;
		return (rp_err(p, "#names says %u but the tree has %zu",
		    (unsigned)p->p_names, r->rs_n));
	}
	if (r->rs_left != p->p_unans) {
		p->p_line = p->p_uline;
		return (rp_err(p, "#unanswered says %u but %zu of the lines "
		    "are", (unsigned)p->p_unans, r->rs_left));
	}
	return (0);
}

int
sh_res_read(const char *path, struct sh_res *r, struct sh_err *e)
{
	struct rp p;
	char buf[8192];
	size_t i, n;
	FILE *f;
	int rc;

	memset(r, 0, sizeof (*r));
	if ((f = fopen(path, "r")) == NULL) {
		sh_errf(e, "%s: %s", path, strerror(errno));
		return (-1);
	}
	while ((n = fread(buf, 1, sizeof (buf), f)) > 0) {
		r->rs_text = sh_realloc(r->rs_text, r->rs_len + n);
		(void) memcpy(r->rs_text + r->rs_len, buf, n);
		r->rs_len += n;
	}
	rc = ferror(f) ? errno : 0;
	(void) fclose(f);
	if (rc != 0) {
		sh_errf(e, "%s: %s", path, strerror(rc));
		return (-1);
	}
	memset(&p, 0, sizeof (p));
	p.p_r = r;
	rc = rp_header(&p);
	if (rc == 0)
		rc = rp_tree(&p);
	if (rc == 0)
		rc = rp_finish(&p);
	while (p.p_depth > 0)
		free(p.p_dirs[--p.p_depth]);
	free(p.p_dirs);
	for (i = 0; i < p.p_nseen; i++)
		free(p.p_seen[i].s_path);
	free(p.p_seen);
	if (rc != 0)
		sh_errf(e, "%s: %s", path, p.p_why);
	return (rc);
}

void
sh_res_keep(struct sh_res *r, size_t i)
{
	(void) snprintf(r->rs_v[i].rl_choice, sizeof (r->rs_v[i].rl_choice),
	    "keep");
	r->rs_left--;
	r->rs_kept = 1;
}

int
sh_res_write(const char *path, const struct sh_res *r, struct sh_err *e)
{
	size_t at = 0, i;
	FILE *f;
	int bad;

	if ((f = fopen(path, "w")) == NULL) {
		sh_errf(e, "%s: %s", path, strerror(errno));
		return (-1);
	}
	/* the count, then each line's choice, in the file's order */
	if (r->rs_kept) {
		(void) fwrite(r->rs_text, 1, r->rs_at, f);
		(void) fprintf(f, "%zu", r->rs_left);
		at = r->rs_at + r->rs_alen;
	}
	for (i = 0; i < r->rs_n; i++) {
		(void) fwrite(r->rs_text + at, 1, r->rs_v[i].rl_at - at, f);
		(void) fputs(r->rs_v[i].rl_choice, f);
		at = r->rs_v[i].rl_at + r->rs_v[i].rl_len;
	}
	(void) fwrite(r->rs_text + at, 1, r->rs_len - at, f);
	bad = ferror(f);
	if (fclose(f) != 0 || bad) {
		sh_errf(e, "%s: %s", path, strerror(errno));
		return (-1);
	}
	return (0);
}

void
sh_res_free(struct sh_res *r)
{
	size_t i;

	for (i = 0; i < r->rs_n; i++)
		free(r->rs_v[i].rl_path);
	free(r->rs_v);
	free(r->rs_text);
	memset(r, 0, sizeof (*r));
}
