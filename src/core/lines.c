/*
 * The syntax of a recipe file: see src/core/lines.h.
 */

#include <stdio.h>
#include <string.h>

#include "core/err.h"
#include "core/lines.h"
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

static void
put(FILE *out, const struct sh_node *obj, int depth)
{
	const struct sh_pair *pr;
	size_t i;

	for (i = 0; i < obj->sn_obj.ob_n; i++) {
		pr = &obj->sn_obj.ob_v[i];
		(void) fprintf(out, "%*s%s", depth * 4, "", pr->pr_key);
		if (pr->pr_val->sn_type == SH_OBJECT) {
			(void) fputs(" {\n", out);
			put(out, pr->pr_val, depth + 1);
			(void) fprintf(out, "%*s}\n", depth * 4, "");
		} else if (pr->pr_val->sn_type == SH_STR) {
			(void) fprintf(out, ": %s\n", pr->pr_val->sn_str);
		} else {
			(void) fputc('\n', out);
		}
	}
}

void
sh_lines_write(FILE *out, const struct sh_node *obj)
{
	put(out, obj, 0);
}
