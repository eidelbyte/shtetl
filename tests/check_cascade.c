/*
 * The recipe cascade (docs/configuration.md 5, 6): tests/MATRIX.md
 * family CC, every cell (CC1 - CC52). Each test writes the
 * configuration root it needs into the scratch directory.
 */

#include <string.h>

#include "check.h"
#include "core/cascade.h"
#include "core/parse.h"
#include "core/show.h"
#include "core/syntax.h"
#include "core/tree.h"

static struct cap c;
static struct cap wc;		/* the warnings */
static struct sh_recipe r;
static char root[1100];
/* The recipe repositories R looks in besides the top: none but in CC39 */
static const char *const norepos[] = { NULL };
static const char *const *repos = norepos;
/* The shaken recipe R stacks on: none but in CC46 - CC52 */
static const struct sh_node *under;

/* A configuration root DIR holding FILES, pairs of path and text. */
static const char *
mkroot(const char *dir, const char *const *files)
{
	char path[1200];
	size_t i;

	for (i = 0; files[i] != NULL; i += 2) {
		(void) snprintf(path, sizeof (path), "%s/%s", dir, files[i]);
		(void) scratch_write(path, files[i + 1]);
	}
	(void) snprintf(root, sizeof (root), "%s", scratch_path(dir));
	return (root);
}

/* TARGET resolved in ROOT into r, after the last one is freed. */
static int
R(const char *rt, const char *target)
{
	sh_recipe_free(&r);
	cap_reset(&c);
	cap_reset(&wc);
	return (sh_recipe_resolve(rt, repos, target, under, &r, &c.c_err,
	    &wc.c_err));
}

static void
resolves(const char *rt, const char *target)
{
	if (R(rt, target) != 0)
		printf("%s did not resolve:\n%s", target, cap_text(&c));
	CHECK(c.c_err.se_count == 0);
	CHECK(r.sr_merged != NULL);
}

/* Refused with exactly one message, holding WANT. */
static void
refused(const char *rt, const char *target, const char *want)
{
	int rc;

	rc = R(rt, target);
	if (rc == 0 || c.c_err.se_count != 1 || !cap_has(&c, want))
		printf("%s: wanted one message with \"%s\", got:\n%s", target,
		    want, cap_text(&c));
	CHECK(rc == -1);
	CHECK(c.c_err.se_count == 1);
	CHECK(cap_has(&c, want));
}

/* The keys of OBJ, in order, space-separated. */
static const char *
keys(const struct sh_node *obj)
{
	static char buf[1024];
	size_t i, n;

	buf[0] = '\0';
	for (i = 0; obj != NULL && i < obj->sn_obj.ob_n; i++) {
		n = strlen(buf);
		(void) snprintf(buf + n, sizeof (buf) - n, "%s%s",
		    i > 0 ? " " : "", obj->sn_obj.ob_v[i].pr_key);
	}
	return (buf);
}

/* The layers of r, in merge order. */
static const char *
layers(void)
{
	static char buf[1024];
	size_t i, n;

	buf[0] = '\0';
	for (i = 0; i < r.sr_nlayers; i++) {
		n = strlen(buf);
		(void) snprintf(buf + n, sizeof (buf) - n, "%s%s",
		    i > 0 ? " " : "", r.sr_layers[i].sl_file);
	}
	return (buf);
}

static const struct sh_node *
M(const char *key)
{
	return (sh_obj_get(r.sr_merged, key));
}

static int
is(const char *got, const char *want)
{
	if (strcmp(got, want) != 0) {
		printf("got \"%s\", wanted \"%s\"\n", got, want);
		return (0);
	}
	return (1);
}

/* The 5.4 example, as the plan writes it. */
static const char *const example[] = {
	"shtetl.conf",
	"pkg = [ \"sudo\", \"tmux\" ];\n"
	"root {\n"
	"    tmp {}\n"
	"    var {}\n"
	"    \"usr/local\" {}\n"
	"}\n",
	"common/web.conf",
	"pkg = [ \"apache24\", \"py311-certbot\" ];\n"
	"commands {\n"
	"    certbot = <<EOD\n"
	"sysrc certbot_enable=YES\n"
	"EOD\n"
	"}\n",
	"containers/nginx.conf",
	"import = [ \"common/web.conf\" ];\n"
	"pkg { nginx = true; }\n"
	"root {\n"
	"    www { exec = false; }\n"
	"}\n"
	"commands {\n"
	"    nginx = <<EOD\n"
	"sysrc nginx_enable=YES\n"
	"EOD\n"
	"}\n",
	NULL
};

/* CC1, CC17, CC24: the worked example, and its layers. */
static void
test_example(void)
{
	const struct sh_node *pkg, *www;
	const struct sh_pair *pr;

	resolves(mkroot("ex", example), "containers/nginx");
	CHECK(r.sr_kind == SH_CONTAINER);
	CHECK(is(r.sr_name, "nginx"));
	CHECK(is(r.sr_file, "containers/nginx.conf"));
	CHECK(is(layers(), "shtetl.conf common/web.conf "
	    "containers/nginx.conf"));
	CHECK(is(keys(M("pkg")), "sudo tmux apache24 py311-certbot nginx"));
	CHECK(is(keys(M("root")), "tmp var usr/local www"));
	CHECK(is(keys(M("commands")), "certbot nginx"));
	CHECK(is(sh_obj_get(sh_obj_get(M("commands"), "certbot"),
	    "common/web.conf")->sn_str, "sysrc certbot_enable=YES"));
	/* CC24: who added each, who set each */
	pkg = M("pkg");
	pr = sh_obj_find(pkg, "sudo");
	CHECK(sh_recipe_layer(&r, pr->pr_from) == &r.sr_layers[0]);
	CHECK(pr->pr_val->sn_from == r.sr_layers[0].sl_file);
	pr = sh_obj_find(pkg, "py311-certbot");
	CHECK(pr->pr_from == r.sr_layers[1].sl_file);
	pr = sh_obj_find(pkg, "nginx");
	CHECK(pr->pr_from == r.sr_layers[2].sl_file);
	www = sh_obj_get(M("root"), "www");
	CHECK(www->sn_type == SH_OBJECT);
	CHECK(!sh_obj_get(www, "exec")->sn_bool);
	CHECK(sh_recipe_layer(&r, "containers/nginx.conf") == NULL);
	/* import is the cascade's, not the recipe's */
	CHECK(M("import") == NULL);
}

