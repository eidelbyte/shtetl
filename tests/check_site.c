/*
 * shtetl.conf: tests/MATRIX.md family CS,
 * every cell (CS1 - CS17, CS3 and CS6 retired).
 */

#include <string.h>
#include <time.h>

#include "check.h"
#include "core/site.h"
#include "core/tree.h"

static struct cap c;

/* TEXT loaded as shtetl.conf: the count of what is said. */
static unsigned
K(const char *text)
{
	struct sh_site s;
	char root[1100];
	int r;

	(void) scratch_write("k/shtetl.conf", text);
	(void) snprintf(root, sizeof (root), "%s", scratch_path("k"));
	cap_reset(&c);
	r = sh_site_load(root, &s, &c.c_err);
	CHECK((r == 0) == (c.c_err.se_count == 0));
	sh_site_free(&s);
	return (c.c_err.se_count);
}

static void
ok(const char *text)
{
	if (K(text) != 0)
		printf("ok(\"%s\"):\n%s", text, cap_text(&c));
	CHECK(c.c_err.se_count == 0);
}

static void
bad(const char *text, const char *want)
{
	unsigned n;

	n = K(text);
	if (n != 1 || !cap_has(&c, want))
		printf("bad(\"%s\"): wanted one message with \"%s\", got %u:\n"
		    "%s", text, want, n, cap_text(&c));
	CHECK(n == 1);
	CHECK(cap_has(&c, want));
}

/* CS1: every section. */
static void
test_example(void)
{
	ok("# the machine's own\n"
	    "properties {\n"
	    "    default {\n"
	    "        compression: zstd\n"
	    "    }\n"
	    "    lake {\n"
	    "        compression: zstd-9\n"
	    "    }\n"
	    "}\n"
	    "build {\n"
	    "    make_jobs: 0\n"
	    "}\n"
	    "roll {\n"
	    "    depth: 30d\n"
	    "}\n"
	    "run {\n"
	    "    keep: 2\n"
	    "}\n"
	    "lake {\n"
	    "    keep: 5\n"
	    "}\n"
	    "remotes {\n"
	    "    src: github.com/freebsd/freebsd-src\n"
	    "    recipes {\n"
	    "        site: github.com/x/site\n"
	    "    }\n"
	    "}\n"
	    "notify {\n"
	    "    program: bin/notify\n"
	    "}\n"
	    "outer {\n"
	    "    wait: 600\n"
	    "}\n");
}

/* CS2, CS10, CS11: the keys; a removed one, a recipe's, is invalid. */
static void
test_keys(void)
{
	bad("frob {\n}\n", "shtetl.conf: frob: invalid key");
	bad("build {\njobs: 1\n}\n", "build.jobs: invalid key");
	bad("build: 4\n", "build: must be a block");
	bad("build\n", "build: must be a block");
	bad("run {\ndepth: 1\n}\n", "run.depth: invalid key");
	bad("run {\nkeep\n}\n", "run.keep: must be a value");
	bad("run {\nkeep {\n}\n}\n", "run.keep: must be a value");
	/* CS10 */
	bad("update {\nsuffix: staging\n}\n", "shtetl.conf: update: "
	    "invalid key");
	bad("retention {\nrun: 5\n}\n", "shtetl.conf: retention: invalid key");
	/* CS11 */
	bad("ver: >=15.1\n", "shtetl.conf: ver: invalid key");
	bad("pkg: sudo\n", "shtetl.conf: pkg: invalid key");
	bad("container {\n}\n", "shtetl.conf: container: invalid key");
}

/* CS4: properties. */
static void
test_properties(void)
{
	ok("properties {\nlake {\natime: on\ncom.example:x: y\n}\n}\n");
	bad("properties {\nrun {\n}\n}\n", "properties.run: invalid key");
	bad("properties {\ndefault {\nmountpoint: /x\n}\n}\n",
	    "properties.default.mountpoint: invalid name: reserved");
	bad("properties {\nlake {\ncanmount: on\n}\n}\n",
	    "properties.lake.canmount: invalid name: reserved");
	bad("properties {\nlake {\nreadonly: on\n}\n}\n",
	    "invalid name: reserved");
	bad("properties {\nlake {\nshtetl:in: x\n}\n}\n",
	    "invalid name: reserved");
	bad("properties {\nlake {\nATIME: on\n}\n}\n",
	    "properties.lake.ATIME: invalid name: malformed name");
	bad("properties {\nlake: zstd\n}\n", "properties.lake: must be a "
	    "block");
	bad("properties {\nlake {\natime\n}\n}\n", "properties.lake.atime: "
	    "must be a value");
}

