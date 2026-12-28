/*
 * A recipe of the new format, read and merged: tests/MATRIX.md family
 * CR, every cell (CR1 - CR27).
 */

#include <sys/stat.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "check.h"
#include "core/recipe.h"
#include "core/tree.h"

static struct cap c;
static const char *repos[] = { "web", NULL };

/* The answers the next recipe is resolved with; NULL before the quiz. */
static const struct sh_node *given;

/* An empty zconfig, and FILE of it holding TEXT. */
static void
fresh(void)
{
	char cmd[1200];

	(void) scratch_write("z/x", "");
	(void) snprintf(cmd, sizeof (cmd), "rm -rf '%s'", scratch_path("z"));
	CHECK(system(cmd) == 0);
}

static void
w(const char *file, const char *text)
{
	char name[1024];

	(void) snprintf(name, sizeof (name), "z/%s", file);
	(void) scratch_write(name, text);
}

/* TARGET resolved, shown as WANT. */
static void
shown(const char *target, const char *want)
{
	struct sh_rec r;
	char root[1024], *buf;
	size_t len;
	FILE *f;
	int rc;

	(void) snprintf(root, sizeof (root), "%s", scratch_path("z"));
	cap_reset(&c);
	rc = sh_rec_resolve(root, repos, target, given, &r, &c.c_err);
	if (rc != 0)
		printf("%s: %s", target, cap_text(&c));
	CHECK(rc == 0 && c.c_err.se_count == 0);
	CHECK((f = open_memstream(&buf, &len)) != NULL);
	sh_rec_show(f, &r);
	CHECK(fclose(f) == 0);
	if (strcmp(buf, want) != 0)
		printf("%s: wanted:\n%sgot:\n%s", target, want, buf);
	CHECK(strcmp(buf, want) == 0);
	free(buf);
	sh_rec_free(&r);
}

/* TARGET refused, with exactly WANT. */
static void
refused(const char *target, const char *want)
{
	struct sh_rec r;
	char root[1024];
	int rc;

	(void) snprintf(root, sizeof (root), "%s", scratch_path("z"));
	cap_reset(&c);
	rc = sh_rec_resolve(root, repos, target, given, &r, &c.c_err);
	if (rc != -1 || strcmp(cap_text(&c), want) != 0)
		printf("%s: wanted:\n%sgot:\n%s", target, want, cap_text(&c));
	CHECK(rc == -1 && strcmp(cap_text(&c), want) == 0);
	sh_rec_free(&r);
}

/* containers/a holding TEXT refused, with exactly WANT. */
static void
bad(const char *text, const char *want)
{
	fresh();
	w("containers/a/recipe", text);
	refused("containers/a", want);
}

