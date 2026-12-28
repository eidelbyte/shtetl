/*
 * Families H, N and SY of tests/MATRIX.md: a house made and its jail
 * started, and a system made (src/core/house.h), over the fake ZFS,
 * the chroot's programs and jail(8) tests/bin's, which log their
 * words. The beam's pull is the test's to deliver, as the beam would:
 * the copy made whole and arrived, then the asker told. The fake keeps
 * no files in a clone, so the foundation's recipe a version holds is laid
 * where the version mounts at its own path, as a clone would show it;
 * it keeps a mounted filesystem's files for a snapshot's view and a
 * move (zfake_files), which the start reads its recipe through.
 */

#include <sys/types.h>
#include <sys/event.h>
#include <sys/stat.h>

#include <stdint.h>

#include "check.h"
#include "factread.h"
#include "core/house.h"
#include "core/job.h"
#include "core/shake.h"
#include "core/spaces.h"
#include "core/zfs.h"
#include "zfake.h"

#define	LAKE	"tank/lake"
#define	RUN	"fast/run"
#define	LF	LAKE "/foundations"
#define	RF	RUN "/foundations"
#define	RC	RUN "/containers"
#define	RS	RUN "/systems"
#define	V	"15.1-releng-T-create"
#define	VWEB	"15.1-releng-T-web"
#define	VBOX	"15.1-releng-T-box"

static struct cap c;
static struct cap sys;		/* the houses' error sink, syslog's */
static struct sh_zfs *z;
static struct sh_houseenv env;
static char conts[1024], logdir[1024], resolv[1024];
static char jails[1024], store[1024], owns[1024], syss[1024];

/* How often the beam was told a version or a snapshot was made. */
static int beamed;

static void
told(void *arg)
{
	(void) arg;
	beamed++;
}

/* A house idle again: the queue is check_hroll's (family Q). */
static void
idle_none(void *arg)
{
	(void) arg;
}

static struct sh_house **hs;
static size_t nh;
static char config[1024];

/* A house idle again: every house asked to take the next (m5-nest). */
static void
idle_next(void *arg)
{
	size_t i;

	(void) arg;
	for (i = 0; i < nh; i++)
		sh_house_next(&hs, &nh, hs[i], config);
}

/* The pull asked, for the test to deliver. */
static struct {
	char	snap[300];
	void	(*done)(void *, const char *, const char *);
	void	*arg;
	int	asked;
} pull;

static void
asked(void *arg, const char *snap,
    void (*done)(void *, const char *, const char *), void *darg)
{
	(void) arg;
	(void) snprintf(pull.snap, sizeof (pull.snap), "%s", snap);
	pull.done = done;
	pull.arg = darg;
	pull.asked++;
}

/* The scratch file NAME whole, until the next call; NULL if none. */
static const char *
slurp(const char *name)
{
	static char *text;
	size_t n = 0;
	FILE *in;

	free(text);
	text = NULL;
	if ((in = fopen(scratch_path(name), "r")) == NULL)
		return (NULL);
	if (getdelim(&text, &n, '\0', in) < 0) {
		free(text);
		text = NULL;
	}
	(void) fclose(in);
	return (text);
}

static int
is(const char *a, const char *b)
{
	return (a != NULL && strcmp(a, b) == 0);
}

static int
ends(const char *text, const char *end)
{
	return (text != NULL && strlen(text) >= strlen(end) &&
	    strcmp(text + strlen(text) - strlen(end), end) == 0);
}

/* Whether TEXT holds each of the NULL-ended LINES, in their order. */
static int
in_order(const char *text, const char *const *lines)
{
	const char *at = text;

	for (; at != NULL && *lines != NULL; lines++) {
		if ((at = strstr(at, *lines)) != NULL)
			at += strlen(*lines);
	}
	return (at != NULL);
}

/* How many times TEXT holds S. */
static int
times(const char *text, const char *s)
{
	int n = 0;

	for (; text != NULL && (text = strstr(text, s)) != NULL; text++)
		n++;
	return (n);
}

/* Names, as a walk finds them. */
struct names {
	char	*v[64];
	size_t	n;
};

static int
name_add(void *arg, const char *name)
{
	struct names *n = arg;

	CHECK(n->n < 64);
	n->v[n->n++] = strdup(name);
	return (0);
}

static void
names_free(struct names *n)
{
	while (n->n > 0)
		free(n->v[--n->n]);
}

static void
tree(const char *root, struct names *n)
{
	size_t i;

	n->n = 0;
	(void) name_add(n, root);
	for (i = 0; i < n->n; i++)
		CHECK(sh_zfs_children(z, n->v[i], name_add, n, &c.c_err) == 0);
}

/* TOP's tree snapshotted at once as SNAP, shtetl:kind KIND. */
static void
take(const char *top, const char *snap, const char *kind)
{
	struct sh_zprop p = { "shtetl:kind", kind };
	char buf[64][256];
	const char *v[64];
	struct names t;
	size_t i;

	tree(top, &t);
	for (i = 0; i < t.n; i++) {
		(void) snprintf(buf[i], sizeof (buf[i]), "%s@%s", t.v[i], snap);
		v[i] = buf[i];
	}
	CHECK(sh_zfs_snapshot(z, v, t.n, &p, 1, &c.c_err) == 0);
	names_free(&t);
}

/*
 * The pull delivered: g's tree at the version sent whole to the run
 * where the copy is not there, its top's snapshot arrived, the asker
 * told; with WHY, told it failed.
 */
static void
deliver(const char *why)
{
	char from[300], to[300];
	struct names t;
	uint64_t g, x;
	size_t i;

	if (why != NULL) {
		pull.done(pull.arg, NULL, why);
		return;
	}
	tree(LF "/g", &t);
	for (i = 0; i < t.n; i++) {
		(void) snprintf(from, sizeof (from), "%s@%s", t.v[i], V);
		(void) snprintf(to, sizeof (to), "%s%s@%s", RF,
		    t.v[i] + strlen(LF), V);
		if (sh_zfs_snapinfo(z, to, &g, &x, &c.c_err) != 0)
			CHECK(sh_zfs_send(z, from, NULL, to, NULL, NULL, 0,
			    &c.c_err) == 0);
	}
	names_free(&t);
	cap_reset(&c);
	CHECK(sh_zfs_set(z, RF "/g@" V, "shtetl:kind", "create",
	    &c.c_err) == 0);
	pull.done(pull.arg, RF "/g@" V, NULL);
}

/* One event of the kqueue handed on, within MS: 1, or 0 for none. */
static int
one(int ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
	struct kevent ev;

	if (kevent(env.he_kq, NULL, 0, &ev, 1, &ts) != 1)
		return (0);
	sh_job_event(ev.udata, env.he_kq, &ev);
	return (1);
}

static const char *
status(void)
{
	static char *buf;
	size_t i, len = 0;
	FILE *f;

	free(buf);
	buf = NULL;
	CHECK((f = open_memstream(&buf, &len)) != NULL);
	for (i = 0; i < nh; i++)
		sh_house_status(hs[i], f);
	(void) fclose(f);
	/* FA8: the facts of the same houses say the same */
	CHECK(is(fact_lines(facts_of(NULL, 0, hs, nh, NULL)),
	    buf != NULL ? buf : ""));
	return (buf != NULL ? buf : "");
}

/* Every create, start and upgrade run to its end: the houses' status. */
static const char *
settle(void)
{
	while (strstr(status(), " creating ") != NULL ||
	    strstr(status(), " starting ") != NULL ||
	    strstr(status(), " upgrading ") != NULL)
		CHECK(one(20000));
	return (status());
}

/* The kinds of DS's snapshots, oldest first, a space after each. */
static const char *
kinds(const char *ds)
{
	static char buf[256];
	char name[512], v[64];
	struct names s;
	size_t i;

	s.n = 0;
	buf[0] = '\0';
	CHECK(sh_zfs_snapshots(z, ds, name_add, &s, &c.c_err) == 0);
	for (i = 0; i < s.n; i++) {
		(void) snprintf(name, sizeof (name), "%s@%s", ds, s.v[i]);
		CHECK(sh_zfs_user(z, name, "shtetl:kind", v, sizeof (v),
		    &c.c_err) == 0);
		(void) strlcat(buf, v, sizeof (buf));
		(void) strlcat(buf, " ", sizeof (buf));
	}
	names_free(&s);
	return (buf);
}

/* Whether every dataset of ROOT's tree has snapshots of kinds WANT. */
static int
kinds_all(const char *root, const char *want)
{
	struct names t;
	size_t i;
	int r = 1;

	tree(root, &t);
	for (i = 0; i < t.n; i++)
		r = r && is(kinds(t.v[i]), want);
	names_free(&t);
	return (r);
}

/* The house NAME. */
static struct sh_house *
house(const char *name)
{
	size_t i;

	for (i = 0; i < nh && strcmp(hs[i]->h_name, name) != 0; i++)
		;
	CHECK(i < nh);
	return (hs[i]);
}

/* The name after the @ of DS's oldest snapshot, its create's, into SNAP. */
static void
create_snap(const char *ds, char *snap, size_t len)
{
	struct names s;

	s.n = 0;
	CHECK(sh_zfs_snapshots(z, ds, name_add, &s, &c.c_err) == 0 &&
	    s.n > 0);
	(void) snprintf(snap, len, "%s", s.v[0]);
	names_free(&s);
}

/* The houses started again from ZFS, as the daemon's start does. */
static void
restart(void)
{
	sh_houses_free(hs, nh);
	cap_reset(&c);
	CHECK(sh_houses_start(&env, &hs, &nh, &c.c_err) == 0);
}

/* The host started again: no jail runs until the houses' starts. */
static void
reboot_host(void)
{
	char cmd[1200];

	(void) snprintf(cmd, sizeof (cmd), "rm -rf '%s'",
	    scratch_path("fake.log.jails"));
	CHECK(system(cmd) == 0);
	restart();
}

/* The jail's block of the house H, whole; NULL if none. */
static const char *
block(const char *h)
{
	char rel[300];

	(void) snprintf(rel, sizeof (rel), "jails/%s.conf", h);
	return (slurp(rel));
}

