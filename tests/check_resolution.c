/*
 * zfs_rebase's resolution read, answered and written back,
 * src/core/resolution.c: cells E1 - E4 of tests/MATRIX.md, over
 * scratch files written as the tool writes them (zfs_rebase_tool
 * src/manifest.c, zr_resolution_write) and as a hand would spoil them.
 */

#include "check.h"
#include "core/resolution.h"

static struct cap c;

/* The version line, the header with one name unanswered. */
#define	V	"#rebase-resolution 5\n"
#define	NAMES	"#base b 1\n#from f 2\n#onto o 3\n"
#define	MODE	"#mode strict\n"
#define	COUNTS	"#names 1\n#unanswered 1\n"
#define	TREE	"/\n    etc/\n        motd conflict 1 -\n    ..\n..\n"

/* What zfs_rebase writes, seven lines and three unanswered, and more. */
#define	HEAD								\
	"#rebase-resolution 5\n"					\
	"#base fast/run/containers/T-web@s1 11\n"			\
	"\n"								\
	"#from fast/run/containers/T-web@s2 22\n"			\
	"#onto fast/run/containers/U-web 18446744073709551615\n"	\
	"#mode permissive-merge\n"					\
	"#names 7\n"
#define	ETC(a, b)							\
	"/\n"								\
	"    etc/\n"							\
	"        mail/\n"						\
	"            aliases.db conflict 2 keep\n"			\
	"        ..\n"							\
	"# a comment, in the tree\n"					\
	"        motd drift keep\n"					\
	"        pwd.db conflict 1 " a "\n"				\
	"\n"								\
	"        sp\\040d.db\tconflict\t1\t" b "  \n"			\
	"        \\043hash conflict 4 onto\n"				\
	"    ..\n"							\
	"    var/ conflict 3 -\n"					\
	"        x drift from\n"					\
	"    ..\n"							\
	"..\n"								\
	"# after the tree\n"						\
	"\n"

/* TEXT read as the scratch file r: 0, or -1 with C's words. */
static int
read_text(const char *text, struct sh_res *r)
{
	cap_reset(&c);
	return (sh_res_read(scratch_write("r", text), r, &c.c_err));
}

/* TEXT refused, "PATH: WANT", said once. */
static int
refused(const char *text, const char *want)
{
	struct sh_res r;
	char line[1200];
	int rc;

	rc = read_text(text, &r);
	sh_res_free(&r);
	(void) snprintf(line, sizeof (line), "%s: %s\n", scratch_path("r"),
	    want);
	if (rc == -1 && strcmp(cap_text(&c), line) == 0)
		return (1);
	printf("refused: %s", cap_text(&c));
	return (0);
}

/* The name line LINE, the tenth, in a document whole but for it. */
static int
name_refused(const char *line, const char *want)
{
	char text[512], why[256];

	(void) snprintf(text, sizeof (text), V NAMES MODE COUNTS
	    "/\n    etc/\n        %s\n        motd conflict 1 -\n    ..\n..\n",
	    line);
	(void) snprintf(why, sizeof (why), "line 10: %s", want);
	return (refused(text, why));
}

/* The scratch file r whole. */
static const char *
slurp(void)
{
	static char buf[4096];
	size_t n;
	FILE *f;

	CHECK((f = fopen(scratch_path("r"), "r")) != NULL);
	n = fread(buf, 1, sizeof (buf) - 1, f);
	buf[n] = '\0';
	(void) fclose(f);
	return (buf);
}