/* CR1 - CR3: one recipe of each kind, every key and part. */
static void
test_kinds(void)
{
	fresh();
	w("foundations/base/recipe", "ver: >=15.1\nbranch: releng/15.2\n"
	    "kernel: GENERIC\ndatasets {\nusr/local\nvar\n}\n"
	    "patches {\nhttps://x.org/p.git {\nref: v1\ndir: a/b\n}\n"
	    "github.com/o/r\n}\n");
	w("foundations/base/kernel.conf", "x");
	w("foundations/base/src.conf", "x");
	w("foundations/base/patches/0002-b.patch", "x");
	w("foundations/base/patches/0001-a.patch", "x");
	w("foundations/base/patches/README", "x");
	shown("foundations/base",
	    "# base: a foundation's recipe, its imports merged\n"
	    "# foundations/base/recipe\n"
	    "ver: >=15.1\nbranch: releng/15.2\nkernel: GENERIC\n"
	    "datasets {\n    usr/local\n    var\n}\n"
	    "patches {\n    https://x.org/p.git {\n        ref: v1\n"
	    "        dir: a/b\n    }\n    github.com/o/r\n}\n"
	    "# kernel.conf from foundations/base\n"
	    "# patches/0001-a.patch from foundations/base\n"
	    "# patches/0002-b.patch from foundations/base\n"
	    "# src.conf from foundations/base\n");
	w("containers/db/recipe", "");
	w("containers/nginx/recipe", "datasets {\nwww: /www\n}\n");
	w("containers/apache/recipe", "pkg: apache24 git\ndatasets {\n"
	    "site: /www/apache\n}\nrequires {\nnginx {\nwww: /www\n}\ndb\n"
	    "}\n");
	w("containers/apache/jail.options", "x");
	w("containers/apache/files/etc/.b", "x");
	w("containers/apache/files/etc/a/c", "x");
	w("containers/apache/setup/2.sh", "x");
	w("containers/apache/setup/1.sh", "x");
	w("containers/apache/README.md", "x");
	w("containers/apache/.gitignore", "x");
	shown("containers/apache",
	    "# apache: a container's recipe, its imports merged\n"
	    "pkg {\n    # containers/apache/recipe\n    apache24\n    git\n}\n"
	    "datasets {\n    site: /www/apache\n}\nrequires {\n    nginx {\n"
	    "        www: /www\n    }\n    db\n}\n"
	    "# files/etc/.b from containers/apache\n"
	    "# files/etc/a/c from containers/apache\n"
	    "# jail.options from containers/apache\n"
	    "# setup/1.sh from containers/apache\n"
	    "# setup/2.sh from containers/apache\n");
	/* CR2: and a system's, with what makes its files again */
	w("systems/s/recipe", "derive {\netc/master.passwd: etc/pwd.db "
	    "etc/spwd.db\n}\nquiz {\nport {\nask: Which port\n}\n}\n");
	w("systems/s/derive/etc/master.passwd", "x");
	w("systems/s/setup-host/a.sh", "x");
	shown("systems/s", "# s: a system's recipe, its imports merged\n"
	    "derive {\n    # systems/s/recipe\n"
	    "    etc/master.passwd: etc/pwd.db etc/spwd.db\n}\n"
	    "quiz {\n    port {\n        ask: Which port\n    }\n}\n"
	    "# derive/etc/master.passwd from systems/s\n"
	    "# setup-host/a.sh from systems/s\n");
}

/* CR4 - CR8: imports, and what two layers give together. */
static void
test_imports(void)
{
	fresh();
	w("common/base/recipe", "ver: >=15.1\npkg: git\nrequires: db\n");
	w("common/base/setup/a.sh", "x");
	w("common/web/recipe", "import: common/base\npkg: vim git\n"
	    "quiz {\nkey {\nask: First\n}\n}\n");
	w("containers/db/recipe", "datasets {\nd: /d\n}\n");
	w("containers/a/recipe", "import: common/base common/web\n"
	    "ver: >=15.2 <16\npkg: tmux\nrequires {\ndb {\nd: /db\n}\n}\n"
	    "quiz {\nkey {\nask: Second\nnostore\n}\n}\n");
	w("containers/a/setup/a.sh", "x");
	/* CR4, CR5, CR6: once, before what imports it; joined; ask first */
	shown("containers/a",
	    "# a: a container's recipe, its imports merged\n"
	    "# containers/a/recipe\nver: >=15.1 >=15.2 <16\n"
	    "pkg {\n    # common/base/recipe\n    git\n"
	    "    # common/web/recipe\n    vim\n"
	    "    # containers/a/recipe\n    tmux\n}\n"
	    "requires {\n    db {\n        d: /db\n    }\n}\n"
	    "quiz {\n    key {\n        # common/web/recipe\n"
	    "        ask: First\n        # containers/a/recipe\n"
	    "        nostore\n    }\n}\n"
	    "# setup/a.sh from common/base\n"
	    "# setup/a.sh from containers/a\n");
	/* CR7: a repository's own imports are its own; the top's reach it */
	w("web/common/base/recipe", "pkg: curl\n");
	w("web/common/tls/recipe", "import: common/base\n");
	w("containers/b/recipe", "import: web/common/tls\n");
	w("web/containers/n/recipe", "import: common/tls\n");
	shown("containers/b", "# b: a container's recipe, its imports merged\n"
	    "pkg {\n    # web/common/base/recipe\n    curl\n}\n");
	shown("containers/n", "# n: a container's recipe, its imports merged\n"
	    "pkg {\n    # web/common/base/recipe\n    curl\n}\n");
	/* CR8: a cycle, a missing one, a directory with no recipe file */
	w("common/x/recipe", "import: common/y\n");
	w("common/y/recipe", "import: common/x\n");
	w("common/z/setup/a.sh", "x");
	w("containers/c/recipe", "import: common/x common/no common/z\n");
	refused("containers/c",
	    "common/y/recipe: import: import cycle: common/x, common/y, "
	    "common/x\n"
	    "containers/c/recipe: import: common/no: no such recipe\n"
	    "containers/c/recipe: import: common/z: no such recipe\n");
}