/* CC2, CC3, CC4: shtetl.conf absent; imports nested and repeated. */
static void
test_layers(void)
{
	static const char *const bare[] = {
		"containers/x.conf", "pkg = [ \"a\" ];\n",
		NULL
	};
	static const char *const nest[] = {
		"shtetl.conf", "import = \"common/base.conf\";\n",
		"common/base.conf", "pkg = [ \"zsh\" ];\n",
		"common/c.conf", "pkg = [ \"c\" ];\n",
		"common/a.conf", "import = [ \"common/c.conf\" ];\n",
		"common/b.conf",
		"import = [ \"common/c.conf\", \"common/base.conf\" ];\n",
		"containers/x.conf",
		"import = [ \"common/a.conf\", \"common/b.conf\", "
		"\"shtetl.conf\" ];\n",
		NULL
	};

	resolves(mkroot("bare", bare), "containers/x");
	CHECK(is(layers(), "containers/x.conf"));
	CHECK(is(keys(M("pkg")), "a"));

	resolves(mkroot("nest", nest), "containers/x");
	CHECK(is(layers(), "common/base.conf shtetl.conf common/c.conf "
	    "common/a.conf common/b.conf containers/x.conf"));
	CHECK(is(keys(M("pkg")), "zsh c"));
}

/* CC5, CC6: a cycle, and an import of nothing. */
static void
test_import_errors(void)
{
	static const char *const cyc[] = {
		"common/a.conf", "import = \"common/b.conf\";\n",
		"common/b.conf", "import = [ \"common/a.conf\" ];\n",
		"containers/x.conf", "import = \"common/a.conf\";\n",
		"containers/self.conf",
		"import = [ \"containers/self.conf\" ];\n",
		"containers/gone.conf",
		"import = [ \"common/a.conf\", \"common/nope.conf\" ];\n",
		NULL
	};

	refused(mkroot("cyc", cyc), "containers/x", "common/b.conf: "
	    "import[0]: import cycle: common/a.conf, common/b.conf, "
	    "common/a.conf");
	CHECK(r.sr_merged == NULL);
	refused(root, "containers/self", "containers/self.conf: import[0]: "
	    "import cycle: containers/self.conf, containers/self.conf");
	(void) R(root, "containers/gone");
	CHECK(cap_has(&c, "containers/gone.conf: import[1]: common/nope.conf: "
	    "no such file"));
}

/*
 * CC7, CC8: what stacks, and what must agree. Every file's ver is
 * kept, to hold together; buildopts, jailconf and kernconf's lines
 * append, a piece from each file keyed by it, lower layers first;
 * src_branch, one value, may be given again only alike; kernconf's
 * config is given by one file of the stack.
 */
static void
test_stacked(void)
{
	static const char *const st[] = {
		"shtetl.conf", "ver = \">=14\";\npkg = [ \"a\" ];\n",
		"common/w.conf", "ver = \">=15\";\njailconf = \"j1;\";\n",
		"containers/x.conf", "import = \"common/w.conf\";\n"
		"pkg = [ \"b\" ];\nver = \"<16\";\njailconf = \"j2;\";\n",
		"common/b.conf", "buildopts = \"A=1\";\n"
		"kernconf = <<EOD\nnooptions WITNESS\nEOD\n"
		"src_branch = \"releng/15.1\";\n",
		"common/k.conf", "kernconf = \"GENERIC\";\n",
		"foundations/f1.conf", "import = [ \"common/k.conf\", "
		"\"common/b.conf\" ];\n"
		"src_branch = \"releng/15.1\";\n"
		"buildopts = \"B=2\";\nkernconf = <<EOD\ndevice vmm\nEOD\n",
		"foundations/f2.conf", "import = \"common/k.conf\";\n"
		"src_branch = \"main\";\nkernconf = \"MINE\";\n",
		"foundations/f3.conf", "import = \"common/b.conf\";\n"
		"src_branch = \"main\";\n",
		"foundations/f4.conf", "import = \"common/k.conf\";\n"
		"src_branch = \"main\";\nkernconf = \"GENERIC\";\n",
		NULL
	};
	const struct sh_node *v;

	resolves(mkroot("st", st), "containers/x");
	CHECK(is(keys(r.sr_merged), "ver pkg jailconf"));
	v = M("ver");
	CHECK(v->sn_type == SH_ARRAY && v->sn_arr.ar_n == 3);
	CHECK(is(v->sn_arr.ar_v[0]->sn_str, ">=14"));
	CHECK(is(v->sn_arr.ar_v[0]->sn_from, "shtetl.conf"));
	CHECK(is(v->sn_arr.ar_v[1]->sn_str, ">=15"));
	CHECK(is(v->sn_arr.ar_v[1]->sn_from, "common/w.conf"));
	CHECK(is(v->sn_arr.ar_v[2]->sn_str, "<16"));
	CHECK(is(v->sn_arr.ar_v[2]->sn_from, "containers/x.conf"));
	/* text: a piece from each file, keyed by it, lower first */
	v = M("jailconf");
	CHECK(v->sn_type == SH_OBJECT);
	CHECK(is(keys(v), "common/w.conf containers/x.conf"));
	CHECK(is(sh_obj_get(v, "common/w.conf")->sn_str, "j1;"));
	CHECK(is(sh_obj_get(v, "containers/x.conf")->sn_str, "j2;"));

	/* the same src_branch again: they agree */
	resolves(root, "foundations/f1");
	v = M("buildopts");
	CHECK(is(keys(v), "common/b.conf foundations/f1.conf"));
	CHECK(is(sh_obj_get(v, "common/b.conf")->sn_str, "A=1"));
	CHECK(is(sh_obj_get(v, "foundations/f1.conf")->sn_str, "B=2"));
	/* kernconf: the config from one file, lines from each */
	v = M("kernconf");
	CHECK(is(keys(v), "file lines"));
	CHECK(is(sh_obj_get(v, "file")->sn_str, "GENERIC"));
	CHECK(is(sh_obj_get(v, "file")->sn_from, "common/k.conf"));
	v = sh_obj_get(v, "lines");
	CHECK(is(keys(v), "common/b.conf foundations/f1.conf"));
	CHECK(is(sh_obj_get(v, "foundations/f1.conf")->sn_str,
	    "device vmm"));
	CHECK(is(M("src_branch")->sn_from, "common/b.conf"));
	/* given again: kernconf's config alike or not, src_branch not */
	refused(root, "foundations/f2", "foundations/f2.conf: kernconf: "
	    "already defined in common/k.conf");
	refused(root, "foundations/f4", "foundations/f4.conf: kernconf: "
	    "already defined in common/k.conf");
	refused(root, "foundations/f3", "foundations/f3.conf: src_branch: "
	    "main conflicts with releng/15.1 in common/b.conf");
}

