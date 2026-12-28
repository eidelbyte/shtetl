/*
 * What a recipe's file or shtetl.conf says (lines.h), as a tree: a block
 * an object, whose keys keep their order, a value a string, and a name
 * alone, which has none.
 *
 * Every node and every key carries its layer: the file it came from,
 * or "(built-in)", as a pointer the owner of the tree keeps alive. In a
 * merged tree a key's pr_from is the layer that added it and its
 * value's sn_from the layer that set it.
 */

#ifndef	SH_TREE_H
#define	SH_TREE_H

#include <stddef.h>

enum sh_type {
	SH_ALONE,
	SH_STR,
	SH_OBJECT
};

struct sh_node;

struct sh_pair {
	char		*pr_key;
	struct sh_node	*pr_val;
	const char	*pr_from;	/* the layer that added the key */
};

/* An object's keys stay in the order they were added. */
struct sh_obj {
	struct sh_pair	*ob_v;
	size_t		ob_n;
	size_t		ob_cap;
};

struct sh_node {
	enum sh_type	sn_type;
	const char	*sn_from;	/* the layer that set the value */
	union {
		char		*snu_str;	/* no NUL inside */
		struct sh_obj	snu_obj;
	} sn_u;
};

#define	sn_str	sn_u.snu_str
#define	sn_obj	sn_u.snu_obj

/*
 * Nodes are made with shtetl's allocators, which never return a
 * failure (src/core/mem.h). A value handed to
 * sh_obj_set is the tree's from then on.
 */
struct sh_node *sh_node_new(enum sh_type type, const char *from);
struct sh_node *sh_node_str(const char *s, size_t len, const char *from);
struct sh_node *sh_node_copy(const struct sh_node *n);
void sh_node_free(struct sh_node *n);
int sh_node_equal(const struct sh_node *a, const struct sh_node *b);

struct sh_pair *sh_obj_find(const struct sh_node *obj, const char *key);
struct sh_node *sh_obj_get(const struct sh_node *obj, const char *key);
void sh_obj_set(struct sh_node *obj, const char *key, struct sh_node *v,
    const char *from);

/*
 * For the paths messages name: whether KEY may stand bare in one, and
 * the escape a quoted one takes for byte C (written into BUF, at least
 * 7 bytes; NULL when C stands for itself).
 */
int sh_key_bare(const char *key);
const char *sh_escape(unsigned char c, char *buf);

#endif	/* SH_TREE_H */