/* CR9 - CR12: which recipe, and imports too deep. */
static void
test_target(void)
{
	char file[64], text[64];
	int i;

	fresh();
	w("containers/a/recipe", "");
	w("web/containers/a/recipe", "");
	refused("containers/a", "web/containers/a: already in the top\n");
	refused("containers/no", "containers/no: no such recipe\n");
	refused("things/a", "things/a: invalid recipe: use foundations/NAME, "
	    "containers/NAME or systems/NAME\n");
	refused("containers/a/b", "containers/a/b: invalid recipe name: only "
	    "letters, digits, - and _ allowed\n");
	for (i = 0; i <= SH_REC_DEPTH; i++) {
		(void) snprintf(file, sizeof (file), "common/i%d/recipe", i);
		(void) snprintf(text, sizeof (text), "import: common/i%d\n",
		    i + 1);
		w(file, text);
	}
	w("containers/d/recipe", "import: common/i0\n");
	refused("containers/d", "common/i14/recipe: import: imports nested "
	    "deeper than 16\n");
}

/* CR13 - CR16: one layer's keys and values. */
static void
test_values(void)
{
	bad("pkgs: x\nbranch: main\n",
	    "containers/a/recipe: pkgs: invalid key\n"
	    "containers/a/recipe: branch: not valid in a container's "
	    "recipe\n");
	bad("ver: 15\npkg: -x git git\nimport: ../x\n",
	    "containers/a/recipe: ver: invalid version constraint \"15\": "
	    "must begin with >=, <=, >, < or =\n"
	    "containers/a/recipe: pkg: git: given twice\n"
	    "containers/a/recipe: pkg: invalid package name \"-x\": leading "
	    "-\n"
	    "containers/a/recipe: import: invalid path \"../x\": . or .. "
	    "component\n");
	bad("ver {\n}\npkg\npkg2\nderive: x\n",
	    "containers/a/recipe: ver: must be words\n"
	    "containers/a/recipe: pkg: must be a block\n"
	    "containers/a/recipe: pkg2: invalid key\n"
	    "containers/a/recipe: derive: must be a block\n");
	bad("pkg {\ngit: 2\n}\ndatasets {\na\nb: www\nc: /\nd: /x # y\n}\n",
	    "containers/a/recipe: pkg.git: must be a name alone\n"
	    "containers/a/recipe: datasets.a: must be a mount point\n"
	    "containers/a/recipe: datasets.b: invalid mount point \"www\": "
	    "not an absolute path\n"
	    "containers/a/recipe: datasets.c: invalid mount point \"/\": "
	    "empty\n"
	    "containers/a/recipe: datasets.d: invalid mount point \"/x # "
	    "y\": blank\n");
	bad("requires {\ndb: x\n12\nweb {\nd\n}\n}\n",
	    "containers/a/recipe: requires.db: must be a name alone, or a "
	    "block\n"
	    "containers/a/recipe: requires: invalid container name \"12\": "
	    "digits only\n"
	    "containers/a/recipe: requires.web.d: must be a mount point\n");
	bad("quiz {\na: x\nB {\nask: q\n}\nc {\nnostore: x\n}\nd {\nask: q\n"
	    "aks\n}\n}\n",
	    "containers/a/recipe: quiz.a: must be a block\n"
	    "containers/a/recipe: quiz: invalid question name \"B\": must "
	    "begin with a small letter\n"
	    "containers/a/recipe: quiz.c: missing ask\n"
	    "containers/a/recipe: quiz.c: nostore takes no value\n"
	    "containers/a/recipe: quiz.d.aks: invalid key\n");
	fresh();
	w("foundations/f/recipe", "branch: releng/15.2 main\nkernel: a/b\n"
	    "datasets {\nusr: /usr\n}\npatches {\nlocal\nx.org/p: v1\n"
	    "y.org/p {\nref: a b\ndir: /x\nz\n}\nw.org/p {\nref: a b\n"
	    "dir: /x\n}\n}\n");
	refused("foundations/f",
	    "foundations/f/recipe: branch: must be one word\n"
	    "foundations/f/recipe: kernel: invalid kernel config \"a/b\": "
	    "only letters, digits, -, _ and . allowed\n"
	    "foundations/f/recipe: datasets.usr: must be a name alone\n"
	    "foundations/f/recipe: patches: invalid patch location "
	    "\"local\": must be a URL, or a host and a "
	    "path\n"
	    "foundations/f/recipe: patches.\"x.org/p\": must be a name "
	    "alone, or a block\n"
	    "foundations/f/recipe: patches.\"y.org/p\".z: invalid key\n"
	    "foundations/f/recipe: patches.\"w.org/p\".ref: must be one "
	    "word\n"
	    "foundations/f/recipe: patches.\"w.org/p\".dir: invalid path "
	    "\"/x\": absolute path\n");
}