/* CS5, CS7, CS12: a count, roll.depth, the keeps. */
static void
test_values(void)
{
	static const char *const good[] = { "0", "10", "7d", "6m", "1y",
	    "12H", "30M", "2w", "90S" };
	static const char *const poor[] = { "7x", "d7", "0d", "7dd", "-1d",
	    "-1", "1.5", "7 d", "99999999999999999999" };
	static const char *const counts[] = { "-1", "x", "1.5", "4 5",
	    "99999999999999999999" };
	static const char *const keeps[] = { "0", "-2", "30d" };
	char text[128];
	size_t j;

	/* CS5 */
	ok("build {\nmake_jobs: 8\n}\n");
	for (j = 0; j < sizeof (counts) / sizeof (counts[0]); j++) {
		(void) snprintf(text, sizeof (text), "build {\nmake_jobs: "
		    "%s\n}\n", counts[j]);
		bad(text, "must be a number, 0 or more");
	}
	bad("build {\nmake_jobs: -1\n}\n", "shtetl.conf: build.make_jobs: "
	    "invalid value \"-1\": must be a number, 0 or more");
	/* CS7 */
	for (j = 0; j < sizeof (good) / sizeof (good[0]); j++) {
		(void) snprintf(text, sizeof (text), "roll {\ndepth: %s\n}\n",
		    good[j]);
		ok(text);
	}
	for (j = 0; j < sizeof (poor) / sizeof (poor[0]); j++) {
		(void) snprintf(text, sizeof (text), "roll {\ndepth: %s\n}\n",
		    poor[j]);
		bad(text, "roll.depth: invalid value \"");
		CHECK(cap_has(&c, "must be a count above 0 and one of y, m, "
		    "w, d, H, M, S"));
	}
	/* CS12: the active version counts, so 1 is the least */
	ok("run {\nkeep: 1\n}\n");
	ok("lake {\nkeep: 12\n}\n");
	for (j = 0; j < sizeof (keeps) / sizeof (keeps[0]); j++) {
		(void) snprintf(text, sizeof (text), "run {\nkeep: %s\n}\n",
		    keeps[j]);
		bad(text, "run.keep: invalid value ");
		CHECK(cap_has(&c, "must be a number, 1 or more"));
		(void) snprintf(text, sizeof (text), "lake {\nkeep: %s\n}\n",
		    keeps[j]);
		bad(text, "lake.keep: invalid value ");
	}
}

/* CS13, CS14: the remotes; the lake's is out of scope (plan 8.1). */
static void
test_remotes(void)
{
	static const char *const kinds[] = { "foundations", "containers",
	    "systems" };
	char text[128];
	size_t j;

	ok("remotes {\nsrc: https://git.example.org/src.git\n}\n");
	ok("remotes {\nrecipes {\nshtetl-recipes: "
	    "https://github.com/eidelbyte/shtetl-recipes.git\n"
	    "site: ssh://git@git.example.org/recipes.git\n}\n}\n");
	bad("remotes {\nsrc: recipes/local\n}\n", "remotes.src: invalid "
	    "value \"recipes/local\": must be a URL, or a host and a path");
	bad("remotes {\nsrc: git@github.com:x/y\n}\n", "remotes.src: "
	    "invalid value \"git@github.com:x/y\": scp-style address: use "
	    "ssh://");
	/* CS14 */
	bad("remotes {\nrecipes {\na.b: github.com/x/y\n}\n}\n",
	    "remotes.recipes.\"a.b\": invalid name: only letters, digits, - "
	    "and _ allowed");
	bad("remotes {\nrecipes {\nsite: site\n}\n}\n", "remotes.recipes."
	    "site: invalid value \"site\": must be a URL, or a host and a "
	    "path");
	/* a kind's directory of zconfig no repository's name */
	for (j = 0; j < sizeof (kinds) / sizeof (kinds[0]); j++) {
		(void) snprintf(text, sizeof (text), "remotes {\nrecipes {\n"
		    "%s: github.com/x/y\n}\n}\n", kinds[j]);
		bad(text, "invalid name: reserved");
	}
	bad("remotes {\nrecipes: github.com/x/y\n}\n",
	    "remotes.recipes: must be a block");
	bad("remotes {\nlake: ssh://lake\n}\n", "remotes.lake: invalid key");
}

/* N21: the card the containers' addresses go on. */
static void
test_jail(void)
{
	ok("jail {\ninterface: rge0\n}\n");
	bad("jail {\ninterface: \"rge0\"; x\n}\n", "jail.interface: invalid "
	    "value ");
	bad("jail {\ncard: rge0\n}\n", "jail.card: invalid key");
}

/*
 * NO1: the notifier's program (m7-notifier): a path in zconfig as an
 * import's, or an absolute one; nothing else, and no other key.
 */
