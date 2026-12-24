/*
 * The notifier (plan 7.4; ruled 2026-12-23, 18): at each stall, the
 * program shtetl.conf's notify.program names run with the stall's line
 * on its standard input, the site's to hand to whatever it uses to
 * reach the person.
 */

#ifndef	SH_NOTIFY_H
#define	SH_NOTIFY_H

#include "core/err.h"

/*
 * The stall of the KIND NAME, "house" or "foundation", for WHY told:
 * shtetl.conf read from zconfig at CONFIG as it is now, and, where its
 * notify.program names a program, a path in zconfig or an absolute
 * one, that program run as a job on the kqueue KQ, with no arguments,
 * its standard input the line "KIND NAME stalled WHY" as shtetl status
 * shows it, and what it writes in notify.log of LOGDIR, after a line
 * "# notify". Nothing is run where it names none. Its failure, or
 * shtetl.conf's refusal, is said to E, "notify: why"; E outlives the
 * run.
 */
void sh_notify(int kq, const char *logdir, const char *config,
    const char *kind, const char *name, const char *why, struct sh_err *e);

#endif	/* SH_NOTIFY_H */