/* CR17, CR18: what a recipe's directory holds. */
static void
test_parts(void)
{
	char to[1200];

	fresh();
	w("containers/a/recipe", "");
	w("containers/a/setpu/a.sh", "x");
	w("containers/a/src.conf", "x");
	w("containers/a/setup/d/a.sh", "x");
	w("containers/a/files", "x");
	w("containers/a/jail.options/x", "x");
	(void) snprintf(to, sizeof (to), "%s",
	    scratch_path("z/containers/a/setup/l.sh"));
	CHECK(symlink("/etc/passwd", to) == 0);
	refused("containers/a",
	    "containers/a/files: not a directory\n"
	    "containers/a/jail.options: not a regular file\n"
	    "containers/a/setpu: not part of a recipe\n"
	    "containers/a/setup/d: not a regular file\n"
	    "containers/a/setup/l.sh: not a regular file\n"
	    "containers/a/src.conf: not valid in a container's recipe\n");
	fresh();
	w("common/b/recipe", "");
	w("common/b/files/etc/x", "x");
	w("containers/a/recipe", "import: common/b\n");
	w("containers/a/files/etc/x", "y");
	refused("containers/a",
	    "containers/a/files/etc/x: already in common/b\n");
}

/* CR19 - CR22: what only the merged recipe can answer. */
static void
test_merged(void)
{
	fresh();
	w("common/b/recipe", "ver: >=16\ndatasets {\nd: /d\n}\nderive {\n"
	    "s: t\n}\n");
	w("common/b/derive/s", "x");
	w("containers/a/recipe", "import: common/b\ndatasets {\nd: /e\n}\n"
	    "derive {\ns: u\n}\n");
	refused("containers/a",
	    "containers/a/recipe: datasets.d: already different in "
	    "common/b/recipe\n"
	    "containers/a/recipe: derive.s: already different in "
	    "common/b/recipe\n");
	w("containers/a/recipe", "import: common/b\nver: <15.2\n");
	refused("containers/a", "a: ver: >=16 in common/b/recipe conflicts "
	    "with <15.2 in containers/a/recipe\n");
	/* CR29: a foundation is a build, and takes nothing else */
	w("common/tools/recipe", "pkg: git\n");
	w("foundations/f/recipe", "import: common/tools\npkg: vim\n"
	    "derive {\na: b\n}\nquiz {\nq {\nask: Q\n}\n}\n");
	w("foundations/f/derive/a", "x");
	w("foundations/f/files/a", "x");
	w("foundations/f/setup/a.sh", "x");
	w("foundations/f/setup-host/a.sh", "x");
	refused("foundations/f",
	    "foundations/f/recipe: pkg: not valid in a "
	    "foundation's recipe\n"
	    "foundations/f/recipe: derive: not valid in a "
	    "foundation's recipe\n"
	    "foundations/f/recipe: quiz: not valid in a "
	    "foundation's recipe\n"
	    "common/tools/recipe: pkg: not valid in a "
	    "foundation's recipe\n"
	    "foundations/f/derive: not valid in a "
	    "foundation's recipe\n"
	    "foundations/f/files: not valid in a "
	    "foundation's recipe\n"
	    "foundations/f/setup: not valid in a "
	    "foundation's recipe\n"
	    "foundations/f/setup-host: not valid in a "
	    "foundation's recipe\n");
	fresh();
	w("foundations/f/recipe", "");
	refused("foundations/f", "f: missing branch\nf: missing kernel\n");
	w("containers/n/recipe", "");
	bad("datasets {\na: /x\nb: /x\n}\nrequires {\na\nno\nn {\nw: /x\n}\n"
	    "}\nderive {\ns: t\n}\n",
	    "containers/a/recipe: datasets.b: /x is datasets.a too\n"
	    "containers/a/recipe: requires itself\n"
	    "containers/a/recipe: requires.no: no such container\n"
	    "containers/a/recipe: requires.n: no such container\n"
	    "containers/a/recipe: requires.n.w: /x is datasets.a too\n"
	    "containers/a/recipe: derive: no derive/s\n");
	fresh();
	w("containers/a/recipe", "");
	w("containers/a/derive/etc/s", "x");
	refused("containers/a", "containers/a/derive/etc/s: not in derive\n");
}