/* A file under the scratch containers, laid anew with TEXT. */
static void
relay(const char *rel, const char *text)
{
	char path[1024];

	(void) snprintf(path, sizeof (path), "containers/%s", rel);
	(void) unlink(scratch_path(path));
	(void) scratch_write(path, text);
}

static int
there(const char *name)
{
	uint64_t g, x;
	struct names t;
	int r;

	if (strchr(name, '@') != NULL) {
		r = sh_zfs_snapinfo(z, name, &g, &x, &c.c_err) == 0;
	} else {
		t.n = 0;
		r = sh_zfs_children(z, name, name_add, &t, &c.c_err) == 0;
		names_free(&t);
	}
	cap_reset(&c);
	return (r);
}

static const char *
native(const char *ds, const char *prop)
{
	static char v[1024];

	if (sh_zfs_native(z, ds, prop, v, sizeof (v), &c.c_err) != 0)
		return ("(refused)");
	return (v);
}

static const char *
origin(const char *ds)
{
	static char buf[300];

	buf[0] = '\0';
	CHECK(sh_zfs_origin(z, ds, buf, sizeof (buf), &c.c_err) >= 0);
	return (buf);
}

static const char *
user(const char *name, const char *prop)
{
	static char v[256];

	if (sh_zfs_user(z, name, prop, v, sizeof (v), &c.c_err) != 0)
		return ("(unset)");
	return (v);
}

/* The house's version VN mounted where: its path below CONTS, or "". */
static const char *
where(const char *ds)
{
	static char p[1024];

	if (sh_zfs_mounted(z, ds, p, sizeof (p), &c.c_err) != 1)
		return ("");
	return (p + strlen(conts));
}

/* Where DS is mounted, the whole path, or "". */
static const char *
at(const char *ds)
{
	static char p[1024];

	if (sh_zfs_mounted(z, ds, p, sizeof (p), &c.c_err) != 1)
		return ("");
	return (p);
}

/* The recipe file of the container NAME, TEXT. */
static void
recipe(const char *name, const char *text)
{
	char rel[300];

	(void) snprintf(rel, sizeof (rel), "config/containers/%s/recipe",
	    name);
	(void) scratch_write(rel, text);
}

/*
 * What the version VN's clone holds, laid where it mounts, below the
 * scratch DIR, containers or systems.
 */
static void
lay_in(const char *dir, const char *vn)
{
	char rel[512];

	(void) snprintf(rel, sizeof (rel), "%s/%s/"
	    SH_SHAKEN_FOUNDATION "/recipe", dir, vn);
	(void) scratch_write(rel, "branch: releng/15.1\nkernel: GENERIC\n"
	    "datasets: usr/local\n");
	/* and the tree it was made in: what the chroot lends resolv.conf to */
	(void) snprintf(rel, sizeof (rel), "%s/%s/etc/motd", dir, vn);
	(void) scratch_write(rel, "\n");
}

static void
lay(const char *vn)
{
	lay_in("containers", vn);
}

/*
 * The lake and the run, their skeleton, the run's containers below the
 * scratch directory, emptied with the jails' blocks; g on the lake at
 * V, its usr a placeholder, its var a dataset of its own, which holds
 * var/db/shtetl (N8); the houses none; the fake programs' log anew.
 */
