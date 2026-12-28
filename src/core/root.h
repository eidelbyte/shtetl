/*
 * The configuration root (zconfig, plan 4): the files named
 * by their path in it. Every path handed here has passed
 * sh_syn_relpath, or is one shtetl makes itself.
 */

#ifndef	SH_ROOT_H
#define	SH_ROOT_H

/* ROOT/REL, allocated. */
char *sh_root_path(const char *root, const char *rel);

/*
 * What ROOT/REL is: 'f' a regular file, 'd' a directory, '?'
 * something else, 0 nothing (or nothing that can be looked at).
 */
int sh_root_kind(const char *root, const char *rel);

#endif	/* SH_ROOT_H */
