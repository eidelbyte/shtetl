/*
 * The syntax of a recipe file and of shtetl.conf
 * (sprints/sprint-3/recipe-format/README.md): three kinds of line,
 *
 *     name: words to the end of the line
 *     name {
 *     word
 *
 * a } alone on its line closing the block a { opened. A line whose
 * first character but blanks is # is a comment. Nothing is quoted or
 * escaped, and a # after a value is the value's.
 */

#ifndef	SH_LINES_H
#define	SH_LINES_H

#include <stddef.h>
#include <stdio.h>

#include "core/err.h"
#include "core/tree.h"

/* How deep blocks may nest. */
#define	SH_LINES_DEPTH	8

/*
 * BUF, LEN bytes, as a tree: a block an object, a value a string, the
 * blanks around it dropped, and a word alone true. NAME is how
 * messages and layers name the file, and must outlive the tree. NULL
 * with the first problem and its line reported to E.
 */
struct sh_node *sh_lines_parse(const char *buf, size_t len, const char *name,
    struct sh_err *e);

/* The object OBJ, of what sh_lines_parse makes, as lines it reads back. */
void sh_lines_write(FILE *out, const struct sh_node *obj);

#endif	/* SH_LINES_H */