/* A shell command, its paths under the scratch directory. */
static int
sh(const char *cmd)
{
	char buf[2048];

	(void) snprintf(buf, sizeof (buf), "cd '%s' && %s", scratch_path("."),
	    cmd);
	return (system(buf));
}

/* The recipe stored in the tree T, of a snapshot S1 with SNAP. */
static int
stored(const char *t, int snap, struct sh_rec *r)
{
	char dir[1024];

	(void) snprintf(dir, sizeof (dir), "%s", scratch_path(t));
	cap_reset(&c);
	return (sh_rec_stored(dir, snap ? "s1" : NULL, "var/db/shtetl/house",
	    SH_CONTAINER, "a", r, &c.c_err));
}

/* CR23 - CR27: flattened into what was made, and read back. */
static void
test_stored(void)
{
	struct sh_rec r;
	char root[1024], dir[1024];

	fresh();
	(void) sh("rm -rf one two && mkdir -p one two");
	w("common/b/recipe", "ver: >=15.1\npkg: git\n");
	w("common/b/setup/z.sh", "first\n");
	w("common/b/jail.options", "one;");
	w("containers/n/recipe", "");
	w("containers/a/recipe", "import: common/b\npkg: vim\n"
	    "requires: n\nderive {\netc/s: etc/t\n}\n");
	w("containers/a/setup/a.sh", "second\n");
	w("containers/a/jail.options", "two;\n");
	w("containers/a/files/etc/x", "");
	w("containers/a/derive/etc/s", "x");
	CHECK(sh("chmod 755 z/containers/a/derive/etc/s") == 0);
	(void) snprintf(root, sizeof (root), "%s", scratch_path("z"));
	(void) snprintf(dir, sizeof (dir), "%s", scratch_path("one"));
	cap_reset(&c);
	CHECK(sh_rec_resolve(root, repos, "containers/a", NULL, &r,
	    &c.c_err) == 0);
	CHECK(sh_rec_write(&r, dir, "var/db/shtetl/house", NULL,
	    0, &c.c_err) == 0);
	sh_rec_free(&r);
	/* CR23, CR24: the pieces joined, the scripts numbered, modes kept */
	CHECK(sh("cd one/var/db/shtetl/house && "
	    "test \"`find . -type f | sort | tr '\\n' ' '`\" = "
	    "'./derive/etc/s ./files/etc/x ./jail.options ./recipe "
	    "./setup/001-z.sh ./setup/002-a.sh ' && "
	    "test \"`tr '\\n' ' ' < jail.options`\" = 'one; two; ' && "
	    "test \"`cat setup/001-z.sh`\" = first && "
	    "test -x derive/etc/s && ! test -x setup/001-z.sh && "
	    "! test -w files/etc/x && ! grep -q import recipe") == 0);
	/* CR25: read with no zconfig there, and written again: the same */
	fresh();
	CHECK(stored("one", 0, &r) == 0);
	CHECK(strcmp(sh_obj_get(r.rc_merged, "ver")->sn_str, ">=15.1") == 0);
	CHECK(sh_obj_get(r.rc_merged, "pkg")->sn_obj.ob_n == 2);
	(void) snprintf(dir, sizeof (dir), "%s", scratch_path("two"));
	CHECK(sh_rec_write(&r, dir, "var/db/shtetl/house", NULL,
	    0, &c.c_err) == 0);
	sh_rec_free(&r);
	CHECK(sh("diff -r one two") == 0);
	/* CR26: of a snapshot */
	CHECK(sh("mkdir -p three/.zfs/snapshot && "
	    "mv two three/.zfs/snapshot/s1") == 0);
	CHECK(stored("three", 1, &r) == 0);
	sh_rec_free(&r);
	/* CR27: a link on the way, in it, or for its recipe; none there */
	CHECK(sh("cp -R one four && cd four/var/db && mv shtetl real && "
	    "ln -s real shtetl") == 0);
	CHECK(stored("four", 0, &r) == -1);
	CHECK(strcmp(cap_text(&c), "var/db/shtetl: a link\n") == 0);
	sh_rec_free(&r);
	CHECK(sh("cp -R one five && cd five/var/db/shtetl/house && "
	    "rm -f setup/001-z.sh && ln -s /etc/passwd setup/001-z.sh") == 0);
	CHECK(stored("five", 0, &r) == -1);
	CHECK(strcmp(cap_text(&c), "var/db/shtetl/house/setup/001-z.sh: not a "
	    "regular file\n") == 0);
	sh_rec_free(&r);
	CHECK(sh("cp -R one six && cd six/var/db/shtetl/house && "
	    "rm -f recipe && ln -s jail.options recipe") == 0);
	CHECK(stored("six", 0, &r) == -1);
	CHECK(cap_has(&c, "var/db/shtetl/house/recipe: "));
	sh_rec_free(&r);
	CHECK(stored("z", 0, &r) == -1);
	sh_rec_free(&r);
}

