/*
 * A foundation's schedule (plan 18; sprint 2's Q-T4, ruled 2026-12-25):
 * a line of the host's /etc/crontab whose command is shtetl roll F
 * --scheduled, as docs/configuration.md tells the person to write it.
 * With the recipe a version holds and zfs_rebase's resolution, the third text
 * shtetl reads (CLAUDE.md): each line read as cron(8) reads one of
 * /etc/crontab (usr.sbin/cron/lib/entry.c's load_entry, lib/env.c's
 * load_env), and its schedule shown as written, nothing computed from
 * it.
 */

#ifndef	SH_CRONTAB_H
#define	SH_CRONTAB_H

#include "core/err.h"

/*
 * Each line of the crontab FILE that rolls a foundation on a schedule,
 * in the file's order: FN with ARG, the foundation's name and its
 * schedule as written, an @ word or the five fields, a blank between
 * each. A line is read by its words, blank-separated: the schedule, the
 * user, any of cron's options -n and -q, then the command, which is
 * shtetl or a path ending in /shtetl, roll, the foundation and
 * --scheduled. A blank line, a comment, a setting (NAME = VALUE) and
 * every other command are none. Refused: "FILE: why".
 */
int sh_crontab_read(const char *file,
    void (*fn)(void *arg, const char *f, const char *when), void *arg,
    struct sh_err *e);

#endif	/* SH_CRONTAB_H */
