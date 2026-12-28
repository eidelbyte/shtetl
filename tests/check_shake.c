/*
 * Files written into a tree, src/core/shake.c: family I of
 * tests/MATRIX.md, in a scratch tree.
 * The flag is nodump, which a user may set on the mac and on ZFS;
 * schg, which only root may, is the box's (tests/box/shake.c).
 */

#include <sys/stat.h>

#include "check.h"
#include "core/shake.h"

#define	RECIPE	SH_SHAKEN_HOUSE "/recipe"

static struct cap c;
static char tree[1024];

static const char text[] = "pkg {\n    nginx\n}\n";

/* The tree TREE/NAME, made empty. */
static const char *
mktree(const char *name)
{
	(void) snprintf(tree, sizeof (tree), "%s", scratch_path(name));
	CHECK(mkdir(tree, 0755) == 0);
	return (tree);
}

/* TREE/REL, as a path. */
static const char *
in(const char *rel)
{
	static char buf[2048];

	(void) snprintf(buf, sizeof (buf), "%s/%s", tree, rel);
	return (buf);
}

/* The file PATH holds WANT. */
static int
holds(const char *path, const char *want)
{
	char buf[256];
	FILE *f;
	size_t n;

	if ((f = fopen(path, "r")) == NULL)
		return (0);
	n = fread(buf, 1, sizeof (buf) - 1, f);
	(void) fclose(f);
	buf[n] = '\0';
	return (strcmp(buf, want) == 0);
}

static int
write_it(const char *rel)
{
	cap_reset(&c);
	return (sh_shaken_write(tree, rel, text, sizeof (text) - 1, 0444,
	    UF_NODUMP, &c.c_err));
}

int
main(void)
{
	struct stat st;

	cap_open(&c);

	/* I1: written into a tree with nothing on the way */
	mktree("t1");
	CHECK(write_it(RECIPE) == 0);
	CHECK(holds(in(RECIPE), text));
	CHECK(lstat(in(RECIPE), &st) == 0 && S_ISREG(st.st_mode) &&
	    (st.st_mode & 07777) == 0444 && (st.st_flags & UF_NODUMP) != 0);
	CHECK(lstat(in("var/db/shtetl"), &st) == 0 &&
	    (st.st_mode & 07777) == 0755);

	/* I2: written again: the file replaced, its flags put back on */
	CHECK(sh_shaken_write(tree, RECIPE, "ver: 15\n", 8, 0444,
	    UF_NODUMP, &c.c_err) == 0);
	CHECK(holds(in(RECIPE), "ver: 15\n"));
	CHECK(lstat(in(RECIPE), &st) == 0 &&
	    (st.st_flags & UF_NODUMP) != 0);

	/* I3: a link on the way: refused, nothing written through it */
	mktree("t3");
	CHECK(mkdir(in("var"), 0755) == 0);
	CHECK(mkdir(in("elsewhere"), 0755) == 0);
	CHECK(symlink(in("elsewhere"), in("var/db")) == 0);
	CHECK(write_it(RECIPE) == -1);
	CHECK(cap_has(&c, "var/db: a link"));
	CHECK(lstat(in("elsewhere/shtetl"), &st) != 0);

	/* I4: a link at the file's place: replaced, its target untouched */
	mktree("t4");
	CHECK(write_it("var/db/shtetl/house/x") == 0);
	(void) scratch_write("target", "theirs\n");
	CHECK(symlink(scratch_path("target"), in(RECIPE)) == 0);
	CHECK(write_it(RECIPE) == 0);
	CHECK(lstat(in(RECIPE), &st) == 0 && S_ISREG(st.st_mode));
	CHECK(holds(in(RECIPE), text));
	CHECK(holds(scratch_path("target"), "theirs\n"));

	/* I16: a view's directory (m5-own-line): made, a link refused */
	mktree("t16");
	cap_reset(&c);
	CHECK(sh_shaken_mkdir(tree, "var/db/x", &c.c_err) == 0);
	CHECK(lstat(in("var/db/x"), &st) == 0 && S_ISDIR(st.st_mode) &&
	    (st.st_mode & 07777) == 0755);
	CHECK(sh_shaken_mkdir(tree, "var/db/x", &c.c_err) == 0);
	CHECK(mkdir(in("elsewhere"), 0755) == 0);
	CHECK(symlink(in("elsewhere"), in("www")) == 0);
	CHECK(sh_shaken_mkdir(tree, "www", &c.c_err) == -1 &&
	    cap_has(&c, "www: a link"));
	CHECK(sh_shaken_mkdir(tree, "www/apache", &c.c_err) == -1 &&
	    cap_has(&c, "www: a link"));
	CHECK(lstat(in("elsewhere/apache"), &st) != 0);

	/* the flags off, or the scratch directory will not go */
	(void) chflags(scratch_path("t1/" RECIPE), 0);
	(void) chflags(scratch_path("t4/" RECIPE), 0);
	(void) chflags(scratch_path("t4/var/db/shtetl/x"), 0);
	cap_close(&c);
	scratch_clean();
	return (0);
}