static void
fresh(void)
{
	static const struct sh_zprop lake = { "shtetl:space", "lake" };
	static const struct sh_zprop run = { "shtetl:space", "run" };
	static const struct sh_zprop off = { "canmount", "off" };
	struct sh_spaces sp;
	char cmd[6600];

	sh_houses_free(hs, nh);
	hs = NULL;
	nh = 0;
	(void) snprintf(cmd, sizeof (cmd), "rm -rf '%s' '%s' '%s' '%s' '%s' "
	    "'%s'", conts, jails, store, owns, syss,
	    scratch_path("fake.log.jails"));
	CHECK(system(cmd) == 0 && mkdir(jails, 0755) == 0);
	zfake_reset();
	zfake_pool("tank");
	zfake_pool("fast");
	cap_reset(&c);
	cap_reset(&sys);
	CHECK(sh_zfs_create(z, LAKE, &lake, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, RUN, &run, 1, &c.c_err) == 0);
	CHECK(sh_spaces_find(z, &sp, &c.c_err) == 0);
	CHECK(sh_spaces_skeleton(z, &sp, &c.c_err) == 0);
	sh_spaces_free(&sp);
	CHECK(sh_zfs_set(z, RC, "mountpoint", conts, &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RS, "mountpoint", syss, &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RUN "/data", "mountpoint", owns, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g/usr", &off, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g/usr/local", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g/var", NULL, 0, &c.c_err) == 0);
	take(LF "/g", V, "create");
	(void) unlink(scratch_path("fake.log"));
	memset(&pull, 0, sizeof (pull));
}

/* The answers the next create gives, and what it is asked for besides. */
static struct sh_node *given;
static char heard[256];

static void
ask(void *arg, const char *q, const char *words, int nostore)
{
	size_t n = strlen(heard);

	CHECK(arg == heard);
	(void) snprintf(heard + n, sizeof (heard) - n, "%s%s %s\n", q,
	    nostore ? "!" : "", words);
}

static int
create(const char *name)
{
	cap_reset(&c);
	heard[0] = '\0';
	return (sh_house_create(&hs, &nh, name, LF "/g", V, &env, config,
	    given, ask, heard, &c.c_err));
}

/* NAME made on g at V, the pull delivered: the houses' status. */
static const char *
make(const char *name)
{
	char vn[300];

	CHECK(create(name) == 0);
	(void) snprintf(vn, sizeof (vn), "15.1-releng-T-%s", name);
	lay(vn);
	deliver(NULL);
	return (settle());
}

/*
 * Family NS (m5-nest, plan 7.5; m5-syntax): nginx gives www and has a
 * package, so that its upgrade keeps it busy; apache requires www and
 * mounts its own apache in it, at www/apache, with apache/cache below
 * that; php requires it and has no data.
 */
static void
test_nest(void)
{
	char want[4096], l[6][1024], path[1024];
	const char *v[8], *text;
	struct stat st;

	recipe("nginx", "pkg: nginx\ndatasets {\nwww: /www\n}\n");
	(void) scratch_write("config/containers/nginx/setup/site.sh",
	    "echo nginx");
	recipe("apache", "requires {\nnginx {\nwww: /www\n}\n}\n"
	    "datasets {\napache: /www/apache\n"
	    "apache/cache: /www/apache/cache\n}\n");
	(void) scratch_write("config/containers/apache/setup/site.sh",
	    "echo apache");
	recipe("php", "requires {\nnginx {\nwww: /www\n}\napache\n}\n");
	recipe("lost", "requires {\nnginx {\nlogs: /logs\n}\n}\n");
	recipe("ghost", "");
	recipe("haunt", "requires {\nghost {\nwww: /www\n}\n}\n");
	recipe("hollow", "requires {\nlate {\nl: /l\n}\n}\n");
	recipe("twice", "requires {\nnginx {\nwww: /www\n}\n}\n"
	    "datasets {\nmine: /www/apache\n}\n");
	recipe("inver", "datasets {\nv: /var\n}\n");
	env.he_idle = idle_next;
	fresh();
	CHECK(is(make("nginx"), "house nginx active 15.1-releng-T-nginx\n"));

	/*
	 * NS1: a dataset nginx does not give, a house that is not there,
	 * a placeholder: refused before the commands, nothing left; and
	 * before any dataset of its own is made (ruled 2026-12-23), so a
	 * create set to fail is never reached
	 */
	cap_reset(&sys);
	zfake_fail("create");
	CHECK(is(make("lost"), "house nginx active 15.1-releng-T-nginx\n") &&
	    is(cap_text(&sys), "house lost: datasets: requires.nginx: logs: "
	    "no such dataset\n") && !there(RUN "/data/lost") &&
	    !there(RC "/15.1-releng-T-lost"));
	zfake_fail_nth("", 0);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "15.1-releng-T-lost") == NULL);
	/* OR1: no such container; one being made: refused at the ask */
	CHECK(create("haunt") == -1 && nh == 1 && is(cap_text(&c),
	    "requires.ghost: no such container\n"));
	house("nginx")->h_state = SH_H_CREATING;
	CHECK(create("lost") == -1 && is(cap_text(&c),
	    "requires.nginx: nginx is creating\n"));
	house("nginx")->h_state = SH_H_ACTIVE;
	/*
	 * NS20: a dataset mounted where the version has one of its own:
	 * refused before data/H is made
	 */
	cap_reset(&sys);
	CHECK(is(make("inver"), "house nginx active 15.1-releng-T-nginx\n") &&
	    is(cap_text(&sys), "house inver: datasets: datasets.v: /var: "
	    "in the version\n") && !there(RUN "/data/inver") &&
	    !there(RC "/15.1-releng-T-inver"));

	/*
	 * NS17: apache's dataset data/apache/apache, no placeholder above
	 * it, placed in nginx's www, at apache; NS18: apache/cache in that,
	 * at cache; nothing below data/nginx but the directory
	 */
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	CHECK(is(make("apache"), "house apache active 15.1-releng-T-apache\n"
	    "house nginx active 15.1-releng-T-nginx\n") &&
	    is(cap_text(&sys), ""));
	CHECK(is(native(RUN "/data/apache/apache", "canmount"), "noauto") &&
	    is(zfake_local(RUN "/data/apache/apache", "shtetl:in"),
	    "nginx:www") && is(zfake_local(RUN "/data/apache/apache",
	    "shtetl:at"), "apache") &&
	    !there(RUN "/data/apache/www") &&
	    !there(RUN "/data/nginx/www/apache"));
	CHECK(is(native(RUN "/data/apache/apache/cache", "canmount"),
	    "noauto") &&
	    is(user(RUN "/data/apache/apache/cache", "shtetl:at"), "cache") &&
	    is(user(RUN "/data/apache/apache/cache", "shtetl:in"),
	    "apache:apache"));
	(void) snprintf(path, sizeof (path), "%s/nginx/www/apache", owns);
	CHECK(stat(path, &st) == 0 && S_ISDIR(st.st_mode));
	/*
	 * NS8: its commands see nginx's www read-only, then their own
	 * read-write inside it; taken away the other way round
	 */
	(void) snprintf(l[0], sizeof (l[0]), "mount -t nullfs -o ro "
	    "%s/nginx/www %s/15.1-releng-T-apache/www\n", owns, conts);
	(void) snprintf(l[1], sizeof (l[1]), "mount -t nullfs "
	    "%s/apache/apache %s/15.1-releng-T-apache/www/apache\n", owns,
	    conts);
	(void) snprintf(l[2], sizeof (l[2]), "umount "
	    "%s/15.1-releng-T-apache/www/apache\n", conts);
	(void) snprintf(l[3], sizeof (l[3]), "umount "
	    "%s/15.1-releng-T-apache/www\n", conts);
	v[0] = l[0];
	v[1] = l[1];
	v[2] = "-c echo apache\n";
	v[3] = l[2];
	v[4] = l[3];
	v[5] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	/*
	 * NS4, NS18: its jail's views, in path order, the directory in
	 * nginx's, cache's in its own
	 */
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/nginx/www "
	    "%s/apache/www nullfs ro 0 0\";\n\tmount += \"%s/apache/apache "
	    "%s/apache/www/apache nullfs rw 0 0\";\n\tmount += "
	    "\"%s/apache/apache/cache %s/apache/www/apache/cache nullfs rw 0 "
	    "0\";\n}\n", owns, conts, owns, conts, owns, conts);
	CHECK(ends(block("apache"), want));
	/*
	 * FA25: what apache's jail sees, in path order, each by its
	 * dataset's name: nginx's www read-only, its own apache and cache
	 * in it, the one in nginx's; nginx's, its www, then apache's two in it
	 * read-only
	 */
	text = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(facts_said(), "") && is(fact(text, "houses.0.name"),
	    "apache") && is(fact(text, "houses.0.sees"), "[3]") &&
	    is(fact(text, "houses.0.sees.0.dataset"), RUN "/data/nginx/www") &&
	    is(fact(text, "houses.0.sees.0.house"), "nginx") &&
	    is(fact(text, "houses.0.sees.0.data"), "www") &&
	    is(fact(text, "houses.0.sees.0.at"), "www") &&
	    fact(text, "houses.0.sees.0.in") == NULL &&
	    is(fact(text, "houses.0.sees.0.ro"), "true") &&
	    is(fact(text, "houses.0.sees.1.dataset"),
	    RUN "/data/apache/apache") &&
	    is(fact(text, "houses.0.sees.1.house"), "apache") &&
	    is(fact(text, "houses.0.sees.1.data"), "apache") &&
	    is(fact(text, "houses.0.sees.1.at"), "www/apache") &&
	    is(fact(text, "houses.0.sees.1.in"), "nginx") &&
	    fact(text, "houses.0.sees.1.ro") == NULL &&
	    is(fact(text, "houses.0.sees.2.data"), "apache/cache") &&
	    is(fact(text, "houses.0.sees.2.at"), "www/apache/cache"));
	CHECK(is(fact(text, "houses.1.name"), "nginx") &&
	    is(fact(text, "houses.1.sees"), "[3]") &&
	    is(fact(text, "houses.1.sees.0.house"), "nginx") &&
	    fact(text, "houses.1.sees.0.ro") == NULL &&
	    is(fact(text, "houses.1.sees.1.house"), "apache") &&
	    is(fact(text, "houses.1.sees.1.at"), "www/apache") &&
	    is(fact(text, "houses.1.sees.1.ro"), "true") &&
	    is(fact(text, "houses.1.sees.2.at"), "www/apache/cache") &&
	    is(fact(text, "houses.1.sees.2.ro"), "true"));
	CHECK(stat(scratch_path("containers/apache/www"), &st) == 0 &&
	    S_ISDIR(st.st_mode) &&
	    stat(scratch_path("containers/apache/www/apache"), &st) != 0);
	/*
	 * NS22, NS5: nginx, idle, its jail running, given apache's views
	 * at once by a job of its own, "# views": each mounted read-only
	 * where jls finds the jail, then its block written again with
	 * them inside its own www; its jail neither stopped nor started
	 */
	(void) snprintf(l[0], sizeof (l[0]), "jail -f %s/apache.conf -c "
	    "apache\n", jails);
	(void) snprintf(l[1], sizeof (l[1]), "mount -t nullfs -o ro "
	    "%s/apache/apache %s/nginx/www/apache\n", owns, conts);
	(void) snprintf(l[2], sizeof (l[2]), "mount -t nullfs -o ro "
	    "%s/apache/apache/cache %s/nginx/www/apache/cache\n", owns, conts);
	v[0] = l[0];
	v[1] = "jls -j nginx\n";
	v[2] = l[1];
	v[3] = "jls -j nginx\n";
	v[4] = l[2];
	v[5] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v) &&
	    strstr(text, " nginx.conf -r ") == NULL &&
	    strstr(text, "-c nginx\n") == NULL);
	CHECK(times(slurp("logs/nginx.log"), "# views\n") == 1);
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/nginx/www "
	    "%s/nginx/www nullfs rw 0 0\";\n\tmount += \"%s/apache/apache "
	    "%s/nginx/www/apache nullfs ro 0 0\";\n\tmount += "
	    "\"%s/apache/apache/cache %s/nginx/www/apache/cache nullfs ro 0 "
	    "0\";\n}\n", owns, conts, owns, conts, owns, conts);
	CHECK(ends(block("nginx"), want));

	/* NS6: php sees nginx's www and apache's in it; no one restarted */
	(void) unlink(scratch_path("fake.log"));
	CHECK(is(make("php"), "house apache active 15.1-releng-T-apache\n"
	    "house nginx active 15.1-releng-T-nginx\n"
	    "house php active 15.1-releng-T-php\n") && is(cap_text(&sys), ""));
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/nginx/www "
	    "%s/php/www nullfs ro 0 0\";\n\tmount += \"%s/apache/apache "
	    "%s/php/www/apache nullfs ro 0 0\";\n\tmount += "
	    "\"%s/apache/apache/cache %s/php/www/apache/cache nullfs ro 0 "
	    "0\";\n}\n", owns, conts, owns, conts, owns, conts);
	CHECK(ends(block("php"), want));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -r ") == NULL &&
	    times(slurp("logs/nginx.log"), "# views\n") == 1 &&
	    times(slurp("logs/apache.log"), "# views\n") == 0);

	/*
	 * NS3: an own dataset where one in a required one is seen
	 */
	cap_reset(&sys);
	(void) make("twice");
	CHECK(is(cap_text(&sys), "house twice: datasets: www/apache: seen "
	    "from two datasets\n") && !there(RUN "/data/twice") &&
	    !there(RC "/15.1-releng-T-twice"));

	/*
	 * NS7: started again with the data unmounted on the host: each
	 * start mounts what its views come from, whosever it is
	 */
	CHECK(sh_zfs_unmount(z, RUN "/data/nginx/www", &c.c_err) == 0 &&
	    sh_zfs_unmount(z, RUN "/data/apache/apache/cache", &c.c_err) == 0 &&
	    sh_zfs_unmount(z, RUN "/data/apache/apache", &c.c_err) == 0);
	cap_reset(&sys);
	(void) unlink(scratch_path("fake.log"));
	reboot_host();
	/*
	 * OR2, OR3: each held until the ones it requires have started:
	 * nginx's jail, then apache's, then php's, which requires both,
	 * apache for no data of its
	 */
	CHECK(strncmp(status(), "house apache held nginx\nhouse nginx starting",
	    44) == 0 && ends(status(), "house php held apache\n"));
	while (strstr(status(), " held ") != NULL)
		CHECK(one(20000));
	CHECK(is(settle(), "house apache active 15.1-releng-T-apache\n"
	    "house nginx active 15.1-releng-T-nginx\n"
	    "house php active 15.1-releng-T-php\n") && is(cap_text(&sys), ""));
	v[0] = "nginx.conf -c nginx\n";
	v[1] = "apache.conf -c apache\n";
	v[2] = "php.conf -c php\n";
	v[3] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	/* OR4: a start that fails: said, and the ones it held started */
	CHECK(setenv("FAKE_FAIL", "jail", 1) == 0);
	reboot_host();
	while (strstr(status(), " held ") != NULL)
		CHECK(one(20000));
	(void) settle();
	CHECK(unsetenv("FAKE_FAIL") == 0 && is(cap_text(&sys),
	    "house nginx: jail: exited 1\nhouse apache: jail: exited 1\n"
	    "house php: jail: exited 1\n"));
	cap_reset(&sys);
	restart();
	while (strstr(status(), " held ") != NULL)
		CHECK(one(20000));
	(void) settle();
	CHECK(is(cap_text(&sys), ""));
	(void) snprintf(want, sizeof (want), "%s/nginx/www", owns);
	CHECK(sh_zfs_mounted(z, RUN "/data/nginx/www", path, sizeof (path),
	    &c.c_err) == 1 && is(path, want));
	(void) snprintf(want, sizeof (want), "%s/apache/apache", owns);
	CHECK(sh_zfs_mounted(z, RUN "/data/apache/apache", path,
	    sizeof (path), &c.c_err) == 1 && is(path, want));
	CHECK(strstr(block("php"), "/apache/apache ") != NULL);

	/*
	 * NS23: nginx and apache owed late's views, nginx busy and asked
	 * meanwhile: nothing taken; taken when it is next idle, apache's
	 * too. NS24: php, failed, owed nothing
	 */
	recipe("late", "requires {\nnginx {\nwww: /www\n}\n}\n"
	    "datasets {\nlate: /www/late\nl/x: /srv/x\n}\n");
	env.he_idle = idle_none;
	house("php")->h_state = SH_H_FAILED;
	(void) unlink(scratch_path("fake.log"));
	CHECK(strstr(make("late"), "house late active") != NULL &&
	    is(cap_text(&sys), ""));
	house("php")->h_state = SH_H_ACTIVE;
	CHECK(house("nginx")->h_nowed == 1 && house("apache")->h_nowed == 1 &&
	    house("php")->h_nowed == 0);
	CHECK(sh_house_pkg(house("nginx"), &c.c_err) == 0);
	sh_house_next(&hs, &nh, house("nginx"), config);
	CHECK(times(slurp("logs/nginx.log"), "# views\n") == 1 &&
	    strstr(status(), "house nginx upgrading pkg\n") != NULL);
	env.he_idle = idle_next;
	(void) settle();
	CHECK(times(slurp("logs/nginx.log"), "# views\n") == 2 &&
	    times(slurp("logs/apache.log"), "# views\n") == 1 &&
	    house("nginx")->h_nowed == 0 && house("apache")->h_nowed == 0 &&
	    is(cap_text(&sys), ""));
	(void) snprintf(want, sizeof (want), "mount -t nullfs -o ro "
	    "%s/late/late %s/nginx/www/late\n", owns, conts);
	CHECK((text = slurp("fake.log")) != NULL && strstr(text, want) != NULL);
	(void) snprintf(want, sizeof (want), "mount -t nullfs -o ro "
	    "%s/late/late %s/apache/www/late\n", owns, conts);
	CHECK(strstr(text, want) != NULL && strstr(text, "/php/www/late") ==
	    NULL && strstr(block("nginx"), "/late/late ") != NULL);

	/* NS24: nginx's jail not running: nothing mounted, its block written */
	recipe("late2", "requires {\nnginx {\nwww: /www\n}\n}\n"
	    "datasets {\nlate2: /www/late2\n}\n");
	CHECK(unlink(scratch_path("fake.log.jails/nginx")) == 0);
	(void) unlink(scratch_path("fake.log"));
	CHECK(strstr(make("late2"), "house late2 active") != NULL &&
	    is(cap_text(&sys), ""));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "/nginx/www/late2\n") == NULL &&
	    strstr(text, "/apache/www/late2\n") != NULL &&
	    strstr(block("nginx"), "/late2/late2 ") != NULL);
	(void) scratch_write("fake.log.jails/nginx", "");

	/*
	 * NS25: the mount refused: the job failed, said, the block not
	 * written, nginx active
	 */
	recipe("late3", "requires {\nnginx {\nwww: /www\n}\n}\n"
	    "datasets {\nlate3: /www/late3\n}\n");
	env.he_idle = idle_none;
	CHECK(strstr(make("late3"), "house late3 active") != NULL);
	CHECK(setenv("FAKE_FAIL", "mount", 1) == 0);
	cap_reset(&sys);
	sh_house_next(&hs, &nh, house("nginx"), config);
	CHECK(strstr(settle(), "house nginx active") != NULL &&
	    is(cap_text(&sys), "house nginx: mount: exited 1\n") &&
	    strstr(block("nginx"), "/late3/late3 ") == NULL &&
	    house("nginx")->h_nowed == 0);
	CHECK(unsetenv("FAKE_FAIL") == 0);

	/* NS1: a placeholder required */
	cap_reset(&sys);
	(void) make("hollow");
	CHECK(is(cap_text(&sys), "house hollow: datasets: requires.late: l: "
	    "no such dataset\n") && !there(RUN "/data/hollow"));

	/* NS36: made by hand below nginx's www: in it, at its own name */
	CHECK(sh_zfs_create(z, RUN "/data/nginx/www/hand", NULL, 0,
	    &c.c_err) == 0);
	restart();
	(void) settle();
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/nginx/www/hand "
	    "%s/nginx/www/hand nullfs rw 0 0\";\n", owns, conts);
	CHECK(strstr(block("nginx"), want) != NULL);
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/nginx/www/hand "
	    "%s/php/www/hand nullfs ro 0 0\";\n", owns, conts);
	CHECK(strstr(block("php"), want) != NULL);
}

