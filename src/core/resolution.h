/*
 * zfs_rebase's resolution (zfs_rebase(8), THE GATES), the document of
 * a run's choices at its conflicts gate and the one text of the tool's
 * that shtetl reads (m5-derivations): read as the tool reads it, its
 * src/manifest.c zr_resolution_parse, and refused where that refuses
 * it, in its words, "line N: why"; a "-" answered keep, and the file
 * written back, every other byte as it was read.
 *
 * The document is the line "#rebase-resolution 5"; then #base, #from
 * and #onto, each a name and a decimal guid, #mode, strict or
 * permissive-merge, and the counts #names and #unanswered, in that
 * order, one line each, blank lines skipped; then the tree: the root
 * line "/", name lines and lines "..", each closing the directory
 * opened last, the last closing the root, and nothing after it. A name
 * line is a name, escaped as a backslash and three octal digits
 * wherever it is not printable ASCII and for "\" and "#", with a
 * trailing slash where it is a directory, which it opens; then nothing,
 * a directory that only scopes the lines below it, or "conflict N
 * CHOICE" or "drift CHOICE", CHOICE one of "-", keep, onto and from.
 * In the tree and after it a blank line and a comment, a line whose
 * first word starts with "#", are skipped; leading and trailing blanks
 * are not read, so the indentation is the writer's; the last line may
 * have no newline. The tool also holds the header's three names to its
 * manifest's, which shtetl does not read: they are written back as
 * they were.
 */

#ifndef	SH_RESOLUTION_H
#define	SH_RESOLUTION_H

#include <stddef.h>

#include "core/err.h"

/* A conflict's or a drift's line. */
struct sh_resline {
	char	*rl_path;	/* the tree's own, "/etc/pwd.db" */
	int	rl_conflict;	/* a conflict's; else a drift's */
	char	rl_choice[5];	/* "-", "keep", "onto", "from" */
	size_t	rl_at;		/* where its choice is in rs_text */
	size_t	rl_len;
};

struct sh_res {
	char			*rs_text;	/* the file, as read */
	size_t			rs_len;
	size_t			rs_at;		/* #unanswered's count */
	size_t			rs_alen;
	struct sh_resline	*rs_v;		/* in the file's order */
	size_t			rs_n;
	size_t			rs_left;	/* answered "-" */
	int			rs_kept;	/* answered by sh_res_keep */
};

/* PATH read into R: 0, or -1 said to E; R is sh_res_free's either way. */
int sh_res_read(const char *path, struct sh_res *r, struct sh_err *e);

/* R's line I, answered "-", answered keep. */
void sh_res_keep(struct sh_res *r, size_t i);

/*
 * R written over PATH, in place: the run is stopped at its gate, and a
 * crash part way is the run's abort at the next start, which takes the
 * document away with its directory (plan 7.2).
 */
int sh_res_write(const char *path, const struct sh_res *r,
    struct sh_err *e);

void sh_res_free(struct sh_res *r);

#endif	/* SH_RESOLUTION_H */
