/*
 * A recipe (sprints/sprint-3/recipe-format/
 * README.md): a directory, read with every recipe it imports, and
 * merged; or one stored, flattened, in what was made from it.
 */

#ifndef	SH_RECIPE_H
#define	SH_RECIPE_H

#include <sys/types.h>

#include <stddef.h>
#include <stdio.h>

#include "core/err.h"
#include "core/syntax.h"
#include "core/tree.h"

enum sh_kind {
	SH_FOUNDATION = 0x1,
	SH_CONTAINER = 0x2,
	SH_SYSTEM = 0x4
};

#define	SH_ALLKINDS	(SH_FOUNDATION | SH_CONTAINER | SH_SYSTEM)

/* "foundation", "container", "system". */
const char *sh_kind_name(enum sh_kind kind);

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
	char			*rc_root;	/* the layers are in it */
	char			*rc_name;	/* nginx */
	struct sh_rlayer	*rc_layers;
	size_t			rc_nlayers;
	struct sh_rfile		*rc_files;
	size_t			rc_nfiles;
	struct sh_node		*rc_merged;
	const struct sh_node	*rc_given;	/* the quiz's answers */
};

/*
 * TARGET, containers/nginx, into R. ROOT is zconfig: the recipe is
 * looked for at its top and in each repository of REPOS (NULL-ended),
 * a directory of it, and found in one. GIVEN is the answers to its quiz,
 * an object of them by name, which outlives R: @NAME@ is NAME's in its
 * recipe files, jail.options and files/, and one that is stored is kept
 * in the quiz, as answer. With GIVEN NULL, before they are asked, a
 * value that waits for one is not checked. An answer not stored that is
 * used anywhere but in a script is refused. An import is a recipe of the
 * place the one that imports it is in, or, from the top, of a
 * repository, REPO/common/tls. 0, or -1 with every reason reported to
 * E; sh_rec_free cleans up R either way.
 */
int sh_rec_resolve(const char *root, const char *const *repos,
    const char *target, const struct sh_node *given, struct sh_rec *r,
    struct sh_err *e);
void sh_rec_free(struct sh_rec *r);

/*
 * R flattened, as the directory REL in the tree at DIR, a recipe of its
 * own that imports nothing: its files read-only with FLAGS set
 * (sh_shaken_write), those that run keeping that. A piece several
 * layers have is one file, theirs in turn; and where there are several,
 * the scripts and the patches of each are numbered by it, 001-a.sh, so
 * that the order of their names is still the layers'. SAID, where it is
 * not NULL, is lines of comment to begin its recipe file with.
 */
int sh_rec_write(const struct sh_rec *r, const char *dir, const char *rel,
    const char *said, unsigned long flags, struct sh_err *e);

/*
 * The recipe sh_rec_write left as REL, of KIND, for NAME, read into R
 * from the snapshot SNAP of the filesystem mounted at DIR, or with SNAP
 * NULL from the tree at DIR. A link on the way or in it is refused. It
 * was checked whole when it was made, so what other recipes there are
 * is not looked at.
 */
int sh_rec_stored(const char *dir, const char *snap, const char *rel,
    enum sh_kind kind, const char *name, struct sh_rec *r,
    struct sh_err *e);

/*
 * The file F of R, allocated, a NUL after its *LEN bytes, and in *RUNS
 * the bits of its mode that let it run. NULL said to E.
 */
char *sh_rec_text(const struct sh_rec *r, const struct sh_rfile *f,
    size_t *len, mode_t *runs, struct sh_err *e);

/*
 * The pieces of R's PART, jail.options, kernel.conf or src.conf, each
 * layer's in turn, one text, allocated: "" where there is none. NULL
 * said to E.
 */
char *sh_rec_piece(const struct sh_rec *r, const char *part, size_t *len,
    struct sh_err *e);

/* The script of R that makes the file PATH from its source, or NULL. */
const struct sh_rfile *sh_rec_derives(const struct sh_rec *r,
    const char *path);

/* Whether TARGET, containers/nginx, is at ROOT's top or in one of REPOS. */
int sh_rec_found(const char *root, const char *const *repos,
    const char *target);

/*
 * Every constraint of VERS, a ver's words, or NULL, allowing some
 * version from LO to HI (major * SH_VER_MINORS + minor), those NAMED:
 * 0; or -1 with the first that does not, "FROM: ver: NAMED is not VER".
 */
int sh_ver_holds(const char *vers, long lo, long hi, const char *named,
    const char *from, struct sh_err *e);

/*
 * The same of the branch B, NAMED: a releng branch's one version, each
 * minor of a stable one's; main names no version until its checkout
 * does, and is held here.
 */
int sh_ver_branch(const char *vers, const struct sh_branch *b,
    const char *named, const char *from, struct sh_err *e);

/* R as lines, a comment naming the file each run of them comes from. */
void sh_rec_show(FILE *out, const struct sh_rec *r);

#endif	/* SH_RECIPE_H */
