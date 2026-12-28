/*
 * shtetl.conf: what is about this machine, never about a recipe, in the
 * recipes' syntax (lines.h). Two layers: the built-in settings, then
 * the file, merged key by key.
 */

#ifndef	SH_SITE_H
#define	SH_SITE_H

#include <stdint.h>

#include "core/err.h"
#include "core/tree.h"

/* "shtetl.conf". */
extern const char sh_site_conf[];

struct sh_site {
	struct sh_node	*ss_merged;	/* the settings in force */
};

/*
 * The settings of the configuration root ROOT: the built-in ones,
 * and shtetl.conf over them when it is there. 0, or -1 with the
 * reasons reported to E.
 */
int sh_site_load(const char *root, struct sh_site *s, struct sh_err *e);
void sh_site_free(struct sh_site *s);

/*
 * shtetl.conf of the configuration root ROOT with the recipe repository
 * NAME under remotes.recipes, its remote REMOTE, in its place if it is
 * named there, else last (t-repo): checked as it is and as it would
 * be, written whole, shtetl.conf's own settings with its comments and
 * layout not kept (Q-T7), to shtetl.conf.new, which is
 * renamed over it. 0, or -1 with the reasons reported to E and
 * shtetl.conf as it was.
 */
int sh_site_add(const char *root, const char *name, const char *remote,
    struct sh_err *e);

/*
 * The recipe repositories remotes.recipes names, each a directory of
 * zconfig: their names, NULL-ended, in the order given. The array is
 * the caller's to free; the names are the site's.
 */
const char **sh_site_repos(const struct sh_site *s);

/* The keep of SECTION, "run" or "lake", in S's settings (plan 8.2). */
int64_t sh_site_keep(const struct sh_site *s, const char *section);

/* build.make_jobs, 0 as many as the machine has CPUs. */
long sh_site_jobs(const struct sh_site *s);

/*
 * roll.depth, the saves a house's roll replays (plan 8.2): a count in
 * *COUNT, the newest that many, 0 every one, with *SINCE 0; or, given
 * as an interval, *COUNT 0 and in *SINCE the moment it reaches back to
 * from NOW, as date(1) -v takes it back on the local calendar, a save
 * taken before it not replayed.
 */
void sh_site_depth(const struct sh_site *s, int64_t now, int64_t *count,
    int64_t *since);

/*
 * notify.program, the notifier's program (plan 7.4; ruled 2026-12-23,
 * 18): an absolute path, or a path in zconfig; NULL where none is
 * given.
 */
const char *sh_site_notify(const struct sh_site *s);

/*
 * jail.interface, the network card the containers' own addresses go on
 * (sprint 3, step 10); NULL where none is given.
 */
const char *sh_site_interface(const struct sh_site *s);

/*
 * outer.wait, the seconds shtetl waits in outer space where it cannot
 * start there before it has init reboot (m6-outer-space; ruled
 * 2026-12-24, Q-O1): 0 none, -1 for ever, so that a person can look
 * into it there.
 */
int64_t sh_site_wait(const struct sh_site *s);

/* The built-in settings alone (the caller frees them), or NULL. */
struct sh_node *sh_site_builtins(struct sh_err *e);

#endif	/* SH_SITE_H */