/* CC27: every ver must hold, so the ranges they allow must meet. */
static void
test_ver(void)
{
	static const char *const vr[] = {
		"shtetl.conf", "ver = \"<15\";\n",
		"containers/a.conf", "ver = \">=16\";\n",
		"containers/b.conf", "ver = \">=14.2\";\n",
		"common/x.conf", "ver = \"=15.1\";\n",
		NULL
	};
	static const char *const vr2[] = {
		"common/x.conf", "ver = \"=15.1\";\n",
		"containers/c.conf", "import = \"common/x.conf\";\n"
		"ver = \">15.1\";\n",
		"containers/d.conf", "import = \"common/x.conf\";\n"
		"ver = [ \">=15\" ];\n",
		"containers/e.conf", "ver = [ \">=15\", \"<=15.1\", "
		"\">15\" ];\n",
		"containers/f.conf", "ver = [ \">=15.1\", \"<15.1\" ];\n",
		NULL
	};
	/* a bare major is every minor of it */
	static const char *const vr3[] = {
		"containers/g.conf", "ver = [ \"=15\", \">=15.3\" ];\n",
		"containers/h.conf", "ver = [ \"=15\", \"<15\" ];\n",
		"containers/i.conf", "ver = [ \"<=15\", \">=15.9\" ];\n",
		"containers/j.conf", "ver = [ \">15\", \"<16\" ];\n",
		"containers/k.conf", "ver = [ \">15\", \"<=16\", "
		"\"=16.2\" ];\n",
		NULL
	};
	static const struct {
		const char	*vr_s;
		long		vr_lo, vr_hi;
	} ranges[] = {
		{ "=15", 15 * SH_VER_MINORS, 16 * SH_VER_MINORS - 1 },
		{ "=15.1", 15 * SH_VER_MINORS + 1, 15 * SH_VER_MINORS + 1 },
		{ ">=15", 15 * SH_VER_MINORS, SH_VER_HIGH },
		{ ">15", 16 * SH_VER_MINORS, SH_VER_HIGH },
		{ ">15.1", 15 * SH_VER_MINORS + 2, SH_VER_HIGH },
		{ "<=15", SH_VER_LOW, 16 * SH_VER_MINORS - 1 },
		{ "<=15.1", SH_VER_LOW, 15 * SH_VER_MINORS + 1 },
		{ "<15", SH_VER_LOW, 15 * SH_VER_MINORS - 1 },
		{ "<15.1", SH_VER_LOW, 15 * SH_VER_MINORS }
	};
	long lo, hi;
	size_t i;

	refused(mkroot("vr", vr), "containers/a", "containers/a.conf: ver: "
	    ">=16 in containers/a.conf conflicts with <15 in shtetl.conf");
	resolves(root, "containers/b");
	refused(mkroot("vr2", vr2), "containers/c", "ver: >15.1 in "
	    "containers/c.conf conflicts with =15.1 in common/x.conf");
	resolves(root, "containers/d");
	refused(root, "containers/e", "ver: >15 in containers/e.conf "
	    "conflicts with <=15.1 in containers/e.conf");
	refused(root, "containers/f", "ver: >=15.1 in containers/f.conf "
	    "conflicts with <15.1 in containers/f.conf");

	for (i = 0; i < sizeof (ranges) / sizeof (ranges[0]); i++) {
		sh_ver_range(ranges[i].vr_s, &lo, &hi);
		if (lo != ranges[i].vr_lo || hi != ranges[i].vr_hi)
			printf("%s: %ld to %ld\n", ranges[i].vr_s, lo, hi);
		CHECK(lo == ranges[i].vr_lo && hi == ranges[i].vr_hi);
	}
	resolves(mkroot("vr3", vr3), "containers/g");
	refused(root, "containers/h", "ver: =15 in containers/h.conf "
	    "conflicts with <15 in containers/h.conf");
	resolves(root, "containers/i");
	refused(root, "containers/j", "ver: >15 in containers/j.conf "
	    "conflicts with <16 in containers/j.conf");
	resolves(root, "containers/k");
}

/*
 * CC9, CC10, CC16, CC28, CC29: entries added and stacked; order; a
 * dataset's property overridden, with a warning; a commands block's
 * texts stacked, a piece from each file.
 */
