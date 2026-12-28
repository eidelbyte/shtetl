/*
 * The syntax of a recipe file: see src/core/lines.h.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/err.h"
#include "core/lines.h"
#include "core/mem.h"
#include "core/tree.h"

static int
blank(char c)
{
	return (c == ' ' || c == '\t');
}

/* Whether the N bytes at S hold a control character, but a tab. */
static int
control(const char *s, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		if (((unsigned char)s[i] < ' ' && s[i] != '\t') ||
		    s[i] == 0x7f)
			return (1);
	}
	return (0);
}

/*
 * The line S, N bytes, no blank at either end, read into OBJ: NULL, or
 * what is wrong with it. In *SUB the block it opens, else NULL.
 */
static const char *
line(struct sh_node *obj, const char *s, size_t n, const char *name,
    struct sh_node **sub)
{
	const char *v;
	struct sh_node *key, *val;
	const char *why = NULL;
	size_t k;

	*sub = NULL;
	for (k = 0; k < n && !blank(s[k]); k++)
		;
	for (v = s + k; v < s + n && blank(*v); v++)
		;
	n -= (size_t)(v - s);
	if (s[k - 1] == ':') {
		k--;
		if (n == 0)
			return ("no value");
		val = sh_node_str(v, n, name);
	} else if (n == 0) {
		val = sh_node_new(SH_BOOL, name);
		val->sn_bool = 1;
	} else if (n == 1 && *v == '{') {
		val = *sub = sh_node_new(SH_OBJECT, name);
	} else {
		return ("syntax error");
	}
	key = sh_node_str(s, k, name);
	if (k == 0 || strpbrk(key->sn_str, "{}") != NULL)
		why = "syntax error";
	else if (sh_obj_find(obj, key->sn_str) != NULL)
		why = "duplicate key";
	if (why == NULL)
		sh_obj_set(obj, key->sn_str, val, name);
	else
		sh_node_free(val);
	sh_node_free(key);
	return (why);
}

struct sh_node *
sh_lines_parse(const char *buf, size_t len, const char *name,
    struct sh_err *e)
{
	struct sh_node *in[SH_LINES_DEPTH + 1], *sub;
	const char *s, *t, *nl, *end = buf + len, *why = NULL;
	unsigned at[SH_LINES_DEPTH + 1], ln = 0;
	size_t d = 0;

	in[0] = sh_node_new(SH_OBJECT, name);
	for (s = buf; why == NULL && s < end; s = nl + 1) {
		ln++;
		if ((nl = memchr(s, '\n', (size_t)(end - s))) == NULL)
			nl = end;
		for (t = nl; s < t && blank(*s); s++)
			;
		for (; t > s && blank(t[-1]); t--)
			;
		if (control(s, (size_t)(t - s))) {
			why = "control character";
		} else if (s == t || *s == '#') {
			continue;
		} else if (t - s == 1 && *s == '}') {
			if (d == 0)
				why = "no block to close";
			else
				d--;
		} else if ((why = line(in[d], s, (size_t)(t - s), name,
		    &sub)) == NULL && sub != NULL) {
			if (d == SH_LINES_DEPTH) {
				why = "nested too deep";
			} else {
				in[++d] = sub;
				at[d] = ln;
			}
		}
	}
	if (why == NULL && d > 0) {
		ln = at[d];
		why = "block not closed";
	}
	if (why == NULL)
		return (in[0]);
	sh_errf(e, "%s:%u: %s", name, ln, why);
	sh_node_free(in[0]);
	return (NULL);
}

char *
sh_lines_read(int fd, const char *name, size_t *len, struct sh_err *e)
{
	struct stat st;
	char *buf = NULL;
	ssize_t r = 1;
	size_t got = 0;

	if (fstat(fd, &st) == -1) {
		sh_errf(e, "%s: %s", name, strerror(errno));
	} else if (!S_ISREG(st.st_mode)) {
		sh_errf(e, "%s: not a regular file", name);
	} else if (st.st_size > SH_LINES_MAX) {
		sh_errf(e, "%s: larger than %d MiB", name,
		    SH_LINES_MAX / (1024 * 1024));
	} else {
		*len = (size_t)st.st_size;
		buf = sh_calloc(1, *len + 1);
		while (got < *len && r > 0) {
			r = read(fd, buf + got, *len - got);
			if (r > 0)
				got += (size_t)r;
			else if (r == -1 && errno == EINTR)
				r = 1;
		}
		if (got < *len) {
			sh_errf(e, "%s: %s", name, r == -1 ? strerror(errno) :
			    "changed while being read");
			free(buf);
			buf = NULL;
		}
	}
	(void) close(fd);
	return (buf);
}

struct sh_node *
sh_lines_file(const char *path, const char *name, struct sh_err *e)
{
	struct sh_node *n;
	size_t len;
	char *buf;
	int fd;

	if ((fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)) == -1) {
		sh_errf(e, "%s: %s", name, strerror(errno));
		return (NULL);
	}
	if ((buf = sh_lines_read(fd, name, &len, e)) == NULL)
		return (NULL);
	n = sh_lines_parse(buf, len, name, e);
	free(buf);
	return (n);
}

/* OBJ's entries; *LAST the layer said last, LAST NULL to say none. */
static void
put(FILE *out, const struct sh_node *obj, int depth, const char **last)
{
	const struct sh_pair *pr;
	const struct sh_node *v;
	size_t i;

	for (i = 0; i < obj->sn_obj.ob_n; i++) {
		pr = &obj->sn_obj.ob_v[i];
		v = pr->pr_val;
		if (last != NULL && v->sn_type != SH_OBJECT &&
		    *last != v->sn_from) {
			(void) fprintf(out, "%*s# %s\n", depth * 4, "",
			    v->sn_from);
			*last = v->sn_from;
		}
		(void) fprintf(out, "%*s%s", depth * 4, "", pr->pr_key);
		if (v->sn_type == SH_OBJECT) {
			(void) fputs(" {\n", out);
			put(out, v, depth + 1, last);
			(void) fprintf(out, "%*s}\n", depth * 4, "");
		} else if (v->sn_type == SH_STR) {
			(void) fprintf(out, ": %s\n", v->sn_str);
		} else {
			(void) fputc('\n', out);
		}
	}
}

void
sh_lines_write(FILE *out, const struct sh_node *obj, int said)
{
	const char *last = NULL;

	put(out, obj, 0, said ? &last : NULL);
}