static void
test_notify(void)
{
	ok("notify {\nprogram: /usr/local/bin/notify\n}\n");
	bad("notify {\nprogram: bin/../notify\n}\n", "notify.program: "
	    "invalid value \"bin/../notify\": . or .. component");
	bad("notify {\nprogram: bin//notify\n}\n", "empty path component");
	bad("notify {\nmail: root\n}\n", "notify.mail: invalid key");
	bad("notify: bin/notify\n", "notify: must be a block");
}

/* OS16: the wait in outer space (m6-outer-space; Q-O1). */
static void
test_outer(void)
{
	ok("outer {\nwait: 0\n}\n");
	ok("outer {\nwait: -1\n}\n");
	bad("outer {\nwait: -2\n}\n", "outer.wait: invalid value \"-2\": "
	    "must be a number, -1 or more");
	bad("outer {\nwait: 1h\n}\n", "outer.wait: invalid value \"1h\"");
	bad("outer {\nstay: 1\n}\n", "outer.stay: invalid key");
}

/* KEY's value in OBJ, a string, set by the layer FROM. */
static void
is_str(const struct sh_node *obj, const char *key, const char *want,
    const char *from)
{
	const struct sh_node *v;

	v = sh_obj_get(obj, key);
	CHECK(v != NULL && v->sn_type == SH_STR);
	CHECK(strcmp(v->sn_str, want) == 0);
	CHECK(strcmp(v->sn_from, from) == 0);
}

/* CS8, CS9: the built-in settings, and shtetl.conf over them. */
static void
test_load(void)
{
	struct sh_site s;
	const struct sh_node *props, *dflt;
	const char **repos;
	char root[1100];

	/* no shtetl.conf at all */
	(void) snprintf(root, sizeof (root), "%s", scratch_path("empty"));
	CHECK(mkdir(root, 0755) == 0);
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == 0);
	CHECK(c.c_err.se_count == 0);
	dflt = sh_obj_get(sh_obj_get(s.ss_merged, "properties"), "default");
	CHECK(dflt != NULL && dflt->sn_obj.ob_n == 3);
	is_str(dflt, "atime", "off", "(built-in)");
	is_str(dflt, "compression", "zstd", "(built-in)");
	is_str(dflt, "aclmode", "passthrough", "(built-in)");
	is_str(sh_obj_get(s.ss_merged, "build"), "make_jobs", "0",
	    "(built-in)");
	is_str(sh_obj_get(s.ss_merged, "roll"), "depth", "0", "(built-in)");
	is_str(sh_obj_get(s.ss_merged, "run"), "keep", "2", "(built-in)");
	is_str(sh_obj_get(s.ss_merged, "lake"), "keep", "5", "(built-in)");
	/* OS16: an hour in outer space, none given */
	is_str(sh_obj_get(s.ss_merged, "outer"), "wait", "3600", "(built-in)");
	CHECK(sh_site_wait(&s) == 3600);
	CHECK(strcmp(s.ss_merged->sn_obj.ob_v[0].pr_key, "properties") == 0);
	/* CS15: the src remote built in, no recipe repository */
	is_str(sh_obj_get(s.ss_merged, "remotes"), "src",
	    "https://git.freebsd.org/src.git", "(built-in)");
	repos = sh_site_repos(&s);
	CHECK(repos[0] == NULL);
	free(repos);
	sh_site_free(&s);

	/* shtetl.conf sets one property, adds a section, sets a keep */
	(void) scratch_write("one/shtetl.conf",
	    "properties {\ndefault {\ncompression: zstd-9\n}\n"
	    "lake {\natime: on\n}\n}\n"
	    "run {\nkeep: 3\n}\nroll {\ndepth: 30d\n}\n"
	    "outer {\nwait: -1\n}\nbuild {\nmake_jobs: 2\n}\n"
	    "remotes {\nrecipes {\nweb: github.com/x/web\n"
	    "site: github.com/x/site\n}\n}\n");
	(void) snprintf(root, sizeof (root), "%s", scratch_path("one"));
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == 0);
	props = sh_obj_get(s.ss_merged, "properties");
	dflt = sh_obj_get(props, "default");
	CHECK(dflt->sn_obj.ob_n == 3);
	/* the changed key keeps its place */
	CHECK(strcmp(dflt->sn_obj.ob_v[1].pr_key, "compression") == 0);
	CHECK(strcmp(dflt->sn_obj.ob_v[1].pr_from, "(built-in)") == 0);
	is_str(dflt, "compression", "zstd-9", "shtetl.conf");
	is_str(dflt, "atime", "off", "(built-in)");
	is_str(sh_obj_get(props, "lake"), "atime", "on", "shtetl.conf");
	CHECK(strcmp(sh_obj_find(props, "lake")->pr_from, "shtetl.conf") ==
	    0);
	is_str(sh_obj_get(s.ss_merged, "run"), "keep", "3", "shtetl.conf");
	is_str(sh_obj_get(s.ss_merged, "lake"), "keep", "5", "(built-in)");
	CHECK(sh_site_wait(&s) == -1);
	CHECK(sh_site_jobs(&s) == 2);
	is_str(sh_obj_get(s.ss_merged, "roll"), "depth", "30d",
	    "shtetl.conf");
	/* CS15: the repositories in the order shtetl.conf gives them */
	repos = sh_site_repos(&s);
	CHECK(repos[0] != NULL && strcmp(repos[0], "web") == 0);
	CHECK(repos[1] != NULL && strcmp(repos[1], "site") == 0);
	CHECK(repos[2] == NULL);
	free(repos);
	is_str(sh_obj_get(s.ss_merged, "remotes"), "src",
	    "https://git.freebsd.org/src.git", "(built-in)");
	sh_site_free(&s);

	/* a refused shtetl.conf refuses the load */
	(void) scratch_write("two/shtetl.conf", "lake {\nkeep: 0\n}\n");
	(void) snprintf(root, sizeof (root), "%s", scratch_path("two"));
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == -1);
	CHECK(s.ss_merged == NULL);
	CHECK(cap_has(&c, "shtetl.conf: lake.keep: invalid value \"0\": "
	    "must be a number, 1 or more"));
	/* CS16: run.keep less than lake.keep, whichever layer sets them */
	(void) scratch_write("six/shtetl.conf", "run {\nkeep: 5\n}\n");
	(void) snprintf(root, sizeof (root), "%s", scratch_path("six"));
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == -1);
	CHECK(s.ss_merged == NULL);
	CHECK(cap_has(&c, "shtetl.conf: run.keep: must be less than "
	    "lake.keep"));
	(void) scratch_write("six/shtetl.conf", "lake {\nkeep: 2\n}\n");
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == -1);
	CHECK(cap_has(&c, "shtetl.conf: run.keep: must be less than "
	    "lake.keep"));
	(void) scratch_write("six/shtetl.conf",
	    "run {\nkeep: 6\n}\nlake {\nkeep: 7\n}\n");
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == 0);
	CHECK(c.c_err.se_count == 0);
	sh_site_free(&s);
	/* the reader's refusal, its line */
	(void) scratch_write("three/shtetl.conf", "run {\n");
	(void) snprintf(root, sizeof (root), "%s", scratch_path("three"));
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == -1);
	CHECK(cap_has(&c, "shtetl.conf:1: block not closed"));
}

