/*
 * show: a merged recipe, or the site settings, printed as UCL
 * that parses back to the same keys, values and order, each value
 * with a comment naming its layer; or one file's own settings, with
 * none.
 */

#ifndef	SH_SHOW_H
#define	SH_SHOW_H

#include <stdio.h>

#include "core/cascade.h"
#include "core/site.h"
#include "core/tree.h"

void sh_show_recipe(FILE *out, const struct sh_recipe *r);
void sh_show_site(FILE *out, const struct sh_site *s);

/*
 * CONF, one file's own tree, printed whole as UCL that parses back to
 * it, with no layer's comment: the file shtetl repo writes again
 * (Q-T7).
 */
void sh_show_conf(FILE *out, const struct sh_node *conf);

/*
 * shtetl show [RECIPE] over the configuration root ROOT: RECIPE merged,
 * or with none the site's settings, on OUT; refusals and warnings on
 * ERR. The exit status.
 */
int sh_show(const char *root, const char *recipe, FILE *out, FILE *err);

#endif	/* SH_SHOW_H */