/*
 * Family FA (t-facts-houses): what facts says of a house, read where
 * it lives. web made on g at V; its snapshots copied to the lake by
 * hand, as the beam copies them, shtetl:house given and the kind set;
 * a save and a snapshot taken after; an older version of web that the
 * lake alone keeps, and versions that are not web's; then the same
 * read with no lake.
 */
static void
test_facts(void)
{
	static const struct sh_zprop old = { "shtetl:house", "web" };
	static const struct sh_zprop other = { "shtetl:house", "db" };
	static const struct sh_zprop created = { "shtetl:kind", "create" };
	static const struct sh_zprop saved = { "shtetl:kind", "save" };
	char snap[128], from[300], to[300], made[32];
	const char *d, *v[2];
	int64_t when;

	fresh();
	CHECK(is(make("web"), "house web active " VWEB "\n"));
	create_snap(RC "/" VWEB, snap, sizeof (snap));
	(void) snprintf(from, sizeof (from), RC "/" VWEB "@%s", snap);
	CHECK(sh_zfs_created(z, from, &when, &c.c_err) == 0);
	(void) snprintf(made, sizeof (made), "%lld", (long long)when);
	/*
	 * FA22: on g at V, by its version's origin; FA23: its one version,
	 * made when its create snapshot was, the house's made the same, on
	 * the run alone; FA24: the create snapshot, the version's and the
	 * own data's taken at once, one unit the lake lacks; FA20: its
	 * jail running
	 */
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(facts_said(), "") && is(fact(d, "houses.0.foundation"),
	    "g") && is(fact(d, "houses.0.on"), V) &&
	    is(fact(d, "houses.0.made"), made) &&
	    is(fact(d, "houses.0.versions"), "[1]") &&
	    is(fact(d, "houses.0.versions.0.name"), VWEB) &&
	    is(fact(d, "houses.0.versions.0.made"), made) &&
	    is(fact(d, "houses.0.versions.0.snapshots"), "1") &&
	    is(fact(d, "houses.0.versions.0.run"), "true") &&
	    fact(d, "houses.0.versions.0.lake") == NULL &&
	    is(fact(d, "houses.0.left"), "1") &&
	    is(fact(d, "houses.0.jail"), "true"));
	/* FA20: its jail not running: no jail */
	CHECK(unlink(scratch_path("fake.log.jails/web")) == 0);
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(fact(d, "houses.0.jail") == NULL);

	/* FA24: the top's create snapshot on the lake: the own data's left */
	(void) snprintf(to, sizeof (to), LAKE "/containers/" VWEB "@%s", snap);
	CHECK(sh_zfs_send(z, from, NULL, to, NULL, &old, 1, &c.c_err) == 0 &&
	    sh_zfs_set(z, to, "shtetl:kind", "create", &c.c_err) == 0);
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(fact(d, "houses.0.versions.0.run"), "true") &&
	    is(fact(d, "houses.0.versions.0.lake"), "true") &&
	    is(fact(d, "houses.0.versions.0.snapshots"), "1") &&
	    is(fact(d, "houses.0.left"), "1"));
	/* and the own data's: nothing left, no left */
	(void) snprintf(from, sizeof (from), RUN "/data/web@%s", snap);
	(void) snprintf(to, sizeof (to), LAKE "/data/web@%s", snap);
	CHECK(sh_zfs_send(z, from, NULL, to, NULL, NULL, 0, &c.c_err) == 0);
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(facts_said(), "") && fact(d, "houses.0.left") == NULL);
	/*
	 * FA24: a save, the version and the own data at once: one unit;
	 * a snapshot of the version alone: another; the run's counted
	 */
	v[0] = RC "/" VWEB "@s1";
	v[1] = RUN "/data/web@s1";
	CHECK(sh_zfs_snapshot(z, v, 2, &saved, 1, &c.c_err) == 0);
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(fact(d, "houses.0.left"), "1") &&
	    is(fact(d, "houses.0.versions.0.snapshots"), "2"));
	v[0] = RC "/" VWEB "@s2";
	CHECK(sh_zfs_snapshot(z, v, 1, NULL, 0, &c.c_err) == 0);
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(fact(d, "houses.0.left"), "2") &&
	    is(fact(d, "houses.0.versions.0.snapshots"), "3") &&
	    is(fact(d, "houses.0.versions.0.made"), made));

	/*
	 * FA23: an older version of web the lake alone keeps, first by
	 * when it was made, its two snapshots counted there, none left by
	 * it; db's version on the lake, and one of web's on the run with
	 * no create snapshot, not web's versions
	 */
	CHECK(sh_zfs_create(z, LAKE "/containers/15.1-releng-T-old", &old, 1,
	    &c.c_err) == 0);
	v[0] = LAKE "/containers/15.1-releng-T-old@c";
	CHECK(sh_zfs_snapshot(z, v, 1, &created, 1, &c.c_err) == 0);
	zfake_age(v[0], 3600);
	v[0] = LAKE "/containers/15.1-releng-T-old@d";
	CHECK(sh_zfs_snapshot(z, v, 1, NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LAKE "/containers/15.1-releng-T-db", &other,
	    1, &c.c_err) == 0);
	v[0] = LAKE "/containers/15.1-releng-T-db@c";
	CHECK(sh_zfs_snapshot(z, v, 1, &created, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, RC "/15.1-releng-T-half", &old, 1,
	    &c.c_err) == 0);
	d = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(facts_said(), "") && is(fact(d, "houses.0.versions"),
	    "[2]") && is(fact(d, "houses.0.versions.0.name"),
	    "15.1-releng-T-old") &&
	    fact(d, "houses.0.versions.0.run") == NULL &&
	    is(fact(d, "houses.0.versions.0.lake"), "true") &&
	    is(fact(d, "houses.0.versions.0.snapshots"), "2") &&
	    is(fact(d, "houses.0.versions.1.name"), VWEB) &&
	    is(fact(d, "houses.0.made"), made) &&
	    is(fact(d, "houses.0.left"), "2"));

	/*
	 * FA29: the daemon with a run and no lake (Q-T8): the run's
	 * version alone, its snapshots counted there, none left
	 */
	env.he_lake = NULL;
	d = facts_of(NULL, 0, hs, nh, NULL);
	env.he_lake = LAKE;
	CHECK(is(facts_said(), "") && is(fact(d, "houses.0.versions"),
	    "[1]") && is(fact(d, "houses.0.versions.0.name"), VWEB) &&
	    is(fact(d, "houses.0.versions.0.run"), "true") &&
	    fact(d, "houses.0.versions.0.lake") == NULL &&
	    is(fact(d, "houses.0.versions.0.snapshots"), "3") &&
	    is(fact(d, "houses.0.made"), made) &&
	    fact(d, "houses.0.left") == NULL);
}