int
main(void)
{
	static const char *const paths[] = { "/etc/mail/aliases.db",
		"/etc/motd", "/etc/pwd.db", "/etc/sp d.db", "/etc/#hash",
		"/var", "/var/x" };
	static const char *const choices[] = { "keep", "keep", "-", "-",
		"onto", "-", "from" };
	static const int conflict[] = { 1, 0, 1, 1, 1, 1, 0 };
	struct sh_res r;
	char path[1100];
	size_t i;

	cap_open(&c);

	/*
	 * E1: as zfs_rebase writes it: each line its path below the root,
	 * decoded, its kind and its choice, in the file's order; a
	 * directory with a choice a line and a scope; blank lines and
	 * comments skipped where the tool skips them, blanks and tabs
	 * between the fields; a guid as large as 64 bits holds
	 */
	CHECK(read_text(HEAD "#unanswered 3\n" ETC("-", "-"), &r) == 0 &&
	    strcmp(cap_text(&c), "") == 0);
	CHECK(r.rs_n == 7 && r.rs_left == 3);
	for (i = 0; i < r.rs_n; i++)
		CHECK(strcmp(r.rs_v[i].rl_path, paths[i]) == 0 &&
		    strcmp(r.rs_v[i].rl_choice, choices[i]) == 0 &&
		    r.rs_v[i].rl_conflict == conflict[i]);
	/* E3: two answered keep: their choices and the count, nothing else */
	sh_res_keep(&r, 2);
	sh_res_keep(&r, 3);
	CHECK(r.rs_left == 1 && strcmp(r.rs_v[3].rl_choice, "keep") == 0);
	CHECK(sh_res_write(scratch_path("r"), &r, &c.c_err) == 0);
	sh_res_free(&r);
	CHECK(strcmp(slurp(), HEAD "#unanswered 1\n" ETC("keep", "keep")) ==
	    0);
	/* E1, E3: read again, and a last line with no newline kept so */
	CHECK(read_text(HEAD "#unanswered 1\n" ETC("keep", "keep"), &r) ==
	    0 && r.rs_left == 1);
	sh_res_free(&r);
	CHECK(read_text(V NAMES MODE COUNTS "/\n    etc/\n        motd "
	    "conflict 1 -\n    ..\n..", &r) == 0 && r.rs_n == 1 &&
	    strcmp(r.rs_v[0].rl_path, "/etc/motd") == 0);
	sh_res_keep(&r, 0);
	CHECK(sh_res_write(scratch_path("r"), &r, &c.c_err) == 0);
	sh_res_free(&r);
	CHECK(strcmp(slurp(), V NAMES MODE "#names 1\n#unanswered 0\n/\n"
	    "    etc/\n        motd conflict 1 keep\n    ..\n..") == 0);

	/* E2: the version line, the header, each in the tool's words */
	CHECK(refused("", "line 0: expected #rebase-resolution 5"));
	CHECK(refused("\n" V, "line 1: expected #rebase-resolution 5"));
	CHECK(refused("#rebase-manifest 5\n",
	    "line 1: expected #rebase-resolution 5"));
	CHECK(refused("#rebase-resolution 4\n", "line 1: resolution version "
	    "4 is not this tool's, which is 5"));
	CHECK(refused(V, "line 1: expected #base"));
	CHECK(refused(V "# a comment\n", "line 2: expected #base"));
	CHECK(refused(V "#from f 2\n", "line 2: expected #base"));
	CHECK(refused(V "#base\tb 1\n", "line 2: expected #base"));
	CHECK(refused(V "#base b\n", "line 2: #base wants a name and a guid"));
	CHECK(refused(V "#base  1\n", "line 2: #base wants a name and a "
	    "guid"));
	CHECK(refused(V "#base b 0x1\n", "line 2: #base wants a decimal "
	    "guid"));
	CHECK(refused(V "#base b 18446744073709551616\n",
	    "line 2: #base wants a decimal guid"));
	CHECK(refused(V "#base b 000000000000000000001\n",
	    "line 2: #base wants a decimal guid"));
	CHECK(refused(V "#base b 1\n#onto o 3\n", "line 3: expected #from"));
	CHECK(refused(V NAMES "#mode loose\n", "line 5: the mode is strict "
	    "or permissive-merge"));
	CHECK(refused(V NAMES MODE "#names x\n",
	    "line 6: #names wants a count"));
	CHECK(refused(V NAMES MODE "#names 1\n#unanswered 1234567890\n",
	    "line 7: #unanswered wants a count"));
	CHECK(refused(V NAMES MODE "#names 1\n", "line 6: expected "
	    "#unanswered"));
	/* E2: the tree's bounds */
	CHECK(refused(V NAMES MODE COUNTS, "line 7: expected the root line "
	    "\"/\""));
	CHECK(refused(V NAMES MODE COUNTS "etc/\n", "line 8: expected the "
	    "root line \"/\""));
	CHECK(refused(V NAMES MODE COUNTS "/\n    etc/\n", "line 9: end of "
	    "input inside the tree section"));
	CHECK(refused(V NAMES MODE COUNTS TREE "x\n", "line 13: nothing "
	    "follows the tree section of a resolution"));
	/* E2: a name line */
	CHECK(name_refused("/", "a name line needs a name"));
	CHECK(name_refused("a\\080 conflict 1 -", "bad escape in the name"));
	CHECK(name_refused("a\\04 conflict 1 -", "bad escape in the name"));
	CHECK(name_refused("\\400 conflict 1 -", "bad escape in the name"));
	CHECK(name_refused("a\\057b conflict 1 -",
	    "a name cannot hold a \"/\""));
	CHECK(name_refused("a\\000b conflict 1 -",
	    "a name cannot hold a \"\\000\""));
	CHECK(name_refused(". conflict 1 -", "a name cannot be \".\""));
	CHECK(name_refused("\\056\\056 conflict 1 -",
	    "a name cannot be \"..\""));
	CHECK(name_refused("passwd", "a name with no choice needs a "
	    "trailing slash"));
	CHECK(name_refused("passwd conflicts 1 -",
	    "a name is conflict or drift, not \"conflicts\""));
	CHECK(name_refused("passwd rm x",
	    "\"rm\" is an action; a resolution holds choices"));
	CHECK(name_refused("passwd conflict -",
	    "conflict wants a group number"));
	CHECK(name_refused("passwd conflict 0 -",
	    "conflict wants a group number"));
	CHECK(name_refused("passwd conflict 1", "this name has no choice"));
	CHECK(name_refused("passwd drift", "this name has no choice"));
	CHECK(name_refused("passwd conflict 1 take",
	    "\"take\" is no choice: -, keep, onto or from"));
	CHECK(name_refused("passwd drift keep x",
	    "too many fields on a name line"));
	/* E2: what only the whole file says */
	CHECK(refused(V NAMES MODE COUNTS "/\n  etc/\n    motd conflict 1 -\n"
	    "  ..\n  etc/\n  ..\n..\n", "line 12: this name is already in the "
	    "tree section"));
	CHECK(refused(V NAMES MODE COUNTS "/\n  etc/\n    motd conflict 1 -\n"
	    "    motd drift keep\n    motd drift keep\n  ..\n..\n",
	    "line 11: this name is already in the tree section"));
	CHECK(refused(V NAMES MODE "#names 2\n#unanswered 1\n" TREE,
	    "line 6: #names says 2 but the tree has 1"));
	CHECK(refused(V NAMES MODE "#names 1\n#unanswered 0\n" TREE,
	    "line 7: #unanswered says 0 but 1 of the lines are"));

	/* E4: not there, and where no file can be written */
	(void) snprintf(path, sizeof (path), "%s", scratch_path("none/r"));
	cap_reset(&c);
	CHECK(sh_res_read(path, &r, &c.c_err) == -1);
	sh_res_free(&r);
	CHECK(strncmp(cap_text(&c), path, strlen(path)) == 0 &&
	    strcmp(cap_text(&c) + strlen(path), ": No such file or "
	    "directory\n") == 0);
	CHECK(read_text(V NAMES MODE COUNTS TREE, &r) == 0);
	cap_reset(&c);
	CHECK(sh_res_write(path, &r, &c.c_err) == -1 &&
	    strcmp(cap_text(&c) + strlen(path), ": No such file or "
	    "directory\n") == 0);
	sh_res_free(&r);

	printf("check_resolution: %d checks\n", checks);
	cap_close(&c);
	scratch_clean();
	return (0);
}