static void
test_collections(void)
{
	static const char *const co[] = {
		"shtetl.conf",
		"root { var {} }\n"
		"commands { a = \"1\"; b = \"2\"; }\n",
		"common/f.conf",
		"root { www { exec = false; compression = \"lz4\"; } "
		"cache {} }\n"
		"commands { c = \"3\"; a = \"1b\"; }\n",
		"containers/x.conf",
		"import = \"common/f.conf\";\n"
		"root { www { compression = \"zstd\"; } db {} }\n"
		"commands { b = \"2b\"; d = \"4\"; }\n",
		"containers/y.conf",
		"import = \"common/f.conf\";\n"
		"root = [ \"www\", \"x\" ];\n",
		NULL
	};
	const struct sh_node *www, *cmd, *v;
	const struct sh_pair *pr;

	resolves(mkroot("co", co), "containers/x");
	CHECK(is(keys(M("root")), "var www cache db"));
	www = sh_obj_get(M("root"), "www");
	CHECK(is(keys(www), "exec compression"));
	CHECK(!sh_obj_get(www, "exec")->sn_bool);
	pr = sh_obj_find(www, "compression");
	CHECK(is(pr->pr_val->sn_str, "zstd"));
	CHECK(is(pr->pr_from, "common/f.conf"));
	CHECK(is(pr->pr_val->sn_from, "containers/x.conf"));
	/* CC28 */
	CHECK(wc.c_err.se_count == 1);
	CHECK(cap_has(&wc, "containers/x.conf: root.www.compression: "
	    "zstd overrides lz4 from common/f.conf"));
	CHECK(is(sh_obj_find(M("root"), "www")->pr_from,
	    "common/f.conf"));
	/* CC16 */
	cmd = M("commands");
	CHECK(is(keys(cmd), "a b c d"));
	/*
	 * CC29: one label's texts, a piece from each file, lower first,
	 * each keyed by its file
	 */
	v = sh_obj_get(cmd, "a");
	CHECK(v->sn_type == SH_OBJECT);
	CHECK(is(keys(v), "shtetl.conf common/f.conf"));
	CHECK(is(sh_obj_get(v, "shtetl.conf")->sn_str, "1"));
	CHECK(is(sh_obj_get(v, "common/f.conf")->sn_str, "1b"));
	CHECK(is(keys(sh_obj_get(cmd, "b")), "shtetl.conf containers/x.conf"));
	CHECK(is(keys(sh_obj_get(cmd, "d")), "containers/x.conf"));

	/* CC10: a list of names over an entry with fields */
	resolves(root, "containers/y");
	CHECK(is(keys(M("root")), "var www cache x"));
	www = sh_obj_get(M("root"), "www");
	CHECK(www->sn_type == SH_OBJECT);
	CHECK(!sh_obj_get(www, "exec")->sn_bool);
	CHECK(sh_obj_get(M("root"), "x")->sn_type == SH_BOOL);
}

/*
 * CC11, CC12: dropping values is illegal in any kind of recipe, so
 * what shtetl.conf and its imports give, every recipe keeps, commands
 * included.
 */
static void
test_nodrops(void)
{
	static const char *const nd[] = {
		"shtetl.conf",
		"import = \"common/base.conf\";\n"
		"pkg = [ \"sudo\", \"tmux\" ];\n"
		"root { tmp {} }\n"
		"commands { motd = \"echo\"; }\n",
		"common/base.conf", "pkg = [ \"zsh\" ];\n",
		"containers/tmux.conf", "pkg { tmux = false; }\n",
		"containers/tmp.conf", "root { tmp = false; }\n",
		"systems/motd.conf", "commands { motd = false; }\n",
		"foundations/f.conf",
		"src_branch = \"main\";\npkg { tmux = false; }\n",
		"containers/keep.conf", "pkg = [ \"mine\" ];\n",
		NULL
	};

	refused(mkroot("nd", nd), "containers/tmux", "containers/tmux.conf: "
	    "pkg.tmux: dropping values is illegal");
	refused(root, "containers/tmp", "root.tmp: dropping values is "
	    "illegal");
	refused(root, "systems/motd", "commands.motd: dropping values is "
	    "illegal");
	refused(root, "foundations/f", "foundations/f.conf: pkg.tmux: "
	    "dropping values is illegal");
	resolves(root, "containers/keep");
	CHECK(is(keys(M("pkg")), "zsh sudo tmux mine"));
	CHECK(is(keys(M("root")), "tmp"));
	CHECK(is(keys(M("commands")), "motd"));
}

/* CC18 - CC21: what only the merged recipe can answer. */
static void
test_merged(void)
{
	static const char *const mg[] = {
		"foundations/nob.conf", "pkg = [ \"a\" ];\n",
		"common/d.conf",
		"derivations { \"etc/x\" { source = \"etc/y\"; "
		"command = \"mk etc/y\"; } }\n",
		"containers/once.conf", "import = \"common/d.conf\";\n",
		"containers/twice.conf",
		"import = \"common/d.conf\";\n"
		"derivations { \"etc/x\" { source = \"etc/y\"; "
		"command = \"mk etc/y\"; } }\n",
		"common/p.conf",
		"patches { \"github.com/a/b\" { ref = \"r1\"; } }\n",
		"foundations/pref.conf", "import = \"common/p.conf\";\n"
		"src_branch = \"main\";\n"
		"patches { \"github.com/a/b\" { ref = \"r1\"; } }\n",
		"foundations/pdir.conf", "import = \"common/p.conf\";\n"
		"src_branch = \"main\";\n"
		"patches { \"github.com/a/b\" { dir = \"15\"; } }\n",
		"foundations/files.conf",
		"src_branch = \"main\";\nkernconf = \"kernels/NOPE\";\n"
		"patches { \"patches/gen\" { dir = \"15.1\"; } }\n",
		"patches/gen/14.3/0-a.patch", "\n",
		"foundations/pat.conf",
		"src_branch = \"main\";\n"
		"patches = [ \"patches/gone\", \"patches/gen\", "
		"\"github.com/a/b\" ];\n",
		"containers/db.conf", "\n",
		"containers/req.conf",
		"requires = [ \"db\", \"req\", \"nope\" ];\n",
		NULL
	};

	refused(mkroot("mg", mg), "foundations/nob", "foundations/nob.conf: "
	    "missing src_branch");
	/* CC19: a derivation is given once, whole, alike or not */
	resolves(root, "containers/once");
	CHECK(is(keys(sh_obj_get(M("derivations"), "etc/x")),
	    "source command"));
	refused(root, "containers/twice", "containers/twice.conf: "
	    "derivations.\"etc/x\": already defined in common/d.conf");
	/* CC30: a source's field given twice, alike or not; one added */
	refused(root, "foundations/pref", "foundations/pref.conf: "
	    "patches.\"github.com/a/b\".ref: already defined in "
	    "common/p.conf");
	resolves(root, "foundations/pdir");
	CHECK(is(keys(sh_obj_get(M("patches"), "github.com/a/b")),
	    "ref dir"));
	/* CC20: kernconf's config and a patch directory, not there */
	CHECK(R(root, "foundations/files") == -1);
	CHECK(c.c_err.se_count == 2);
	CHECK(cap_has(&c, "foundations/files.conf: kernconf: "
	    "kernels/NOPE: no such file\n"));
	CHECK(cap_has(&c, "foundations/files.conf: patches.\"patches/gen\": "
	    "patches/gen/15.1: no such directory\n"));
	refused(root, "foundations/pat", "foundations/pat.conf: "
	    "patches.\"patches/gone\": patches/gone: no such directory");
	/* CC21 */
	CHECK(R(root, "containers/req") == -1);
	CHECK(c.c_err.se_count == 2);
	CHECK(cap_has(&c, "containers/req.conf: requires.req: requires "
	    "itself"));
	CHECK(cap_has(&c, "containers/req.conf: requires.nope: no such "
	    "container"));
}