/* Family QZ: the quiz's answers in a recipe. */
static void
test_quiz(void)
{
	struct sh_node *a = sh_node_new(SH_OBJECT, "t");
	struct sh_rec r;
	char dir[1024], root[1024];

	sh_obj_set(a, "host", sh_node_str("x@name@y", 8, "t"), "t");
	sh_obj_set(a, "name", sh_node_str("tmux", 4, "t"), "t");
	sh_obj_set(a, "pw", sh_node_str("se cret", 7, "t"), "t");
	/* QZ3: before it is asked, a value that waits is not refused */
	fresh();
	(void) sh("rm -rf one && mkdir one");
	w("containers/a/recipe", "pkg: @name@ git\n"
	    "datasets {\nd: /srv/@name@\n}\nquiz {\nhost {\nask: Host\n}\n"
	    "name {\nask: Name\n}\npw {\nask: Pass\nnostore\n}\n}\n");
	w("containers/a/jail.options", "h = \"@host@\"; m = \"a@b.c @no@\";\n");
	w("containers/a/files/etc/x", "@name@@name@ @@name@ @Name@ @");
	w("containers/a/setup/a.sh", "echo @name@ $pw");
	shown("containers/a", "# a: a container's recipe, its imports merged\n"
	    "pkg {\n    # containers/a/recipe\n    @name@\n    git\n}\n"
	    "datasets {\n    d: /srv/@name@\n}\nquiz {\n    host {\n"
	    "        ask: Host\n    }\n    name {\n        ask: Name\n"
	    "    }\n    pw {\n        ask: Pass\n        nostore\n    }\n"
	    "}\n# files/etc/x from containers/a\n"
	    "# jail.options from containers/a\n"
	    "# setup/a.sh from containers/a\n");
	/*
	 * QZ1, QZ2, QZ5: filled in, once; other text and scripts left
	 * alone; each answer stored but the nostore one
	 */
	(void) snprintf(root, sizeof (root), "%s", scratch_path("z"));
	(void) snprintf(dir, sizeof (dir), "%s", scratch_path("one"));
	cap_reset(&c);
	CHECK(sh_rec_resolve(root, repos, "containers/a", a, &r,
	    &c.c_err) == 0);
	CHECK(sh_rec_write(&r, dir, "var/db/shtetl/house", NULL,
	    0, &c.c_err) == 0);
	sh_rec_free(&r);
	CHECK(stored("one", 0, &r) == 0);
	CHECK(sh_obj_get(sh_obj_get(r.rc_merged, "pkg"), "tmux") != NULL &&
	    strcmp(sh_obj_get(sh_obj_get(r.rc_merged, "datasets"),
	    "d")->sn_str, "/srv/tmux") == 0);
	sh_rec_free(&r);
	CHECK(sh("cd one/var/db/shtetl/house && "
	    "test \"`cat jail.options`\" = "
	    "'h = \"x@name@y\"; m = \"a@b.c @no@\";' && "
	    "test \"`cat files/etc/x`\" = 'tmuxtmux @tmux @Name@ @' && "
	    "grep -q 'echo @name@' setup/a.sh && "
	    "test `grep -c answer: recipe` = 2 && "
	    "grep -q 'answer: x@name@y' recipe && ! grep -rq cret .") == 0);
	/* QZ3: once it is, what an answer makes is checked */
	given = a;
	w("containers/a/recipe", "ver: @host@\nquiz {\nhost {\nask: H\n}\n}\n");
	refused("containers/a", "containers/a/recipe: ver: invalid version "
	    "constraint \"x@name@y\": must begin with >=, <=, >, < or =\n");
	/* QZ3: a name the quiz has not */
	bad("ver: @other@\n", "containers/a/recipe: ver: invalid version "
	    "constraint \"@other@\": must begin with >=, <=, >, < or =\n");
	given = NULL;
	fresh();
	w("containers/a/recipe", "ver: >=15.1 @host@\nquiz {\nhost {\n"
	    "ask: H\n}\n}\n");
	shown("containers/a", "# a: a container's recipe, its imports merged\n"
	    "# containers/a/recipe\nver: >=15.1 @host@\nquiz {\n    host {\n"
	    "        ask: H\n    }\n}\n");
	/* QZ4: a nostore answer anywhere but in a script */
	fresh();
	w("common/b/recipe", "quiz {\npw {\nask: P\nnostore\n}\n}\n");
	w("common/b/files/etc/x", "a @pw@");
	w("containers/a/recipe", "import: common/b\npkg: @pw@\n");
	w("containers/a/jail.options", "@pw@");
	w("containers/a/setup/a.sh", "@pw@");
	refused("containers/a",
	    "containers/a/recipe: @pw@ is nostore: only setup scripts take it\n"
	    "common/b/files/etc/x: @pw@ is nostore: only setup scripts take "
	    "it\n"
	    "containers/a/jail.options: @pw@ is nostore: only setup scripts "
	    "take it\n");
	/* QZ5: an answer in a recipe that is not stored */
	bad("quiz {\nq {\nask: Q\nanswer: x\n}\n}\n",
	    "containers/a/recipe: quiz.q.answer: invalid key\n");
	/* QZ6: what an answer may be */
	CHECK(sh_syn_answer("a b # { \"") == NULL &&
	    strcmp(sh_syn_answer(""), "empty") == 0 &&
	    strcmp(sh_syn_answer("a\nb"), "control character") == 0 &&
	    strcmp(sh_syn_answer("a "), "begins or ends with a blank") == 0 &&
	    strcmp(sh_syn_answer("\ta"), "begins or ends with a blank") == 0);
	sh_node_free(a);
}

int
main(void)
{
	cap_open(&c);
	test_kinds();
	test_imports();
	test_target();
	test_values();
	test_parts();
	test_merged();
	test_stored();
	test_quiz();
	cap_close(&c);
	scratch_clean();
	printf("check_recipe: %d checks\n", checks);
	return (0);
}