/*
 * Family SY (m6-boot-envs; ruled 2026-12-23, Q-Y1 to Q-Y3): box is a
 * system, systems/box its recipe, its versions below run/systems
 * at their own path, the scratch systems; web a container beside it.
 */
static void
test_system(void)
{
	char want[1024], vb[1024];
	const char *text;
	struct stat st;

	(void) snprintf(vb, sizeof (vb), "%s/" VBOX, syss);
	/*
	 * SY2: made as a container is, below run/systems: the copy's tree
	 * cloned, the root box's, canmount as the lake's owner says, the
	 * mountpoint inherited, its own path; mounted there for the recipe's
	 * package and piece, in a chroot of it, the foundation's not again,
	 * and its external piece, told SHTETL_KIND system;
	 * its recipe; the create snapshot, the own data's placeholder too;
	 * then unmounted, with no block and no jail; the beam told
	 */
	fresh();
	beamed = 0;
	CHECK(create("box") == 0 && nh == 1 && pull.asked == 1 &&
	    is(pull.snap, LF "/g@" V));
	lay_in("systems", VBOX);
	deliver(NULL);
	CHECK(is(settle(), "house box active " VBOX "\n") &&
	    is(cap_text(&sys), "") && beamed == 1);
	CHECK(house("box")->h_kind == SH_SYSTEM);
	CHECK(is(origin(RS "/" VBOX), RF "/g@" V) &&
	    is(origin(RS "/" VBOX "/usr/local"), RF "/g/usr/local@" V) &&
	    is(user(RS "/" VBOX, "shtetl:house"), "box"));
	CHECK(is(native(RS "/" VBOX, "canmount"), "noauto") &&
	    is(native(RS "/" VBOX "/usr", "canmount"), "off") &&
	    is(native(RS "/" VBOX "/var", "canmount"), "noauto"));
	CHECK(zfake_local(RS "/" VBOX, "mountpoint") == NULL &&
	    is(native(RS "/" VBOX, "mountpoint"), vb));
	CHECK(is(at(RS "/" VBOX), "") && is(at(RS "/" VBOX "/var"), "") &&
	    is(at(RS "/" VBOX "/usr/local"), ""));
	CHECK(kinds_all(RS "/" VBOX, "create ") &&
	    kinds_all(RUN "/data/box", "create "));
	CHECK(block("box") == NULL);
	(void) snprintf(want, sizeof (want),
	    "chroot %s /bin/sh -e -c echo box\n", vb);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, want) != NULL &&
	    strstr(text, "external box system\n") != NULL &&
	    strstr(text, "install -y -- zsh (resolv.conf)\n") != NULL &&
	    strstr(text, "echo base") == NULL && strstr(text, "jail") == NULL);
	CHECK(sh_zfs_mount(z, RS "/" VBOX, &c.c_err) == 0 &&
	    sh_zfs_mount(z, RS "/" VBOX "/var", &c.c_err) == 0);
	CHECK(stat(scratch_path("systems/" VBOX "/" SH_SHAKEN_HOUSE "/recipe"),
	    &st) == 0 && (st.st_mode & 0777) == 0444);
	CHECK((text = slurp("systems/" VBOX "/" SH_SHAKEN_HOUSE "/recipe")) !=
	    NULL && strstr(text, "zsh") != NULL);

	/*
	 * SY5: started again, a crash having left it mounted at its own
	 * path: active, every version unmounted; no block, no jail
	 */
	(void) unlink(scratch_path("fake.log"));
	restart();
	CHECK(nh == 1 && is(settle(), "house box active " VBOX "\n") &&
	    is(cap_text(&sys), ""));
	CHECK(is(at(RS "/" VBOX), "") && is(at(RS "/" VBOX "/var"), "") &&
	    slurp("fake.log") == NULL && block("box") == NULL);

	/* SY8: saved, as a container is, unmounted; the beam told */
	CHECK(sh_house_save(house("box"), &c.c_err) == 0 && beamed == 2 &&
	    kinds_all(RS "/" VBOX, "create save ") &&
	    kinds_all(RUN "/data/box", "create save "));

	/*
	 * SY15: pkg: no package upgraded, nothing snapshotted, its step
	 * refused and said once (a system's packages wait)
	 */
	cap_reset(&sys);
	CHECK(sh_house_pkg(house("box"), &c.c_err) == 0);
	CHECK(is(settle(), "house box active " VBOX "\n") &&
	    strncmp(cap_text(&sys), "house box: packages: ", 21) == 0 &&
	    slurp("fake.log") == NULL &&
	    kinds_all(RS "/" VBOX, "create save "));

	/*
	 * SY14: a container made beside it: the system's recipe not
	 * read for the views it is owed, nothing said of it
	 */
	cap_reset(&sys);
	CHECK(create("web") == 0);
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "house box active " VBOX "\nhouse web active "
	    VWEB "\n") && is(cap_text(&sys), ""));
	CHECK((text = slurp("logs/web.log")) != NULL &&
	    strstr(text, "box") == NULL);

	/*
	 * SY6: the host running box, its active version booted: nothing of
	 * it unmounted at the start, nothing mounted; active
	 */
	zfake_boot(RS "/" VBOX);
	restart();
	CHECK(is(settle(), "house box active " VBOX "\nhouse web active "
	    VWEB "\n") && is(cap_text(&sys), ""));
	CHECK(is(at(RS "/" VBOX), "/") && is(at(RS "/" VBOX "/var"), "/var") &&
	    is(at(RS "/" VBOX "/usr/local"), "/usr/local") &&
	    is(at(RS "/" VBOX "/usr"), ""));

	/*
	 * OS17: saved where the host runs it, at once and live, as SY8
	 * says; no outer space, nothing unmounted (Q-O4)
	 */
	(void) sleep(1);
	(void) unlink(scratch_path("fake.log"));
	CHECK(sh_house_save(house("box"), &c.c_err) == 0 &&
	    kinds_all(RS "/" VBOX, "create save save ") &&
	    is(status(), "house box active " VBOX "\nhouse web active "
	    VWEB "\n") && slurp("fake.log") == NULL &&
	    is(at(RS "/" VBOX), "/") && is(at(RS "/" VBOX "/var"), "/var"));

	/*
	 * SY7: a version a create cut short, alone, destroyed at once; one
	 * beside box's complete one, by its start's job
	 */
	CHECK(sh_zfs_clone(z, RF "/g@" V, RS "/cut-new", NULL, 0,
	    &c.c_err) == 0 && sh_zfs_set(z, RS "/cut-new", "shtetl:house",
	    "new", &c.c_err) == 0);
	CHECK(sh_zfs_clone(z, RF "/g@" V, RS "/cut-box", NULL, 0,
	    &c.c_err) == 0 && sh_zfs_set(z, RS "/cut-box", "shtetl:house",
	    "box", &c.c_err) == 0);
	restart();
	CHECK(is(settle(), "house box active " VBOX "\nhouse web active "
	    VWEB "\n") && !there(RS "/cut-new") && !there(RS "/cut-box") &&
	    is(cap_text(&sys), "") && is(at(RS "/" VBOX), "/"));

	/* SY3: a name with both recipes: refused, nothing pulled */
	pull.asked = 0;
	CHECK(create("dup") == -1 &&
	    is(cap_text(&c), "dup: a container and a system\n") && nh == 2 &&
	    pull.asked == 0);
}

/* NAME made on g at V, the first house: what the fakes were asked. */
static const char *
ran(const char *name)
{
	char vn[64], want[128];

	(void) snprintf(vn, sizeof (vn), "15.1-releng-T-%s", name);
	(void) snprintf(want, sizeof (want), "house %s active %s\n", name, vn);
	(void) unlink(scratch_path("fake.log"));
	CHECK(create(name) == 0);
	lay(vn);
	deliver(NULL);
	CHECK(is(settle(), want));
	return (slurp("fake.log"));
}