/* CC22: naming the target. */
static void
test_targets(void)
{
	static const char *const tg[] = {
		"containers/x.conf", "pkg = [ \"a\" ];\n",
		NULL
	};

	resolves(mkroot("tg", tg), "containers/x");
	resolves(root, "containers/x.conf");
	CHECK(is(r.sr_name, "x"));
	refused(root, "x", "x: invalid recipe: use foundations/NAME, "
	    "containers/NAME or systems/NAME");
	refused(root, "jails/x", "jails/x: invalid recipe:");
	refused(root, "containersx/x", "invalid recipe:");
	refused(root, "containers/../x", "containers/../x: invalid recipe "
	    "name: must begin with a letter or digit");
	refused(root, "containers/a.b", "invalid recipe name: only letters");
	refused(root, "containers/web/nginx", "invalid recipe name");
	refused(root, "containers/", "containers/: invalid recipe name: "
	    "empty");
	/* N16: jail(8) would take it for a jail's id */
	refused(root, "containers/123", "containers/123: invalid recipe "
	    "name: digits only");
	refused(root, "containers/nope", "containers/nope.conf: no such "
	    "file");
	refused(root, "foundations/x", "foundations/x.conf: no such file");
}

/* CC23, CC26: every layer's problems, against the target's kind. */
static void
test_layer_errors(void)
{
	static const char *const le[] = {
		"shtetl.conf", "frob = 1;\n",
		"common/k.conf", "kernconf = \"G\";\npkg = [ \"-x\" ];\n",
		"containers/x.conf",
		"import = \"common/k.conf\";\njailconf = 5;\n",
		NULL
	};

	CHECK(R(mkroot("le", le), "containers/x") == -1);
	CHECK(c.c_err.se_count == 4);
	CHECK(cap_has(&c, "shtetl.conf: frob: invalid key"));
	CHECK(cap_has(&c, "common/k.conf: kernconf: valid only in "
	    "foundation recipe"));
	CHECK(cap_has(&c, "common/k.conf: pkg[0]: invalid package name"));
	CHECK(cap_has(&c, "containers/x.conf: jailconf: must be a quoted "
	    "string"));
	CHECK(r.sr_merged == NULL);
}

/*
 * CC31 - CC34: shtetl.conf, the default. Every recipe takes the keys of
 * its kind from it; what a recipe gives again of the default's
 * one-value keys, derivations, entries' fields and dataset properties
 * overrides it, each with a warning; what stacks stacks with it; its
 * settings are no recipe's.
 */
static void
test_default(void)
{
	static const char *const df[] = {
		"shtetl.conf",
		"build { make_jobs = 2; }\n"
		"import = \"common/dflt.conf\";\n"
		"ver = \">=15.1\";\n"
		"src_branch = \"releng/15.1\";\n"
		"kernconf = \"GENERIC\";\n"
		"jailconf = \"allow.raw_sockets;\";\n"
		"pkg = [ \"sudo\" ];\n"
		"root { var { compression = \"zstd\"; } }\n"
		"commands { motd = \"echo default\"; }\n"
		"derivations { \"etc/pwd.db\" { "
		"source = \"etc/master.passwd\"; "
		"command = \"pwd_mkdb\"; } }\n"
		"patches { \"github.com/a/b\" { ref = \"r1\"; } }\n",
		"common/dflt.conf", "pkg = [ \"tmux\" ];\n"
		"kernconf = <<EOD\nnooptions INVARIANTS\nEOD\n",
		"common/vmm.conf", "kernconf = <<EOD\ndevice vmm\nEOD\n",
		"foundations/f.conf",
		"import = \"common/vmm.conf\";\n"
		"src_branch = \"main\";\nkernconf = \"MINIMAL\";\n"
		"patches { \"github.com/a/b\" { ref = \"r2\"; } }\n",
		"containers/x.conf",
		"ver = \"<16\";\npkg = [ \"nginx\" ];\n"
		"root { var { compression = \"lz4\"; } }\n"
		"commands { motd = \"echo mine\"; }\n"
		"derivations { \"etc/pwd.db\" { "
		"source = \"etc/master.passwd\"; "
		"command = \"pwd_mkdb -p\"; } }\n"
		"jailconf = \"allow.sysvipc;\";\n",
		NULL
	};
	const struct sh_node *v;

	resolves(mkroot("df", df), "containers/x");
	CHECK(is(layers(), "common/dflt.conf shtetl.conf containers/x.conf"));
	CHECK(r.sr_layers[0].sl_default && r.sr_layers[1].sl_default);
	CHECK(!r.sr_layers[2].sl_default);
	/* CC31: a container takes no foundation key, and no setting */
	CHECK(M("src_branch") == NULL && M("kernconf") == NULL);
	CHECK(M("patches") == NULL);
	CHECK(M("build") == NULL);
	/* CC33: what stacks, stacks with the default */
	CHECK(is(keys(M("pkg")), "tmux sudo nginx"));
	CHECK(M("ver")->sn_arr.ar_n == 2);
	CHECK(is(keys(M("jailconf")), "shtetl.conf containers/x.conf"));
	CHECK(is(keys(sh_obj_get(M("commands"), "motd")),
	    "shtetl.conf containers/x.conf"));
	/* CC32: what is given again of the default's, overrides it */
	v = sh_obj_get(sh_obj_get(M("root"), "var"), "compression");
	CHECK(is(v->sn_str, "lz4") && is(v->sn_from, "containers/x.conf"));
	CHECK(wc.c_err.se_count == 2);
	CHECK(cap_has(&wc, "containers/x.conf: root.var.compression: "
	    "lz4 overrides zstd from shtetl.conf"));
	CHECK(cap_has(&wc, "containers/x.conf: derivations.\"etc/pwd.db\": "
	    "overrides shtetl.conf"));
	v = sh_obj_get(sh_obj_get(M("derivations"), "etc/pwd.db"), "command");
	CHECK(is(v->sn_str, "pwd_mkdb -p"));

	resolves(root, "foundations/f");
	CHECK(is(M("src_branch")->sn_str, "main"));
	v = sh_obj_get(M("kernconf"), "file");
	CHECK(is(v->sn_str, "MINIMAL") && is(v->sn_from,
	    "foundations/f.conf"));
	CHECK(is(keys(sh_obj_get(M("kernconf"), "lines")),
	    "common/dflt.conf common/vmm.conf"));
	CHECK(is(sh_obj_get(sh_obj_get(M("patches"), "github.com/a/b"),
	    "ref")->sn_str, "r2"));
	CHECK(wc.c_err.se_count == 3);
	CHECK(cap_has(&wc, "foundations/f.conf: src_branch: main overrides "
	    "releng/15.1 from shtetl.conf"));
	CHECK(cap_has(&wc, "foundations/f.conf: kernconf: MINIMAL "
	    "overrides GENERIC from shtetl.conf"));
	CHECK(cap_has(&wc, "foundations/f.conf: "
	    "patches.\"github.com/a/b\".ref: r2 overrides r1 from "
	    "shtetl.conf"));
	/* CC34: a foundation takes no container key */
	CHECK(M("jailconf") == NULL);
}