/* The roll.depth of shtetl.conf TEXT, read at NOW. */
static void
depth(const char *text, int64_t now, int64_t *count, int64_t *since)
{
	struct sh_site s;
	char root[1100];

	(void) scratch_write("depth/shtetl.conf", text);
	(void) snprintf(root, sizeof (root), "%s", scratch_path("depth"));
	cap_reset(&c);
	CHECK(sh_site_load(root, &s, &c.c_err) == 0);
	sh_site_depth(&s, now, count, since);
	sh_site_free(&s);
}

/*
 * CS17: roll.depth read for the roll: built in 0, every save; a count;
 * an interval, back from now on the calendar, as date(1) -v goes
 */
static void
test_depth(void)
{
	/* 2023-11-14 22:13:20 UTC; 2023-10-14 is 31 days before */
	const int64_t now = 1700000000;
	int64_t count, since;

	CHECK(setenv("TZ", "UTC", 1) == 0);
	tzset();
	depth("", now, &count, &since);
	CHECK(count == 0 && since == 0);
	depth("roll {\ndepth: 3\n}\n", now, &count, &since);
	CHECK(count == 3 && since == 0);
	depth("roll {\ndepth: 2d\n}\n", now, &count, &since);
	CHECK(count == 0 && since == now - 2 * 86400);
	depth("roll {\ndepth: 3H\n}\n", now, &count, &since);
	CHECK(since == now - 3 * 3600);
	depth("roll {\ndepth: 1w\n}\n", now, &count, &since);
	CHECK(since == now - 7 * 86400);
	depth("roll {\ndepth: 1m\n}\n", now, &count, &since);
	CHECK(since == now - 31 * 86400);
	depth("roll {\ndepth: 1y\n}\n", now, &count, &since);
	CHECK(since == now - 365 * 86400);
}

int
main(void)
{
	cap_open(&c);
	test_example();
	test_keys();
	test_properties();
	test_values();
	test_remotes();
	test_notify();
	test_jail();
	test_outer();
	test_load();
	test_depth();
	cap_close(&c);
	scratch_clean();
	printf("check_site: %d checks\n", checks);
	return (0);
}