int
main(void)
{
	const struct sh_zprop at = { "mountpoint", config };
	char path[1024], cwd[1024], want[2048], snap[128];
	const char *text;
	struct stat st;

	given = sh_node_new(SH_OBJECT, "t");
	cap_open(&c);
	cap_open(&sys);
	CHECK(sh_zfs_open(&z, &c.c_err) == 0);
	(void) snprintf(path, sizeof (path), "%s/tests/bin:%s",
	    getcwd(cwd, sizeof (cwd)), getenv("PATH"));
	CHECK(setenv("PATH", path, 1) == 0);
	CHECK(setenv("FAKE_LOG", scratch_path("fake.log"), 1) == 0);
	recipe("web", "ver: <16\npkg: nginx\ndatasets {\nwww: /www\n}\n");
	(void) scratch_write("config/containers/web/setup/site.sh", "echo web");
	(void) scratch_write("config/containers/web/jail.options",
	    "allow.raw_sockets;\n");
	/*
	 * Y4: an own dataset below a path the foundation lacks; Y25: srv/x
	 * given before srv
	 */
	recipe("app", "pkg: x\ndatasets {\nvar/db/x: /var/db/x\n"
	    "srv/x: /srv/x\nsrv: /srv\n}\n");
	/* V5: no package */
	recipe("bare", "");
	/* X1 - X4: a layer each; X4 a resolv.conf of its own; X6 a script */
	(void) scratch_write("config/common/c/recipe", "pkg: a\n");
	(void) scratch_write("config/common/c/setup/one.sh", "echo 0");
	recipe("full", "import: common/c\npkg: b\n");
	(void) scratch_write("config/containers/full/setup/one.sh", "echo 1");
	(void) scratch_write("config/containers/full/setup/two.sh", "echo 2");
	(void) scratch_write("config/containers/full/files/etc/mine", "hello");
	(void) scratch_write("config/containers/full/setup-host/ext.sh",
	    "echo \"external $SHTETL_NAME $SHTETL_KIND $SHTETL_ROOT\" "
	    ">> \"$FAKE_LOG\"");
	recipe("named", "pkg: a\n");
	(void) scratch_write("config/containers/named/setup-host/r.sh",
	    "echo mine > \"$SHTETL_ROOT/etc/resolv.conf\"");
	recipe("quizzed", "quiz {\nport {\nask: Which port\n}\npw {\n"
	    "ask: Pass\nnostore\n}\n}\n");
	(void) scratch_write("config/containers/quizzed/setup-host/a.sh",
	    "echo $port $pw $SHTETL_NAME >> \"$HEARD\"");
	(void) scratch_write("config/containers/quizzed/setup/a.sh",
	    "echo $port $pw in$SHTETL_ROOT >> \"$HEARD\"");
	CHECK(setenv("HEARD", scratch_path("heard"), 1) == 0);
	recipe("one", "");
	(void) scratch_write("config/containers/one/setup/only.sh", "true");
	recipe("old", "ver: <15\n");
	/* SY2: a system's recipe; SY3: a name with both */
	(void) scratch_write("config/systems/box/recipe", "pkg: zsh\n");
	(void) scratch_write("config/systems/box/setup/motd.sh", "echo box");
	(void) scratch_write("config/systems/box/setup-host/ext.sh",
	    "echo external $SHTETL_NAME $SHTETL_KIND >> $FAKE_LOG");
	recipe("dup", "");
	(void) scratch_write("config/systems/dup/recipe", "");
	(void) scratch_write("resolv.conf", "nameserver 127.0.0.1\n");
	(void) snprintf(config, sizeof (config), "%s", scratch_path("config"));
	(void) snprintf(conts, sizeof (conts), "%s",
	    scratch_path("containers"));
	(void) snprintf(jails, sizeof (jails), "%s", scratch_path("jails"));
	(void) snprintf(owns, sizeof (owns), "%s", scratch_path("data"));
	(void) snprintf(syss, sizeof (syss), "%s", scratch_path("systems"));
	CHECK(mkdir(scratch_path("logs"), 0755) == 0);
	CHECK((env.he_kq = kqueue()) >= 0);
	env.he_z = z;
	env.he_lake = LAKE;
	env.he_run = RUN;
	(void) snprintf(resolv, sizeof (resolv), "%s",
	    scratch_path("resolv.conf"));
	(void) snprintf(logdir, sizeof (logdir), "%s", scratch_path("logs"));
	env.he_resolv = resolv;
	env.he_logdir = logdir;
	env.he_jails = jails;
	env.he_err = &sys.c_err;
	env.he_pull = asked;
	env.he_beam = told;
	env.he_idle = idle_none;
	/* N18: the snapshot's view the start reads the recipe through */
	(void) snprintf(store, sizeof (store), "%s", scratch_path("zfake"));
	zfake_files(store);

	/*
	 * H2, H1, H5 - H7, H15: web made on g, the run holding none of
	 * it: the pull asked; told, the version cloned, its datasets the
	 * copy's and its own, the recipe's packages and pieces run in a
	 * chroot of it, its recipe, the create
	 * snapshot, placed at <containers>/web
	 */
	fresh();
	CHECK(create("web") == 0 && nh == 1 && pull.asked == 1 &&
	    is(pull.snap, LF "/g@" V));
	CHECK(is(status(), "house web creating pull\n"));
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "house web active " VWEB "\n"));
	CHECK(is(cap_text(&sys), ""));
	CHECK(is(origin(RC "/" VWEB), RF "/g@" V) &&
	    is(origin(RC "/" VWEB "/usr"), RF "/g/usr@" V) &&
	    is(origin(RC "/" VWEB "/usr/local"), RF "/g/usr/local@" V));
	CHECK(is(user(RC "/" VWEB, "shtetl:house"), "web"));
	CHECK(is(native(RC "/" VWEB, "canmount"), "noauto") &&
	    is(native(RC "/" VWEB "/usr", "canmount"), "off") &&
	    is(native(RC "/" VWEB "/usr/local", "canmount"), "noauto"));
	/* CR28: the versions it may roll onto, beside its owner */
	CHECK(is(zfake_local(RC "/" VWEB, "shtetl:ver"), "<16"));
	/*
	 * H5, Y2: its own dataset below data/web, outside the version, the
	 * place in the jail beside it, canmount noauto, mounted on the host;
	 * data/web a placeholder, the house's
	 */
	CHECK(is(native(RC "/" VWEB "/www", "canmount"), "(refused)"));
	CHECK(is(native(RUN "/data/web", "canmount"), "off") &&
	    is(user(RUN "/data/web", "shtetl:house"), "web"));
	CHECK(is(zfake_local(RUN "/data/web/www", "shtetl:at"), "www") &&
	    is(zfake_local(RUN "/data/web/www", "shtetl:in"), "none") &&
	    is(native(RUN "/data/web/www", "canmount"), "noauto"));
	(void) snprintf(want, sizeof (want), "%s/web/www", owns);
	CHECK(sh_zfs_mounted(z, RUN "/data/web/www", path, sizeof (path),
	    &c.c_err) == 1 && is(path, want));
	/*
	 * Y5: the commands see it read-write in the version's tree, after
	 * devfs and before it goes
	 */
	(void) snprintf(want, sizeof (want), "mount -t devfs devfs %s/" VWEB
	    "/dev\nmount -t nullfs %s/web/www %s/" VWEB "/www\n", conts, owns,
	    conts);
	CHECK((text = slurp("fake.log")) != NULL && strstr(text, want) != NULL);
	(void) snprintf(want, sizeof (want), "umount %s/" VWEB "/www\n"
	    "umount %s/" VWEB "/dev\n", conts, conts);
	CHECK(strstr(text, want) != NULL);
	/* H6: nginx installed, resolv.conf lent; site run */
	CHECK((text = slurp("fake.log")) != NULL);
	CHECK(strstr(text, "install -y -- nginx (resolv.conf)\n") != NULL &&
	    strstr(text, "echo web") != NULL);
	/* H7: its recipe in the version, flattened, 0444 */
	CHECK(stat(scratch_path("containers/web/" SH_SHAKEN_HOUSE "/recipe"),
	    &st) == 0 && (st.st_mode & 0777) == 0444);
	CHECK((text = slurp("containers/web/" SH_SHAKEN_HOUSE "/recipe")) !=
	    NULL && strstr(text, "nginx") != NULL);
	/* H1: the create snapshot on every dataset, kind create */
	{
		struct names t, s;
		size_t i;
		int kinds = 0;

		tree(RC "/" VWEB, &t);
		for (i = 0; i < t.n; i++) {
			s.n = 0;
			CHECK(sh_zfs_snapshots(z, t.v[i], name_add, &s,
			    &c.c_err) == 0 && s.n == 1);
			(void) snprintf(path, sizeof (path), "%s@%s", t.v[i],
			    s.v[0]);
			kinds += is(user(path, "shtetl:kind"), "create");
			(void) snprintf(snap, sizeof (snap), "%s", s.v[0]);
			names_free(&s);
		}
		CHECK(kinds == (int)t.n && t.n == 4);
		names_free(&t);
		/* Y6: the own data's too, shtetl:on the origin's guid */
		{
			uint64_t g, txg;
			char on[32];

			CHECK(sh_zfs_snapinfo(z, RF "/g@" V, &g, &txg,
			    &c.c_err) == 0);
			(void) snprintf(on, sizeof (on), "%ju", (uintmax_t)g);
			(void) snprintf(path, sizeof (path), RUN "/data/web@%s",
			    snap);
			CHECK(is(user(path, "shtetl:kind"), "create") &&
			    is(user(path, "shtetl:on"), on));
			(void) snprintf(path, sizeof (path),
			    RUN "/data/web/www@%s", snap);
			CHECK(is(user(path, "shtetl:kind"), "create") &&
			    is(user(path, "shtetl:on"), on));
		}
	}
	/* placed: mounted at <containers>/web, its children below */
	CHECK(is(where(RC "/" VWEB), "/web") &&
	    is(where(RC "/" VWEB "/usr/local"), "/web/usr/local") &&
	    is(where(RC "/" VWEB "/usr"), ""));
	/*
	 * N10, N1, N8: the block written after the place, its path the
	 * version's mount, the recipe's jail.options in it, read through the
	 * create snapshot of var, which holds var/db/shtetl, the root's
	 * holding none of it; jail -c the last step
	 */
	(void) snprintf(want, sizeof (want), "\tpath = \"%s/web\";\n", conts);
	CHECK((text = block("web")) != NULL && strstr(text, want) != NULL);
	/* Y11: the own data's view after the options, its directory made */
	(void) snprintf(want, sizeof (want), "\tallow.raw_sockets;\n"
	    "\tmount += \"%s/web/www %s/web/www nullfs rw 0 0\";\n}\n", owns,
	    conts);
	CHECK(strstr(text, want) != NULL);
	CHECK(stat(scratch_path("containers/web/www"), &st) == 0 &&
	    S_ISDIR(st.st_mode));
	(void) snprintf(want, sizeof (want), "jail -f %s/web.conf -c web\n",
	    jails);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strlen(text) > strlen(want) &&
	    strcmp(text + strlen(text) - strlen(want), want) == 0);
	(void) snprintf(path, sizeof (path), "containers/web/.zfs/snapshot/"
	    "%s/var/db", snap);
	CHECK(stat(scratch_path(path), &st) != 0);
	(void) snprintf(path, sizeof (path), "containers/web/var/.zfs/"
	    "snapshot/%s/db/shtetl/house/recipe", snap);
	CHECK(stat(scratch_path(path), &st) == 0);

	/* H10: web a house already; a recipe not there */
	CHECK(create("web") == -1 && is(cap_text(&c), "web: exists\n"));
	CHECK(create("nope") == -1 && strstr(cap_text(&c), "nope") != NULL &&
	    nh == 1);

	/*
	 * H12, N12, N7: started again: web active, mounted, starting until
	 * its jail is; the block from the create snapshot, not the live
	 * tree, whose recipe's directory was renamed and another
	 * planted in its place
	 */
	(void) snprintf(path, sizeof (path), "%s",
	    scratch_path("containers/web/var/db/shtetl"));
	(void) snprintf(want, sizeof (want), "%s.old", path);
	CHECK(rename(path, want) == 0);
	relay("web/" SH_SHAKEN_HOUSE "/recipe", "");
	relay("web/" SH_SHAKEN_HOUSE "/jail.options", "allow.mount;\n");
	(void) unlink(scratch_path("fake.log"));
	restart();
	CHECK(nh == 1 && is(status(), "house web starting jail\n"));
	CHECK(is(settle(), "house web active " VWEB "\n") &&
	    is(cap_text(&sys), ""));
	CHECK((text = block("web")) != NULL &&
	    strstr(text, "\tallow.raw_sockets;\n") != NULL &&
	    strstr(text, "allow.mount") == NULL);
	/* N14: its jail runs, and is left */
	CHECK(is(slurp("fake.log"), "jls -j web\n"));
	/*
	 * N21: started again with jail.interface in shtetl.conf: in the
	 * block; with a shtetl.conf refused: its start refused, said
	 */
	CHECK(sh_zfs_create(z, "tank/config", &at, 1, &c.c_err) == 0 &&
	    sh_zfs_mount(z, "tank/config", &c.c_err) == 0);
	env.he_config = "tank/config";
	(void) scratch_write("config/shtetl.conf",
	    "jail {\ninterface: rge0\n}\n");
	restart();
	CHECK(is(settle(), "house web active " VWEB "\n") &&
	    is(cap_text(&sys), ""));
	CHECK((text = block("web")) != NULL && strstr(text,
	    "\tinterface = \"rge0\";\n\tallow.raw_sockets;\n") != NULL);
	(void) scratch_write("config/shtetl.conf", "jail {\ncard: x\n}\n");
	restart();
	CHECK(is(settle(), "house web active " VWEB "\n") &&
	    is(cap_text(&sys), "house web: block: shtetl.conf: jail.card: "
	    "invalid key\n"));
	CHECK(unlink(scratch_path("config/shtetl.conf")) == 0);
	env.he_config = NULL;
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web active " VWEB "\n"));
	/*
	 * H12, Y11: unmounted, mounted again at the start, the own data
	 * by the block, on the host
	 */
	CHECK(sh_zfs_unmount(z, RC "/" VWEB "/usr/local", &c.c_err) == 0 &&
	    sh_zfs_unmount(z, RC "/" VWEB "/var", &c.c_err) == 0 &&
	    sh_zfs_unmount(z, RC "/" VWEB, &c.c_err) == 0 &&
	    sh_zfs_unmount(z, RUN "/data/web/www", &c.c_err) == 0);
	restart();
	CHECK(nh == 1 && is(where(RC "/" VWEB), "/web"));
	CHECK(is(settle(), "house web active " VWEB "\n"));
	(void) snprintf(want, sizeof (want), "%s/web/www", owns);
	CHECK(sh_zfs_mounted(z, RUN "/data/web/www", path, sizeof (path),
	    &c.c_err) == 1 && is(path, want));
	/* Y12: a link where the view's directory goes: refused, no jail */
	CHECK(rmdir(scratch_path("containers/web/www")) == 0 &&
	    symlink("/tmp", scratch_path("containers/web/www")) == 0);
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	restart();
	(void) settle();
	CHECK(is(cap_text(&sys), "house web: block: www: a link\n") &&
	    slurp("fake.log") == NULL);
	CHECK(unlink(scratch_path("containers/web/www")) == 0);
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web active " VWEB "\n") &&
	    is(cap_text(&sys), ""));

	/*
	 * H13: an incomplete version beside a complete one, cut short by a
	 * crash: destroyed by the start's job, after the start; web active
	 */
	CHECK(sh_zfs_clone(z, RF "/g@" V, RC "/cut-web", NULL, 0,
	    &c.c_err) == 0 &&
	    sh_zfs_set(z, RC "/cut-web", "shtetl:house", "web",
	    &c.c_err) == 0);
	restart();
	CHECK(nh == 1 && is(settle(), "house web active " VWEB "\n") &&
	    !there(RC "/cut-web"));
	/*
	 * Y7: the own data of a create cut short before any version was
	 * complete: destroyed at the start; web's kept
	 */
	{
		static const struct sh_zprop cut[] = {
			{ "shtetl:house", "cut" }, { "canmount", "off" }
		};

		CHECK(sh_zfs_create(z, RUN "/data/cut", cut, 2,
		    &c.c_err) == 0 && sh_zfs_create(z, RUN "/data/cut/www",
		    NULL, 0, &c.c_err) == 0);
		restart();
		CHECK(nh == 1 && is(settle(), "house web active " VWEB
		    "\n") && !there(RUN "/data/cut") &&
		    there(RUN "/data/web/www"));
	}

	/*
	 * X1 - X4: the host's script first; then devfs, pkg with the host's
	 * resolv.conf lent, the recipe's files, each script in a chroot,
	 * its import's before its own; devfs off; the resolv.conf taken back
	 */
	fresh();
	(void) snprintf(path, sizeof (path), "%s/15.1-releng-T-full", conts);
	text = ran("full");
	(void) snprintf(want, sizeof (want), "external full container %s\n"
	    "mount -t devfs devfs %s/dev\n"
	    "pkg -c %s install -y -- a b (resolv.conf)\n"
	    "chroot %s /bin/sh -e -c echo 0\n"
	    "chroot %s /bin/sh -e -c echo 1\n"
	    "chroot %s /bin/sh -e -c echo 2\n"
	    "umount %s/dev\n", path, path, path, path, path, path, path);
	CHECK(text != NULL && strncmp(text, want, strlen(want)) == 0);
	CHECK(access(scratch_path("containers/full/etc/resolv.conf"),
	    F_OK) != 0 && is(slurp("containers/full/etc/mine"), "hello"));
	/* X4: a resolv.conf of its own: kept, not lent */
	fresh();
	CHECK(ran("named") != NULL &&
	    is(slurp("containers/named/etc/resolv.conf"), "mine\n"));
	/* X6: a script alone: devfs, the chroot, no pkg, nothing lent */
	fresh();
	(void) snprintf(path, sizeof (path), "%s/15.1-releng-T-one", conts);
	text = ran("one");
	(void) snprintf(want, sizeof (want), "mount -t devfs devfs %s/dev\n"
	    "chroot %s /bin/sh -e -c true\numount %s/dev\n", path, path,
	    path);
	CHECK(text != NULL && strncmp(text, want, strlen(want)) == 0);

	/*
	 * QZ8: a question without an answer: told, and the create refused
	 * with nothing asked of the beam; QZ9: an answer that is none, and
	 * one to no question
	 */
	fresh();
	CHECK(create("quizzed") == -1 && nh == 0 && pull.asked == 0 &&
	    is(heard, "port Which port\npw! Pass\n") &&
	    is(cap_text(&c), "quizzed: quiz not answered\n"));
	sh_obj_set(given, "port", sh_node_str("80", 2, "t"), "t");
	CHECK(create("quizzed") == -1 && is(heard, "pw! Pass\n"));
	sh_obj_set(given, "pw", sh_node_str("", 0, "t"), "t");
	CHECK(create("quizzed") == -1 && is(heard, "") &&
	    is(cap_text(&c), "quizzed: quiz.pw: empty\n"));
	CHECK(create("web") == -1 &&
	    is(cap_text(&c), "web: quiz.port: no such question\n"));
	/*
	 * QZ10: made with them: the scripts' environment, both parts';
	 * the answer that is not stored in no word asked of a program, no
	 * log and no file of the version
	 */
	sh_obj_set(given, "pw", sh_node_str("s3cret", 6, "t"), "t");
	CHECK(setenv("FAKE_CHROOT", "run", 1) == 0);
	text = ran("quizzed");
	CHECK(unsetenv("FAKE_CHROOT") == 0);
	CHECK(text != NULL && strstr(text, "s3cret") == NULL);
	CHECK(is(slurp("heard"), "80 s3cret quizzed\n80 s3cret in\n"));
	(void) snprintf(want, sizeof (want), "cd '%s' && grep -q 'answer: 80' "
	    "containers/quizzed/" SH_SHAKEN_HOUSE "/recipe && "
	    "! grep -rq s3cret containers logs jails", scratch_dir);
	CHECK(system(want) == 0);
	sh_node_free(given);
	given = sh_node_new(SH_OBJECT, "t");

	/*
	 * N13, N9: two houses started again, web's recipe gone from
	 * its create snapshot: web's start refused, said, and in its log;
	 * web active still, and app's jail started
	 */
	fresh();
	CHECK(create("web") == 0);
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "house web active " VWEB "\n"));
	CHECK(create("app") == 0);
	lay("15.1-releng-T-app");
	deliver(NULL);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active " VWEB "\n"));
	/*
	 * Y4: var/db/x below placeholders, var the version's: its view at
	 * var/db/x, its directory made in the version's var
	 */
	CHECK(is(native(RUN "/data/app/var", "canmount"), "off") &&
	    is(native(RUN "/data/app/var/db", "canmount"), "off") &&
	    is(native(RUN "/data/app/var/db/x", "canmount"), "noauto"));
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/app/var/db/x "
	    "%s/app/var/db/x nullfs rw 0 0\";\n}\n", owns, conts);
	CHECK((text = block("app")) != NULL && strstr(text, want) != NULL);
	CHECK(stat(scratch_path("containers/app/var/db/x"), &st) == 0);
	/* Y25: made in path order, srv before srv/x, which is in it */
	CHECK(is(native(RUN "/data/app/srv", "canmount"), "noauto") &&
	    is(zfake_local(RUN "/data/app/srv/x", "shtetl:in"), "app:srv") &&
	    is(native(RUN "/data/app/srv/x", "canmount"), "noauto"));
	create_snap(RC "/" VWEB "/var", snap, sizeof (snap));
	(void) snprintf(path, sizeof (path), "containers/web/var/.zfs/"
	    "snapshot/%s/db/shtetl/house/recipe", snap);
	CHECK(unlink(scratch_path(path)) == 0);
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active " VWEB "\n"));
	CHECK(strncmp(cap_text(&sys), "house web: block: ", 18) == 0 &&
	    strstr(cap_text(&sys), "db/shtetl/house") != NULL);
	CHECK(is(slurp("fake.log"), "jls -j app\n"));
	CHECK((text = slurp("logs/web.log")) != NULL &&
	    strstr(text, "# failed: block: ") != NULL);
	/*
	 * FA27: what web's jail sees, its recipe gone, unread: said
	 * as "house web: why", once, at each read of its facts
	 */
	CHECK(facts_of(NULL, 0, hs, nh, NULL) != NULL &&
	    is(facts_said(), "house web: db/shtetl/house/recipe: No such "
	    "file or directory\n"));

	/*
	 * H18: the actor's start, ZFS refusing one house's mount: said
	 * once, that house failed and left out, the other active and its
	 * jail started; a create of the failed one refused (ruled
	 * 2026-11-05, Q-H1)
	 */
	fresh();
	CHECK(create("web") == 0);
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "house web active " VWEB "\n"));
	CHECK(create("app") == 0);
	lay("15.1-releng-T-app");
	deliver(NULL);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active " VWEB "\n"));
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	zfake_fail("mount");
	restart();
	CHECK(is(settle(), "house app failed\nhouse web active " VWEB "\n"));
	CHECK(is(cap_text(&sys), "house app: zfake: mount failed as asked\n"));
	/* FA28: the failed house's facts what status says, nothing read */
	text = facts_of(NULL, 0, hs, nh, NULL);
	CHECK(is(facts_said(), "") && is(fact(text, "houses.0.state"),
	    "failed") && fact(text, "houses.0.versions") == NULL &&
	    fact(text, "houses.0.jail") == NULL &&
	    fact(text, "houses.0.sees") == NULL &&
	    is(fact(text, "houses.1.jail"), "true"));
	CHECK(is(slurp("fake.log"), "jls -j web\n"));
	CHECK(create("app") == -1 && is(cap_text(&c), "app: exists\n"));
	/*
	 * H19: an incomplete version ZFS will not destroy: cleaned by the
	 * start's job, after the jail, so the house runs on its complete
	 * version all the same, the refusal said once; the next start
	 * destroys it
	 */
	CHECK(sh_zfs_clone(z, RF "/g@" V, RC "/cut-web", NULL, 0,
	    &c.c_err) == 0 &&
	    sh_zfs_set(z, RC "/cut-web", "shtetl:house", "web",
	    &c.c_err) == 0);
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	restart();
	zfake_fail("destroy");
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active " VWEB "\n") && there(RC "/cut-web"));
	CHECK(is(cap_text(&sys), "house web: clean: zfake: destroy failed as "
	    "asked\n"));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "-j app\n") != NULL && strstr(text, "-j web\n") !=
	    NULL);
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active " VWEB "\n") && !there(RC "/cut-web") &&
	    is(cap_text(&sys), ""));

	/* V2: a save of a house being made: refused, nothing taken */
	fresh();
	beamed = 0;
	CHECK(create("web") == 0);
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "web: creating\n"));
	/* V9: a create's end told to the beam */
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "house web active " VWEB "\n") && beamed == 1);
	/* V1: saved: every dataset at once, kind save; the beam told */
	CHECK(sh_house_save(house("web"), &c.c_err) == 0 && beamed == 2 &&
	    kinds_all(RC "/" VWEB, "create save "));
	/* Y8: the own data's with it */
	CHECK(kinds_all(RUN "/data/web", "create save "));
	/*
	 * V4: upgraded: its recipe read from the create snapshot; the
	 * snapshot, kind pkg; upgrading meanwhile; the beam told.
	 * V2: a save while it upgrades refused.
	 */
	(void) unlink(scratch_path("fake.log"));
	CHECK(sh_house_pkg(house("web"), &c.c_err) == 0 &&
	    is(status(), "house web upgrading pkg\n"));
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "web: upgrading\n"));
	CHECK(is(settle(), "house web active " VWEB "\n") && beamed == 3 &&
	    is(cap_text(&sys), ""));
	CHECK(is(slurp("fake.log"), "pkg -j web upgrade -y -- nginx\n") &&
	    kinds_all(RC "/" VWEB, "create save pkg ") &&
	    kinds_all(RUN "/data/web", "create save pkg "));
	/*
	 * V6: pkg failing: said once, active; its snapshot there, told;
	 * a second on, a snapshot's name being its second
	 */
	(void) sleep(1);
	CHECK(setenv("FAKE_FAIL", "pkg", 1) == 0);
	CHECK(sh_house_pkg(house("web"), &c.c_err) == 0);
	CHECK(is(settle(), "house web active " VWEB "\n") &&
	    is(cap_text(&sys), "house web: pkg: exited 1\n") && beamed == 4 &&
	    kinds_all(RC "/" VWEB, "create save pkg pkg "));
	CHECK(unsetenv("FAKE_FAIL") == 0);
	/* V11: the snapshot refused: its words, no pkg run, nothing told */
	(void) unlink(scratch_path("fake.log"));
	zfake_fail("snapshot");
	cap_reset(&sys);
	CHECK(sh_house_pkg(house("web"), &c.c_err) == 0);
	CHECK(is(settle(), "house web active " VWEB "\n") &&
	    is(cap_text(&sys), "house web: snapshot: zfake: snapshot failed "
	    "as asked\n") && slurp("fake.log") == NULL && beamed == 4);
	/* V3: a save ZFS refuses: its words, nothing told */
	zfake_fail("snapshot");
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "zfake: snapshot failed as asked\n") &&
	    beamed == 4);
	/* V5: none: no pkg, no snapshot */
	CHECK(create("bare") == 0);
	lay("15.1-releng-T-bare");
	deliver(NULL);
	CHECK(is(settle(), "house bare active 15.1-releng-T-bare\n"
	    "house web active " VWEB "\n"));
	(void) unlink(scratch_path("fake.log"));
	CHECK(sh_house_pkg(house("bare"), &c.c_err) == 0);
	CHECK(is(settle(), "house bare active 15.1-releng-T-bare\n"
	    "house web active " VWEB "\n") && slurp("fake.log") == NULL &&
	    kinds_all(RC "/15.1-releng-T-bare", "create "));
	/*
	 * Y3: no own dataset: data/bare a placeholder all the same, taken
	 * with every snapshot; no view in its block
	 */
	{
		struct names t;

		tree(RUN "/data/bare", &t);
		CHECK(t.n == 1 && is(native(RUN "/data/bare", "canmount"),
		    "off") && kinds_all(RUN "/data/bare", "create "));
		names_free(&t);
	}
	CHECK((text = block("bare")) != NULL &&
	    strstr(text, "mount +=") == NULL);
	/* V6: its recipe not in the create snapshot: said, no pkg */
	create_snap(RC "/" VWEB "/var", snap, sizeof (snap));
	(void) snprintf(path, sizeof (path), "containers/web/var/.zfs/"
	    "snapshot/%s/db/shtetl/house/recipe", snap);
	(void) snprintf(want, sizeof (want), "%s", scratch_path(path));
	CHECK(rename(want, scratch_path("kept")) == 0);
	cap_reset(&sys);
	CHECK(sh_house_pkg(house("web"), &c.c_err) == 0);
	CHECK(is(settle(), "house bare active 15.1-releng-T-bare\n"
	    "house web active " VWEB "\n") &&
	    strncmp(cap_text(&sys), "house web: packages: ", 21) == 0 &&
	    strstr(cap_text(&sys), "db/shtetl/house") != NULL);
	CHECK(rename(scratch_path("kept"), want) == 0);
	/* V2: started again, and one failed: refused as their state */
	restart();
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "web: starting\n"));
	CHECK(is(settle(), "house bare active 15.1-releng-T-bare\n"
	    "house web active " VWEB "\n"));
	zfake_fail("mount");
	restart();
	(void) settle();
	cap_reset(&c);
	CHECK(sh_house_pkg(house("bare"), &c.c_err) == -1 &&
	    is(cap_text(&c), "bare: failed\n"));

	/*
	 * N11: a create whose jail does not start: said; the version and
	 * the block it wrote destroyed, the house gone
	 */
	fresh();
	CHECK(setenv("FAKE_FAIL", "jail", 1) == 0);
	CHECK(create("web") == 0);
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "") && nh == 0 && !there(RC "/" VWEB) &&
	    !there(RUN "/data/web"));
	CHECK(is(cap_text(&sys), "house web: jail: exited 1\n") &&
	    block("web") == NULL);
	CHECK(unsetenv("FAKE_FAIL") == 0);

	/* H11: a second create of a house being made */
	fresh();
	CHECK(create("web") == 0);
	CHECK(create("web") == -1 && is(cap_text(&c), "web: creating\n"));
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "house web active " VWEB "\n"));

	/* H4: the pull failing: said, the house gone, nothing made */
	fresh();
	CHECK(create("web") == 0);
	deliver("send " LF "/g@" V ": refused");
	CHECK(nh == 0 && is(status(), "") && !there(RC "/" VWEB));
	CHECK(is(cap_text(&sys), "house web: pull: send " LF "/g@" V
	    ": refused\n"));

	/* H8: ver not held: refused, the version destroyed */
	fresh();
	CHECK(create("old") == 0);
	lay("15.1-releng-T-old");
	deliver(NULL);
	CHECK(is(settle(), "") && nh == 0 && !there(RC "/15.1-releng-T-old"));
	CHECK(strstr(cap_text(&sys), "house old: recipe: ") != NULL &&
	    strstr(cap_text(&sys), "ver: releng/15.1 is not <15") != NULL);

	/* H9: a step failing, pkg, then the snapshot: the version gone */
	fresh();
	CHECK(setenv("FAKE_FAIL", "pkg", 1) == 0);
	CHECK(create("web") == 0);
	lay(VWEB);
	deliver(NULL);
	CHECK(is(settle(), "") && nh == 0 && !there(RC "/" VWEB) &&
	    !there(RUN "/data/web"));
	CHECK(strstr(cap_text(&sys), "house web: pkg: ") != NULL &&
	    block("web") == NULL);
	CHECK(unsetenv("FAKE_FAIL") == 0);
	fresh();
	CHECK(create("web") == 0);
	lay(VWEB);
	zfake_fail("snapshot");
	deliver(NULL);
	CHECK(is(settle(), "") && nh == 0 && !there(RC "/" VWEB) &&
	    !there(RUN "/data/web"));
	CHECK(strstr(cap_text(&sys), "house web: snapshot: ") != NULL);

	test_nest();
	test_system();
	test_facts();

	sh_houses_free(hs, nh);
	(void) close(env.he_kq);
	sh_zfs_close(z);
	cap_close(&c);
	cap_close(&sys);
	scratch_clean();
	sh_node_free(given);
	return (0);
}