/*
 * CC35: shtetl.conf is checked whole wherever it is read: a refused
 * setting refuses every recipe, and a file shtetl.conf imports holds no
 * settings.
 */
static void
test_site_checked(void)
{
	static const char *const sc[] = {
		"shtetl.conf", "build { make_jobs = -1; }\n"
		"pkg = [ \"sudo\" ];\n",
		"containers/x.conf", "pkg = [ \"nginx\" ];\n",
		NULL
	};
	static const char *const si[] = {
		"shtetl.conf", "import = \"common/site.conf\";\n",
		"common/site.conf", "retention { run = 10; }\n",
		"containers/x.conf", "pkg = [ \"nginx\" ];\n",
		NULL
	};

	refused(mkroot("sc", sc), "containers/x", "shtetl.conf: "
	    "build.make_jobs: must be 0 or more");
	CHECK(r.sr_merged == NULL);
	refused(mkroot("si", si), "containers/x", "common/site.conf: "
	    "retention: invalid key");
}

/* CC25: patch sources across layers keep their first place. */
static void
test_patches(void)
{
	static const char *const pt[] = {
		"shtetl.conf", "patches = [ \"github.com/a/one\" ];\n",
		"common/p.conf", "patches = [ \"github.com/b/two\" ];\n",
		"patches/local/0-x.patch", "\n",
		"foundations/f.conf",
		"import = \"common/p.conf\";\nsrc_branch = \"main\";\n"
		"patches { \"patches/local\" {} \"github.com/a/one\" { "
		"ref = \"r1\"; } }\n",
		NULL
	};
	const struct sh_node *one;

	resolves(mkroot("pt", pt), "foundations/f");
	CHECK(is(keys(M("patches")), "github.com/a/one github.com/b/two "
	    "patches/local"));
	one = sh_obj_get(M("patches"), "github.com/a/one");
	CHECK(one->sn_type == SH_OBJECT);
	CHECK(is(sh_obj_get(one, "ref")->sn_str, "r1"));
}

/*
 * CC38: a block of one kind's keys in a file of the default: a recipe of
 * that kind takes it as a layer of its own after the file's, "container
 * in shtetl.conf"; what it gives stacks with the file's, a commands
 * label a piece of its own; what it gives again of the file's one-value
 * keys overrides it, with a warning; another kind's block is not taken;
 * a file shtetl.conf imports may hold blocks too.
 */
static void
test_blocks(void)
{
	static const char *const kb[] = {
		"shtetl.conf",
		"import = \"common/k.conf\";\n"
		"pkg = [ \"sudo\" ];\n"
		"kernconf = \"GENERIC\";\n"
		"commands { base = \"echo all\"; }\n"
		"container { pkg = [ \"nginx\" ]; "
		"commands { base = \"echo c\"; resolv = \"echo r\"; } "
		"jailconf = \"allow.raw_sockets;\"; }\n"
		"foundation { kernconf = \"MINE\"; }\n"
		"system { commands { jails = \"echo j\"; } }\n",
		"common/k.conf", "container { pkg = [ \"vim\" ]; }\n",
		"containers/x.conf", "pkg = [ \"curl\" ];\n",
		"foundations/f.conf", "src_branch = \"main\";\n",
		"systems/s.conf", "pkg = [ \"tmux\" ];\n",
		NULL
	};
	const struct sh_node *v;

	resolves(mkroot("kb", kb), "containers/x");
	CHECK(is(layers(), "common/k.conf container in common/k.conf "
	    "shtetl.conf container in shtetl.conf containers/x.conf"));
	CHECK(r.sr_layers[1].sl_default && r.sr_layers[3].sl_default);
	CHECK(!r.sr_layers[4].sl_default);
	CHECK(is(keys(M("pkg")), "vim sudo nginx curl"));
	v = sh_obj_get(M("pkg"), "nginx");
	CHECK(is(v->sn_from, "container in shtetl.conf"));
	CHECK(is(keys(sh_obj_get(M("commands"), "base")),
	    "shtetl.conf container in shtetl.conf"));
	v = sh_obj_get(sh_obj_get(M("commands"), "resolv"),
	    "container in shtetl.conf");
	CHECK(v != NULL && is(v->sn_str, "echo r"));
	CHECK(is(keys(M("jailconf")), "container in shtetl.conf"));
	CHECK(sh_obj_get(M("commands"), "jails") == NULL);
	CHECK(M("kernconf") == NULL);
	CHECK(wc.c_err.se_count == 0);

	resolves(root, "foundations/f");
	CHECK(is(layers(), "common/k.conf shtetl.conf foundation in "
	    "shtetl.conf foundations/f.conf"));
	v = sh_obj_get(M("kernconf"), "file");
	CHECK(is(v->sn_str, "MINE") && is(v->sn_from,
	    "foundation in shtetl.conf"));
	CHECK(wc.c_err.se_count == 1);
	CHECK(cap_has(&wc, "foundation in shtetl.conf: kernconf: MINE "
	    "overrides GENERIC from shtetl.conf"));
	CHECK(is(keys(M("pkg")), "sudo"));
	CHECK(is(keys(M("commands")), "base"));

	resolves(root, "systems/s");
	CHECK(is(keys(M("commands")), "base jails"));
	CHECK(is(keys(M("pkg")), "sudo tmux"));
}

