/*
 * What a recipe puts into what is made from it (sprint-3 plan, step 5),
 * as steps of a house's create or roll.
 *
 * As it is made, CM_MAKE, once: the scripts of setup-host on the host,
 * each by sh -e with the head's path in SHTETL_ROOT, the name in
 * SHTETL_NAME and the kind in SHTETL_KIND; the packages; files/ copied
 * into the head; then the scripts of setup in a chroot of the head,
 * each by /bin/sh -e. The scripts of both have the quiz's answers,
 * CM_GIVEN, by their names, in their environment. Afterwards, the
 * packages alone, installed where missing and brought up to date.
 *
 * The packages, files and setup see devfs mounted on the head's dev and
 * the house's own data through CM_VIEWS (sh_commands_views), and pkg
 * the host's resolv.conf, lent where the head has none; all are taken
 * back. Nothing of it where nothing is left to do there.
 *
 * A failure part way leaves devfs mounted; the version releases it
 * before it is unmounted (H20).
 */

#ifndef	SH_COMMANDS_H
#define	SH_COMMANDS_H

#include "core/err.h"
#include "core/jail.h"
#include "core/job.h"
#include "core/recipe.h"

struct sh_commands {
	const char		*cm_head;	/* where the head is mounted */
	const char		*cm_name;	/* the house */
	const struct sh_rec	*cm_recipe;
	const char		*cm_resolv;	/* the host's resolv.conf */
	int			cm_make;	/* it is being made */
	const struct sh_node	*cm_given;	/* the quiz's answers */
	int			cm_lent;	/* resolv.conf lent */
	const struct sh_view	*cm_views;	/* a house's own data, */
	size_t			cm_nviews;	/* seen in the chroot */
};

/*
 * CM's views mounted in the tree at CM_HEAD, steps added to J
 * (m5-own-line, plan 7.2): each one's directory made beneath the head,
 * never through a link, then mount -t nullfs from its source, -o ro
 * where it says, each before any below it; with UP 0, each unmounted,
 * the last first. Nothing where CM has none.
 */
void sh_commands_views(struct sh_job *j, struct sh_commands *cm, int up);

/*
 * The script F of R added to J as the step "PART: NAME", its text after
 * the NW words WORDS, which end in sh -e -c. 0, or -1 said to E.
 */
int sh_commands_script(struct sh_job *j, const struct sh_rec *r,
    const struct sh_rfile *f, const char *const *words, size_t nw,
    struct sh_err *e);

/*
 * CM's steps added to J; CM outlives them. 0, or -1 said to E.
 */
int sh_commands_steps(struct sh_job *j, struct sh_commands *cm,
    struct sh_err *e);

#endif	/* SH_COMMANDS_H */
