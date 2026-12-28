/*
 * A container's jail (plan 7.3): made and removed from a block shtetl
 * writes whole at each start and never reads back, so that jail -r
 * undoes mount.devfs, which it does only for a jail its configuration
 * names (box run 1). The block holds what main's did (ruled 2026-10-14
 * on main): the path, the house's name as the hostname, rc's start and
 * stop, exec.clean, devfs with ruleset 4, the host's network
 * inherited, then the house's jail.options. The jail's name is the
 * house's, so jexec H and pkg -j H reach it.
 */

#ifndef	SH_JAIL_H
#define	SH_JAIL_H

#include <stddef.h>

#include "core/err.h"
#include "core/job.h"

/*
 * A nullfs view the jail's block names (m5-own-line, plan 7.3): the
 * host's directory SRC seen at REL below the jail's root, read-only
 * where RO.
 */
struct sh_view {
	const char	*v_src;
	const char	*v_rel;
	int		v_ro;
};

/*
 * The block of the jail NAME, its root at PATH, written whole to FILE,
 * replacing what is there: CARD, where not NULL, the interface jail(8)
 * puts the jail's own addresses on while it runs, where it has any;
 * OPTIONS, the recipe's jail.options, after the fixed lines, each line
 * a tab in, blank ones left out. Then the N VIEWS, in their order, each
 * before any below it, a `mount +=` line each, which jail -c mounts and
 * jail -r unmounts; after the options, so that its `mount =` cannot
 * drop them. Refused: "FILE: why".
 */
int sh_jail_write(const char *file, const char *name, const char *path,
    const char *card, const char *options, const struct sh_view *views,
    size_t n, struct sh_err *e);

/*
 * A step of J, a child named jail: jail -f FILE -c NAME where jls -j
 * NAME does not find it running, one that runs already left as it is, so
 * that a start after a crash is a first start; or, where it is found
 * running, jail -f FILE -r NAME, so that stopping one that is not, its
 * start having failed or a hand having removed it, is done already
 * rather than refused (m5-roll).
 */
void sh_jail_start(struct sh_job *j, const char *file, const char *name);
void sh_jail_stop(struct sh_job *j, const char *file, const char *name);

/*
 * A step of J, a child named mount: where jls -j NAME finds the jail
 * running, the view SRC mounted read-only at DST, a path below its
 * root, so that it sees the view at once (Q-N3 (b), plan 7.5); where
 * it does not, nothing, its next start mounting what its block names.
 */
void sh_jail_mount(struct sh_job *j, const char *name, const char *src,
    const char *dst);

/*
 * The directory each of the N VIEWS, sorted by path, is mounted on,
 * made where it is missing, never through a link (sh_shaken_mkdir):
 * in the source of the nearest view before it that holds its path, the
 * directory that view shows there (m5-nest, plan 7.5), or, where none
 * does, beneath ROOT. Refused as sh_shaken_mkdir refuses.
 */
int sh_views_dirs(const char *root, const struct sh_view *views, size_t n,
    struct sh_err *e);

#endif	/* SH_JAIL_H */