/*
 * CC39 - CC45: the recipe repositories (plan 4). A recipe is looked
 * for at zconfig's top and in each repository, and found in one; its
 * imports and its paths are read there, the default's at the top; one
 * name in two places is a redefinition.
 */
static void
test_repos(void)
{
	static const char *const site[] = { "site", "web", NULL };
	static const char *const gone[] = { "site", "gone", "web", NULL };
	static const char *const rp[] = {
		"shtetl.conf",
		"import = \"common/top.conf\";\npkg = [ \"sudo\" ];\n",
		"common/top.conf", "pkg = [ \"tmux\" ];\n",
		"kernels/TOP", "include GENERIC\n",
		"site/containers/app.conf",
		"import = \"common/app.conf\";\nrequires = [ \"db\" ];\n",
		"site/common/app.conf", "pkg = [ \"nginx\" ];\n",
		"web/containers/db.conf", "pkg = [ \"postgresql16\" ];\n",
		"containers/both.conf", "pkg = [ \"a\" ];\n",
		"web/containers/both.conf", "pkg = [ \"b\" ];\n",
		"site/containers/twice.conf", "pkg = [ \"a\" ];\n",
		"web/containers/twice.conf", "pkg = [ \"b\" ];\n",
		"site/containers/cross.conf", "import = \"common/top.conf\";\n",
		"site/foundations/f.conf",
		"src_branch = \"main\";\nkernconf = \"kernels/MINE\";\n",
		"site/kernels/MINE", "include GENERIC\n",
		"site/foundations/g.conf",
		"src_branch = \"main\";\nkernconf = \"kernels/TOP\";\n",
		NULL
	};
	static const char *const dk[] = {
		"shtetl.conf", "kernconf = \"kernels/TOP\";\n",
		"kernels/TOP", "include GENERIC\n",
		"site/foundations/f.conf", "src_branch = \"main\";\n",
		NULL
	};

	repos = site;
	/* CC39: in a repository; its import there, the default's at the top */
	resolves(mkroot("rp", rp), "containers/app");
	CHECK(is(r.sr_file, "site/containers/app.conf") &&
	    is(r.sr_root, "site"));
	CHECK(is(layers(), "common/top.conf shtetl.conf site/common/app.conf "
	    "site/containers/app.conf"));
	CHECK(is(keys(M("pkg")), "tmux sudo nginx"));
	/* CC43: it requires a container of another repository, found */
	CHECK(is(keys(M("requires")), "db"));
	/* CC40: one name in two places */
	refused(root, "containers/both", "web/containers/both.conf: already "
	    "defined in containers/both.conf");
	refused(root, "containers/twice", "web/containers/twice.conf: "
	    "already defined in site/containers/twice.conf");
	/* CC41: in none */
	refused(root, "containers/none", "containers/none.conf: no such file");
	/* CC45: an import is read in its importer's place, never across */
	refused(root, "containers/cross", "site/containers/cross.conf: "
	    "import: site/common/top.conf: no such file");
	/* CC44: the recipe's paths in its repository, not the top */
	resolves(root, "foundations/f");
	refused(root, "foundations/g", "site/foundations/g.conf: kernconf: "
	    "kernels/TOP: no such file");
	/* and the default's at the top */
	resolves(mkroot("dk", dk), "foundations/f");
	CHECK(is(sh_obj_get(M("kernconf"), "file")->sn_str, "kernels/TOP"));
	/* CC42: a repository named but not there is an empty one */
	repos = gone;
	resolves(mkroot("rp", rp), "containers/app");
	CHECK(is(r.sr_file, "site/containers/app.conf"));
	repos = norepos;
}

/*
 * CC46 - CC52: a house stacked on the shaken recipe of its foundation
 * version (plan 5), made as the foundation's is: shown, and parsed
 * back.
 */
static void
test_stack(void)
{
	static const char *const st[] = {
		"shtetl.conf",
		"ver = \">=15.1\";\npkg = [ \"sudo\" ];\n"
		"commands { motd = \"echo shtetl > /etc/motd\"; }\n"
		"derivations { \"etc/pwd.db\" { "
		"source = \"etc/master.passwd\"; "
		"command = \"pwd_mkdb -p /etc/master.passwd\"; } }\n",
		"foundations/generic.conf",
		"src_branch = \"releng/15.1\";\nkernconf = \"GENERIC\";\n"
		"pkg = [ \"tmux\" ];\n"
		"root { var { compression = \"zstd\"; } }\n"
		"commands { base = \"echo base\"; }\n",
		"containers/web.conf",
		"ver = \"<16\";\npkg = [ \"nginx\" ];\n"
		"root { var { compression = \"lz4\"; } www {} }\n"
		"commands { web = \"echo web\"; }\n",
		"containers/old.conf", "ver = \"<15\";\n",
		NULL
	};
	struct sh_node *shaken;
	const struct sh_node *cmd, *ver;
	char *text = NULL;
	size_t len = 0;
	FILE *f;

	resolves(mkroot("st", st), "foundations/generic");
	CHECK((f = open_memstream(&text, &len)) != NULL);
	sh_show_recipe(f, &r);
	CHECK(fclose(f) == 0);
	cap_reset(&c);
	shaken = sh_parse_buf(text, len, "foundations/generic@v1", &c.c_err);
	CHECK(shaken != NULL);
	under = shaken;

	/* CC46: the first layer, taken as the default is */
	resolves(root, "containers/web");
	CHECK(is(layers(), "foundations/generic@v1 shtetl.conf "
	    "containers/web.conf"));
	CHECK(r.sr_layers[0].sl_default && !r.sr_layers[2].sl_default);
	/* CC47: what stacks, stacks, the foundation's first */
	CHECK(is(keys(M("pkg")), "sudo tmux nginx"));
	CHECK(is(sh_obj_get(M("pkg"), "tmux")->sn_from,
	    "foundations/generic@v1"));
	CHECK(is(keys(M("root")), "var www"));
	/* CC48: every ver kept, to hold together */
	ver = M("ver");
	CHECK(ver->sn_arr.ar_n == 3 &&
	    is(ver->sn_arr.ar_v[0]->sn_from, "foundations/generic@v1") &&
	    is(ver->sn_arr.ar_v[2]->sn_str, "<16"));
	/* CC49: the foundation's kind alone is left out */
	CHECK(M("src_branch") == NULL && M("kernconf") == NULL);
	/* CC50: pieces keyed by their files; the default's again, one */
	cmd = M("commands");
	CHECK(is(keys(cmd), "motd base web"));
	CHECK(is(keys(sh_obj_get(cmd, "motd")), "shtetl.conf"));
	CHECK(is(keys(sh_obj_get(cmd, "base")), "foundations/generic.conf"));
	CHECK(is(keys(sh_obj_get(cmd, "web")), "containers/web.conf"));
	/* CC51: a property given again overrides, said; alike, nothing */
	CHECK(is(sh_obj_get(sh_obj_get(M("root"), "var"),
	    "compression")->sn_str, "lz4"));
	CHECK(wc.c_err.se_count == 1 && cap_has(&wc, "containers/web.conf: "
	    "root.var.compression: lz4 overrides zstd from "
	    "foundations/generic@v1"));
	/* CC52: a ver the foundation's cannot meet */
	refused(root, "containers/old", "containers/old.conf: ver: >=15.1 in "
	    "foundations/generic@v1 conflicts with <15 in "
	    "containers/old.conf");
	under = NULL;
	sh_node_free(shaken);
	free(text);
}

