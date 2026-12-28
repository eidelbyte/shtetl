/*
 * A recipe of the new format (sprints/sprint-3/recipe-format/
 * README.md): a directory, read with every recipe it imports, and
 * merged. It takes the place of cascade.h and schema.h once what is
 * made reads it.
 */

#ifndef	SH_RECIPE_H
#define	SH_RECIPE_H

#include <stddef.h>
#include <stdio.h>

#include "core/err.h"
#include "core/schema.h"
#include "core/tree.h"

/* How deep imports may nest. */
#define	SH_REC_DEPTH	16

/* One directory: its own recipe file. */
struct sh_rlayer {
	char		*rl_dir;	/* web/common/tls */
	char		*rl_file;	/* web/common/tls/recipe */
	struct sh_node	*rl_tree;
};

/* One file beside a recipe file. */
struct sh_rfile {
	const char	*rf_part;	/* files, setup, jail.options, ... */
	char		*rf_rel;	/* its path below that, or "" */
	const char	*rf_dir;	/* the layer's rl_dir */
};

/*
 * The layers come in merge order, each after what it imports, the
 * recipe itself last; the files in the layers' order, a part's in the
 * order of their names. In rc_merged a list is an object of its names,
 * each true, and ver is every constraint, words of one string; a
 * value's sn_from is the rl_file that gave it.
 */
struct sh_rec {
	enum sh_kind		rc_kind;
	char			*rc_name;	/* nginx */
	struct sh_rlayer	*rc_layers;
	size_t			rc_nlayers;
	struct sh_rfile		*rc_files;
	size_t			rc_nfiles;
	struct sh_node		*rc_merged;
};

/*
 * TARGET, containers/nginx, into R. ROOT is zconfig: the recipe is
 * looked for at its top and in each repository of REPOS (NULL-ended),
 * a directory of it, and found in one. An import is a recipe of the
 * place the one that imports it is in, or, from the top, of a
 * repository, REPO/common/tls. 0, or -1 with every reason reported to
 * E; sh_rec_free cleans up R either way.
 */
int sh_rec_resolve(const char *root, const char *const *repos,
    const char *target, struct sh_rec *r, struct sh_err *e);
void sh_rec_free(struct sh_rec *r);

/* R as lines, a comment naming the file each run of them comes from. */
void sh_rec_show(FILE *out, const struct sh_rec *r);

#endif	/* SH_RECIPE_H */
