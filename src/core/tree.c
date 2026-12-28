/*
 * The tree: nodes, ordered objects, copies and equality.
 * Objects are small (a recipe has a dozen keys, a collection a few
 * dozen), so a key is found by a walk, and order costs nothing.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/mem.h"
#include "core/tree.h"

#define	TREE_CAP_MIN	8

struct sh_node *
sh_node_new(enum sh_type type, const char *from)
{
	struct sh_node *n;

	n = sh_calloc(1, sizeof (*n));
	n->sn_type = type;
	n->sn_from = from;
	return (n);
}

struct sh_node *
sh_node_str(const char *s, size_t len, const char *from)
{
	struct sh_node *n;

	n = sh_node_new(SH_STR, from);
	n->sn_str = sh_calloc(1, len + 1);
	(void) memcpy(n->sn_str, s, len);
	return (n);
}

void
sh_node_free(struct sh_node *n)
{
	size_t i;

	if (n == NULL)
		return;
	switch (n->sn_type) {
	case SH_STR:
		free(n->sn_str);
		break;
	case SH_OBJECT:
		for (i = 0; i < n->sn_obj.ob_n; i++) {
			free(n->sn_obj.ob_v[i].pr_key);
			sh_node_free(n->sn_obj.ob_v[i].pr_val);
		}
		free(n->sn_obj.ob_v);
		break;
	default:
		break;
	}
	free(n);
}

struct sh_node *
sh_node_copy(const struct sh_node *n)
{
	struct sh_node *c;
	const struct sh_pair *pr;
	size_t i;

	if (n->sn_type == SH_STR)
		return (sh_node_str(n->sn_str, strlen(n->sn_str), n->sn_from));
	c = sh_node_new(n->sn_type, n->sn_from);
	for (i = 0; n->sn_type == SH_OBJECT && i < n->sn_obj.ob_n; i++) {
		pr = &n->sn_obj.ob_v[i];
		sh_obj_set(c, pr->pr_key, sh_node_copy(pr->pr_val),
		    pr->pr_from);
	}
	return (c);
}

int
sh_node_equal(const struct sh_node *a, const struct sh_node *b)
{
	size_t i;

	if (a->sn_type != b->sn_type)
		return (0);
	if (a->sn_type == SH_STR)
		return (strcmp(a->sn_str, b->sn_str) == 0);
	if (a->sn_type == SH_ALONE)
		return (1);
	if (a->sn_obj.ob_n != b->sn_obj.ob_n)
		return (0);
	for (i = 0; i < a->sn_obj.ob_n; i++) {
		if (strcmp(a->sn_obj.ob_v[i].pr_key,
		    b->sn_obj.ob_v[i].pr_key) != 0 ||
		    !sh_node_equal(a->sn_obj.ob_v[i].pr_val,
		    b->sn_obj.ob_v[i].pr_val))
			return (0);
	}
	return (1);
}

/* Room for one more of SIZE bytes in V, which holds N of *CAP. */
static void *
tree_grow(void *v, size_t *cap, size_t n, size_t size)
{
	if (n < *cap)
		return (v);
	*cap = *cap < TREE_CAP_MIN ? TREE_CAP_MIN : *cap * 2;
	return (sh_realloc(v, *cap * size));
}


struct sh_pair *
sh_obj_find(const struct sh_node *obj, const char *key)
{
	size_t i;

	if (obj == NULL || obj->sn_type != SH_OBJECT)
		return (NULL);
	for (i = 0; i < obj->sn_obj.ob_n; i++) {
		if (strcmp(obj->sn_obj.ob_v[i].pr_key, key) == 0)
			return (&obj->sn_obj.ob_v[i]);
	}
	return (NULL);
}

struct sh_node *
sh_obj_get(const struct sh_node *obj, const char *key)
{
	struct sh_pair *pr;

	pr = sh_obj_find(obj, key);
	return (pr != NULL ? pr->pr_val : NULL);
}

/*
 * KEY = V. A key already there keeps its place and the layer that
 * added it, and its old value is freed; a new key goes last, added by
 * FROM.
 */
void
sh_obj_set(struct sh_node *obj, const char *key, struct sh_node *v,
    const char *from)
{
	struct sh_obj *o = &obj->sn_obj;
	struct sh_pair *pr;

	if ((pr = sh_obj_find(obj, key)) != NULL) {
		sh_node_free(pr->pr_val);
		pr->pr_val = v;
		return;
	}
	o->ob_v = tree_grow(o->ob_v, &o->ob_cap, o->ob_n, sizeof (*o->ob_v));
	pr = &o->ob_v[o->ob_n++];
	pr->pr_key = sh_strdup(key);
	pr->pr_val = v;
	pr->pr_from = from;
}



/* A bare key: a letter, then letters, digits, '_' and '-'. */
int
sh_key_bare(const char *key)
{
	const char *k;

	if (!((*key >= 'a' && *key <= 'z') || (*key >= 'A' && *key <= 'Z')))
		return (0);
	for (k = key + 1; *k != '\0'; k++) {
		if (!((*k >= 'a' && *k <= 'z') || (*k >= 'A' && *k <= 'Z') ||
		    (*k >= '0' && *k <= '9') || *k == '_' || *k == '-'))
			return (0);
	}
	return (1);
}

/* The JSON escapes. Bytes from 0x80 up stand for themselves. */
const char *
sh_escape(unsigned char c, char *buf)
{
	switch (c) {
	case '"':
		return ("\\\"");
	case '\\':
		return ("\\\\");
	case '\n':
		return ("\\n");
	case '\t':
		return ("\\t");
	case '\r':
		return ("\\r");
	case '\b':
		return ("\\b");
	case '\f':
		return ("\\f");
	default:
		break;
	}
	if (c < 0x20 || c == 0x7f) {
		(void) snprintf(buf, 7, "\\u%04x", (unsigned)c);
		return (buf);
	}
	return (NULL);
}
