/*
 * The syntax of a recipe file: tests/MATRIX.md family CL, every cell
 * (CL1 - CL14).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/lines.h"
#include "core/tree.h"

static struct cap c;

/* TEXT parsed as r. */
static struct sh_node *
P(const char *text)
{
	return (sh_lines_parse(text, strlen(text), "r", &c.c_err));
}

/* TEXT refused with WANT, one message and the whole of it. */
static void
refused(const char *text, const char *want)
{
	struct sh_node *n;

	cap_reset(&c);
	n = P(text);
	if (n != NULL || strcmp(cap_text(&c), want) != 0)
		printf("\"%s\": wanted %sgot %s\n", text, want, cap_text(&c));
	CHECK(n == NULL && strcmp(cap_text(&c), want) == 0);
}

/* TEXT taken, and written back as WANT, which reads as the same tree. */
static void
back(const char *text, const char *want)
{
	struct sh_node *n, *m;
	char *buf;
	size_t len;
	FILE *f;

	cap_reset(&c);
	CHECK((n = P(text)) != NULL && c.c_err.se_count == 0);
	CHECK((f = open_memstream(&buf, &len)) != NULL);
	sh_lines_write(f, n, 0);
	CHECK(fclose(f) == 0);
	if (strcmp(buf, want) != 0)
		printf("wanted:\n%sgot:\n%s", want, buf);
	CHECK(strcmp(buf, want) == 0);
	CHECK((m = P(buf)) != NULL && sh_node_equal(n, m));
	sh_node_free(m);
	sh_node_free(n);
	free(buf);
}

/* CL1 - CL7: what is read, and what it becomes. */
static void
test_taken(void)
{
	struct sh_node *n;
	const struct sh_node *v, *w;

	/* CL1: nothing, blanks and comments: no keys */
	back("", "");
	back("\n  \t\n# a comment\n\t # another: {\n", "");
	/* CL2, CL3, CL4: each kind of line, typed, and its layer */
	cap_reset(&c);
	n = P("pkg:  nginx git \nrequires {\n\tnginx {\n\twww: /www\n}\n"
	    "db\n}\n");
	CHECK(n != NULL && n->sn_type == SH_OBJECT && n->sn_obj.ob_n == 2);
	CHECK((v = sh_obj_get(n, "pkg")) != NULL && v->sn_type == SH_STR &&
	    strcmp(v->sn_str, "nginx git") == 0 &&
	    strcmp(v->sn_from, "r") == 0);
	CHECK((v = sh_obj_get(n, "requires")) != NULL &&
	    v->sn_type == SH_OBJECT && v->sn_obj.ob_n == 2 &&
	    strcmp(v->sn_obj.ob_v[0].pr_key, "nginx") == 0);
	CHECK((w = sh_obj_get(v, "nginx")) != NULL && (w = sh_obj_get(w,
	    "www")) != NULL && strcmp(w->sn_str, "/www") == 0);
	CHECK((w = sh_obj_get(v, "db")) != NULL && w->sn_type == SH_BOOL &&
	    w->sn_bool);
	sh_node_free(n);
	/* CL5: a value is taken as it is written: # " $ \ : { and } */
	back("a: x # y\nb: \"q\" $HOME \\n\nc: d: e {\nf: }\n",
	    "a: x # y\nb: \"q\" $HOME \\n\nc: d: e {\nf: }\n");
	/* CL6: a key with a colon inside, no newline at the end */
	back("patches {\nhttps://x.org/p.git: v1\nhttps://y.org/q\n}",
	    "patches {\n    https://x.org/p.git: v1\n    https://y.org/q\n"
	    "}\n");
	/* CL7: an empty block; the order kept; one name in two blocks */
	back("b {\n}\na {\nx: 1\n}\nc {\nx: 2\n}\n",
	    "b {\n}\na {\n    x: 1\n}\nc {\n    x: 2\n}\n");
}

/* CL8 - CL14: what is refused, with its line. */
static void
test_refused(void)
{
	char deep[128];
	int i;

	refused("a: 1\nb:\n", "r:2: no value\n");
	refused("a b\n", "r:1: syntax error\n");
	refused("a { b\n", "r:1: syntax error\n");
	refused("a {}\n", "r:1: syntax error\n");
	refused("a{\n", "r:1: syntax error\n");
	refused("{\n", "r:1: syntax error\n");
	refused(": x\n", "r:1: syntax error\n");
	refused("a {\n} # end\n", "r:2: syntax error\n");
	refused("a: 1\n\na\n", "r:3: duplicate key\n");
	refused("a {\nx\nx: 1\n}\n", "r:3: duplicate key\n");
	refused("a\na {\n}\n", "r:2: duplicate key\n");
	refused("a {\n}\n}\n", "r:3: no block to close\n");
	refused("a {\nb {\n}\n", "r:1: block not closed\n");
	refused("a: 1\r\n", "r:1: control character\n");
	refused("# \x7f\n", "r:1: control character\n");
	cap_reset(&c);
	CHECK(sh_lines_parse("a\0b\n", 4, "r", &c.c_err) == NULL &&
	    strcmp(cap_text(&c), "r:1: control character\n") == 0);
	deep[0] = '\0';
	for (i = 0; i < SH_LINES_DEPTH; i++)
		(void) strcat(deep, "a {\n");
	refused(deep, "r:8: block not closed\n");
	(void) strcat(deep, "a {\n");
	refused(deep, "r:9: nested too deep\n");
}

int
main(void)
{
	cap_open(&c);
	test_taken();
	test_refused();
	cap_close(&c);
	printf("check_lines: %d checks\n", checks);
	return (0);
}