/*
 * CC54 - CC56: requires' lists across layers, their union; data across
 * layers, in given once; the merged data's places (Q-S1).
 */
static void
test_data(void)
{
	static const char *const rq[] = {
		"shtetl.conf", "\n",
		"containers/nginx.conf", "data { www {} logs {} }\n",
		"common/r.conf",
		"requires { nginx = [ \"www\" ]; }\n"
		"data { apache { in = \"nginx:www\"; exec = false; } }\n",
		"containers/a.conf",
		"import = \"common/r.conf\";\nrequires = [ \"nginx\" ];\n"
		"data { apache { exec = true; } \"apache/cache\" {} }\n",
		"containers/b.conf",
		"import = \"common/r.conf\";\n"
		"requires { nginx = [ \"logs\", \"www\" ]; }\n",
		"containers/c.conf",
		"import = \"common/r.conf\";\n"
		"data { apache { in = \"nginx:www\"; } }\n",
		"containers/d.conf",
		"requires { nginx = [ \"logs\" ]; }\n"
		"data { a { in = \"nginx:www\"; } }\n",
		"containers/e.conf",
		"data { a { in = \"nginx:www\"; } }\n",
		"containers/f.conf",
		"requires { nginx = [ \"www\" ]; }\n"
		"data { \"www/apache\" {} }\n",
		"containers/g.conf",
		"requires { nginx = [ \"www\" ]; }\n"
		"data { a { in = \"nginx:www\"; } \"a/b\" { in = "
		"\"nginx:www\"; } }\n",
		"containers/h.conf",
		"requires { nginx = [ \"www\" ]; }\n"
		"data { x {} \"x/y\" { in = \"nginx:www\"; } }\n",
		"containers/i.conf",
		"requires { nginx = [ \"www\" ]; }\n"
		"data { x {} \"x/y\" {} www2 {} \"var/db/x\" {} }\n",
		NULL
	};
	const struct sh_node *ds, *ap;

	/* CC54: true over a list keeps it; CC55: properties compose */
	resolves(mkroot("rq", rq), "containers/a");
	ds = sh_obj_get(M("requires"), "nginx");
	CHECK(ds != NULL && ds->sn_type == SH_ARRAY && ds->sn_arr.ar_n == 1 &&
	    is(ds->sn_arr.ar_v[0]->sn_str, "www"));
	ap = sh_obj_get(M("data"), "apache");
	CHECK(is(sh_obj_get(ap, "in")->sn_str, "nginx:www"));
	CHECK(sh_obj_get(ap, "exec")->sn_bool);
	CHECK(cap_has(&wc, "containers/a.conf: data.apache.exec: true "
	    "overrides false from common/r.conf"));
	CHECK(is(keys(M("data")), "apache apache/cache"));
	/* CC54: two lists, their union, each path with its layer */
	resolves(root, "containers/b");
	ds = sh_obj_get(M("requires"), "nginx");
	CHECK(ds->sn_arr.ar_n == 2 && is(ds->sn_arr.ar_v[0]->sn_str, "www") &&
	    is(ds->sn_arr.ar_v[0]->sn_from, "common/r.conf") &&
	    is(ds->sn_arr.ar_v[1]->sn_str, "logs") &&
	    is(ds->sn_arr.ar_v[1]->sn_from, "containers/b.conf"));
	CHECK(wc.c_err.se_count == 0);
	/* CC55: in given again, alike, refused */
	refused(root, "containers/c", "containers/c.conf: data.apache.in: "
	    "already defined in common/r.conf");
	/* CC56 */
	refused(root, "containers/d", "containers/d.conf: data.a.in: "
	    "nginx:www: not required");
	refused(root, "containers/e", "containers/e.conf: data.a.in: "
	    "nginx:www: not required");
	refused(root, "containers/f", "containers/f.conf: data.\"www/apache\": "
	    "below a required dataset");
	refused(root, "containers/g", "containers/g.conf: data.\"a/b\".in: "
	    "below data.a");
	refused(root, "containers/h", "containers/h.conf: data.\"x/y\".in: "
	    "below data.x");
	/* unplaced and below no required dataset: www2 is not below www */
	resolves(root, "containers/i");
}

int
main(void)
{
	cap_open(&c);
	cap_open(&wc);
	test_example();
	test_layers();
	test_import_errors();
	test_stacked();
	test_ver();
	test_collections();
	test_nodrops();
	test_merged();
	test_targets();
	test_layer_errors();
	test_patches();
	test_data();
	test_default();
	test_site_checked();
	test_blocks();
	test_repos();
	test_stack();
	sh_recipe_free(&r);
	cap_close(&wc);
	cap_close(&c);
	scratch_clean();
	printf("check_cascade: %d checks\n", checks);
	return (0);
}
