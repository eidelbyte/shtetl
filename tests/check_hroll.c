/*
 * Family W of tests/MATRIX.md: a container's roll onto the next version
 * of its foundation the run holds (src/core/house.h, sh_house_roll),
 * the house's side of family O, a restore (sh_house_restore), and a
 * system's of both, family SY's (m6-boot-envs), over
 * the fake ZFS, the fake zfs_rebase (tests/rbfake.h), and the chroot's
 * programs and jail(8) tests/bin's, which log their words. The house
 * is made as tests/check_house.c makes one, the beam's sends the
 * test's, and so is a restore's bringing a version back. The fake
 * keeps no files in a clone or a receive, so what the roll reads is
 * laid where it reads it: the next version's foundation in the
 * copy's snapshot view, and the tree the replay makes where the new
 * version mounts at its own path.
 */

#include <sys/types.h>
#include <sys/event.h>
#include <sys/stat.h>

#include <fcntl.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

#include "check.h"
#include "factread.h"
#include "core/house.h"
#include "core/job.h"
#include "core/prune.h"
#include "core/rebase.h"
#include "core/shake.h"
#include "core/spaces.h"
#include "core/zfs.h"
#include "rbfake.h"
#include "zfake.h"

#define	LAKE	"tank/lake"
#define	RUN	"fast/run"
#define	LF	LAKE "/foundations"
#define	RF	RUN "/foundations"
#define	RC	RUN "/containers"
#define	LC	LAKE "/containers"
#define	V	"15.1-releng-T-create"
#define	V2	"15.1-releng-U-create"
#define	V3	"15.1-releng-W-create"
#define	OLD	RC "/15.1-releng-T-web"
#define	NEW	RC "/15.1-releng-U-web"
#define	RS	RUN "/systems"
#define	LS	LAKE "/systems"
#define	BOLD	RS "/15.1-releng-T-box"
#define	BNEW	RS "/15.1-releng-U-box"

/* A foundation version's recipe, on the branch B. */
#define	FREC(b)								\
	"branch: " b "\nkernel: GENERIC\ndatasets: usr/local\n"

#define	WEB								\
	"ver: <16\npkg: nginx\n"					\
	"datasets {\nwww: /www\nsrv/db: /srv/db\n}\n"
#define	APP								\
	"pkg: x\nrequires {\nweb {\nwww: /www\n}\n}\n"		\
	"datasets {\napp: /www/app\n}\n"

/*
 * Family E: three derived files, two from one source by one script, the
 * third in var and its source in the root; the scripts the test's own,
 * run by tests/bin/chroot with FAKE_CHROOT=run in the root it is given.
 */
#define	PWD	"tr a-z A-Z < etc/master.passwd > etc/pwd.db"
#define	SERV	"tr a-z A-Z < etc/services > var/db/services.db"
#define	DERIVED								\
	"derive {\netc/master.passwd: etc/pwd.db etc/spwd.db\n"	\
	"etc/services: var/db/services.db\n}\n"

/* A resolution as zfs_rebase writes one: N names, U unanswered. */
#define	DOC(n, u, tree)							\
	"#rebase-resolution 5\n#base - 0\n#from - 0\n#onto - 0\n"	\
	"#mode strict\n#names " #n "\n#unanswered " #u "\n/\n" tree "..\n"
#define	ETC(lines)	"    etc/\n" lines "    ..\n"

static struct cap c;
static struct cap sys;		/* the houses' error sink, syslog's */
static struct sh_zfs *z;
static struct sh_houseenv env;
static char conts[1024], copies[1024], logdir[1024];
static char resolv[1024], jails[1024], store[1024], owns[1024];
static char syss[1024];

/* How often the beam was told a version or a snapshot was made. */
static int beamed;

static void
told(void *arg)
{
	(void) arg;
	beamed++;
}

/*
 * Whether a house idle again is asked to take the next version, as the
 * daemon asks it (family Q); not for family W, whose rolls are asked.
 */
static int asking;

/* No answers: no recipe here asks anything. */
static struct sh_node *none;

static struct sh_house **hs;
static size_t nh;
static char config[1024];

/*
 * A version whose tree an ask's roll would make, laid at each ask: the
 * fake keeps no files in a clone, and a start's clean takes away what
 * was laid for one cut short (Q10).
 */
static const char *relay_vn;

static void lay(const char *, const char *);

static void
idle_ask(void *arg)
{
	size_t i;

	(void) arg;
	if (relay_vn != NULL)
		lay(relay_vn, "releng/16.0");
	for (i = 0; asking && i < nh; i++)
		sh_house_next(&hs, &nh, hs[i], config);
}

/* The pull a create asks, for the test to deliver. */
static struct {
	void	(*done)(void *, const char *, const char *);
	void	*arg;
} pull;

static void
asked(void *arg, const char *snap,
    void (*done)(void *, const char *, const char *), void *darg)
{
	(void) arg;
	(void) snap;
	pull.done = done;
	pull.arg = darg;
}

/* The restore a house asks of the beam, for the test to deliver. */
static struct {
	char	top[300];
	char	house[64];
	void	(*done)(void *, const char *, const char *);
	void	*arg;
} rest;

static void
restore_asked(void *arg, const char *top, const char *house,
    void (*done)(void *, const char *, const char *), void *darg)
{
	(void) arg;
	(void) snprintf(rest.top, sizeof (rest.top), "%s", top);
	(void) snprintf(rest.house, sizeof (rest.house), "%s", house);
	rest.done = done;
	rest.arg = darg;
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

/* Whether TEXT ends with END. */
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

	for (; (text = strstr(text, s)) != NULL; text++)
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

/*
 * g's tree at VER sent to the run as the beam sends it: incremental
 * from PREV where the copy holds a dataset at PREV, whole where it holds
 * none; the copy's top given the version's shtetl:branch and, last, its
 * kind, which says it has arrived.
 */
static void
beam(const char *ver, const char *prev)
{
	char from[300], base[300], to[300], had[300];
	const char *rel;
	struct names t;
	size_t i;
	int incr;

	tree(LF "/g", &t);
	for (i = 0; i < t.n; i++) {
		rel = t.v[i] + strlen(LF);
		(void) snprintf(from, sizeof (from), "%s@%s", t.v[i], ver);
		(void) snprintf(to, sizeof (to), RF "%s@%s", rel, ver);
		(void) snprintf(base, sizeof (base), "%s@%s", t.v[i],
		    prev != NULL ? prev : "");
		(void) snprintf(had, sizeof (had), RF "%s@%s", rel,
		    prev != NULL ? prev : "");
		incr = prev != NULL && there(had);
		CHECK(sh_zfs_send(z, from, incr ? base : NULL, to, NULL, NULL,
		    0, &c.c_err) == 0);
	}
	names_free(&t);
	(void) snprintf(to, sizeof (to), RF "/g@%s", ver);
	CHECK(sh_zfs_set(z, to, "shtetl:branch", "releng/15.1",
	    &c.c_err) == 0);
	CHECK(sh_zfs_set(z, to, "shtetl:kind", "create", &c.c_err) == 0);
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

/* Every act run to its end: the houses' status. */
static const char *
settle(void)
{
	while (strstr(status(), " creating ") != NULL ||
	    strstr(status(), " starting ") != NULL ||
	    strstr(status(), " upgrading ") != NULL ||
	    strstr(status(), " rolling ") != NULL ||
	    strstr(status(), " restoring ") != NULL)
		CHECK(one(20000));
	return (status());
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

/* The houses started again from ZFS, as the daemon's start does. */
static void
restart(void)
{
	sh_houses_free(hs, nh);
	cap_reset(&c);
	CHECK(sh_houses_start(&env, &hs, &nh, &c.c_err) == 0);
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

/* Where DS is mounted: its path below the containers', or "". */
static const char *
where(const char *ds)
{
	static char p[1024];

	if (sh_zfs_mounted(z, ds, p, sizeof (p), &c.c_err) != 1)
		return ("");
	if (strncmp(p, conts, strlen(conts)) != 0)
		return (p);
	return (p + strlen(conts));
}

/* The names after the @ of DS's snapshots, oldest first, each ended. */
static const char *
snaps(const char *ds)
{
	static char buf[1024];
	struct names s;
	size_t i;

	s.n = 0;
	buf[0] = '\0';
	CHECK(sh_zfs_snapshots(z, ds, name_add, &s, &c.c_err) == 0);
	for (i = 0; i < s.n; i++) {
		(void) strlcat(buf, s.v[i], sizeof (buf));
		(void) strlcat(buf, " ", sizeof (buf));
	}
	names_free(&s);
	return (buf);
}

/* The name after the @ of DS's Kth snapshot, oldest first, into BUF. */
static void
snap_at(const char *ds, size_t k, char *buf, size_t len)
{
	struct names s;

	s.n = 0;
	CHECK(sh_zfs_snapshots(z, ds, name_add, &s, &c.c_err) == 0 &&
	    s.n > k);
	(void) snprintf(buf, len, "%s", s.v[k]);
	names_free(&s);
}

/* A file under the scratch directory, laid anew with TEXT. */
static void
relay(const char *rel, const char *text)
{
	(void) unlink(scratch_path(rel));
	(void) scratch_write(rel, text);
}

/*
 * What the version VN's tree holds, laid where it mounts at its own
 * path, below the scratch DIR, containers or systems: its foundation's
 * recipe, on the branch B, and the etc a chroot lends resolv.conf to.
 */
static void
lay_in(const char *dir, const char *vn, const char *b)
{
	char rel[512];

	(void) snprintf(rel, sizeof (rel), "%s/%s/"
	    SH_SHAKEN_FOUNDATION "/recipe", dir, vn);
	if (strcmp(b, "releng/15.1") == 0)
		relay(rel, FREC("releng/15.1"));
	else
		relay(rel, FREC("releng/16.0"));
	(void) snprintf(rel, sizeof (rel), "%s/%s/etc/motd", dir, vn);
	relay(rel, "\n");
}

static void
lay(const char *vn, const char *b)
{
	lay_in("containers", vn, b);
}

/* Whether web's recipe has its derive scripts (family E). */
static int deriving;

/*
 * The lake and the run, their skeleton, the run's containers and
 * copies below the scratch directory, emptied with the jails' blocks
 * and what tests/bin/jail keeps, and the run's systems; g on the lake
 * at V, its usr a placeholder, var a dataset of its own; web's recipe
 * as made, and box's, a system's; no
 * shtetl.conf; the fakes' failures and the programs' log anew.
 */
static void
fresh(void)
{
	static const struct sh_zprop lake = { "shtetl:space", "lake" };
	static const struct sh_zprop run = { "shtetl:space", "run" };
	static const struct sh_zprop off = { "canmount", "off" };
	struct sh_spaces sp;
	char cmd[8300];

	sh_houses_free(hs, nh);
	hs = NULL;
	nh = 0;
	(void) snprintf(cmd, sizeof (cmd), "rm -rf '%s' '%s' '%s' '%s' '%s' "
	    "'%s' '%s'", conts, copies, jails, store, owns, syss,
	    scratch_path("fake.log.jails"));
	CHECK(system(cmd) == 0 && mkdir(jails, 0755) == 0);
	zfake_reset();
	rbfake_reset();
	(void) unsetenv("FAKE_FAIL");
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
	CHECK(sh_zfs_set(z, RF, "mountpoint", copies, &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RS, "mountpoint", syss, &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RUN "/data", "mountpoint", owns, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g/usr", &off, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g/usr/local", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LF "/g/var", NULL, 0, &c.c_err) == 0);
	take(LF "/g", V, "create");
	(void) snprintf(cmd, sizeof (cmd), "rm -rf '%s'",
	    scratch_path("config/containers"));
	CHECK(system(cmd) == 0);
	relay("config/containers/web/recipe", deriving ? WEB DERIVED : WEB);
	relay("config/containers/web/setup/site.sh", "echo web");
	relay("config/containers/web/jail.options", "allow.raw_sockets;\n");
	if (deriving) {
		relay("config/containers/web/derive/etc/master.passwd", PWD);
		relay("config/containers/web/derive/etc/services", SERV);
	}
	relay("config/containers/app/recipe", "pkg: x\n");
	relay("config/systems/box/recipe", "pkg: zsh\n");
	(void) unlink(scratch_path("config/shtetl.conf"));
	(void) unlink(scratch_path("fake.log"));
	memset(&pull, 0, sizeof (pull));
	memset(&rest, 0, sizeof (rest));
	beamed = 0;
}

/* web made on g at V, the run holding none of it: active. */
static void
made(void)
{
	fresh();
	CHECK(sh_house_create(&hs, &nh, "web", LF "/g", V, &env, config,
	    none, NULL, NULL, &c.c_err) == 0);
	lay("15.1-releng-T-web", "releng/15.1");
	beam(V, NULL);
	cap_reset(&c);
	pull.done(pull.arg, RF "/g@" V, NULL);
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n"));
	CHECK(is(cap_text(&sys), ""));
}

/* web made as made has it, its recipe with derive scripts. */
static void
made_deriving(void)
{
	deriving = 1;
	made();
	deriving = 0;
}

/*
 * NAME made on g at ON, V or V2, beside web, the run's copy of it there
 * already.
 */
static void
beside(const char *name, const char *on)
{
	char vn[300], snap[300], want[400];

	CHECK(sh_house_create(&hs, &nh, name, LF "/g", on, &env, config,
	    none, NULL, NULL, &c.c_err) == 0);
	(void) snprintf(vn, sizeof (vn), "%.*s%s",
	    (int)(strlen(on) - strlen("create")), on, name);
	lay(vn, "releng/15.1");
	cap_reset(&c);
	(void) snprintf(snap, sizeof (snap), RF "/g@%s", on);
	pull.done(pull.arg, snap, NULL);
	(void) snprintf(want, sizeof (want), "house %s active %s\n", name, vn);
	CHECK(strstr(settle(), want) != NULL);
}

/*
 * V2 made on the lake, a dataset new in it, opt, and sent to the run;
 * its recipe laid in the copy's view of it; the tree the replay makes
 * laid with a foundation's recipe of its own, which W6 holds
 * the roll never reads: its branch is one web's ver refuses.
 */
static void
next(void)
{
	CHECK(sh_zfs_create(z, LF "/g/opt", NULL, 0, &c.c_err) == 0);
	take(LF "/g", V2, "create");
	beam(V2, V);
	relay("copies/g/var/.zfs/snapshot/" V2 "/db/shtetl/foundation/"
	    "recipe", FREC("releng/15.1"));
	lay("15.1-releng-U-web", "releng/16.0");
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&c);
	cap_reset(&sys);
	beamed = 0;
}

/* What the prune says, beam.log's lines. */
static FILE *plog;
static char *plogbuf;
static size_t ploglen;

/*
 * A convergence's prune, as the beam runs it (family O, the revert):
 * the houses' lines at its start, then the keeps at its end, the run
 * keeping 2, the lake 5. 0, or -1 said to c.
 */
static int
pruned(void)
{
	int r;

	cap_reset(&c);
	r = sh_prune_line(z, LAKE, RUN, plog, &c.c_err);
	if (sh_prune(z, LAKE, RUN, 2, 5, plog, &c.c_err) != 0)
		r = -1;
	(void) fflush(plog);
	return (r);
}

/* A convergence of the beam over: every house asked, as the daemon does. */
static void
converged(void)
{
	size_t i;

	for (i = 0; i < nh; i++)
		sh_house_next(&hs, &nh, hs[i], config);
}

/*
 * V3 made on the lake after V2 and sent to the run, its shtetl:branch
 * BRANCH there; what a roll onto it reads laid, as next() lays V2's.
 */
static void
third(const char *branch)
{
	take(LF "/g", V3, "create");
	beam(V3, V2);
	CHECK(sh_zfs_set(z, RF "/g@" V3, "shtetl:branch", branch,
	    &c.c_err) == 0);
	relay("copies/g/var/.zfs/snapshot/" V3 "/db/shtetl/foundation/"
	    "recipe", FREC("releng/15.1"));
	lay("15.1-releng-W-web", "releng/15.1");
}

static int
roll(void)
{
	cap_reset(&c);
	return (sh_house_roll(&hs, &nh, house("web"), config, NULL,
	    &c.c_err));
}

/*
 * W3: web made, saved by hand twice, s1 then s2, with shtetl.conf's
 * roll.depth DEPTH (NULL none), its create snapshot and s1 made AGE
 * seconds older; rolled: the new version's snapshots, the update's
 * left off.
 */
static const char *
depth(const char *depth, int64_t age)
{
	static char got[1024];
	char text[128], snap[300], name[128];

	made();
	if (depth != NULL) {
		(void) snprintf(text, sizeof (text), "roll {\ndepth: %s\n}\n",
		    depth);
		relay("config/shtetl.conf", text);
	}
	take(OLD, "s1", "save");
	take(OLD, "s2", "save");
	if (age > 0) {
		snap_at(OLD, 0, name, sizeof (name));
		(void) snprintf(snap, sizeof (snap), OLD "@%s", name);
		zfake_age(snap, age);
		zfake_age(OLD "@s1", age);
	}
	next();
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));
	(void) snprintf(got, sizeof (got), "%s", snaps(NEW));
	CHECK(strlen(got) > 0);
	got[strlen(got) - 1] = '\0';
	*(strrchr(got, ' ') != NULL ? strrchr(got, ' ') : got) = '\0';
	return (got);
}

/* What an attended roll's person was told at its end. */
static int told_status;
static char told_text[512];

static void
told_done(void *arg, int status, const char *text)
{
	(void) arg;
	told_status = status;
	(void) snprintf(told_text, sizeof (told_text), "%s", text);
}

/*
 * shtetl roll web attended (family Q): the person's terminal, an xterm, a
 * pipe whose write end, *ANSWER, is the test's to answer the picker on,
 * and the file term, where the picker writes; 0, or -1 refused.
 */
static int
attended(int *answer)
{
	struct sh_hattend *a;
	int in[2];

	CHECK((a = calloc(1, sizeof (*a))) != NULL && pipe(in) == 0);
	a->ha_fds[0] = in[0];
	CHECK((a->ha_fds[1] = open(scratch_path("term"), O_WRONLY | O_CREAT |
	    O_TRUNC, 0644)) >= 0);
	a->ha_term = strdup("xterm");
	a->ha_done = told_done;
	*answer = in[1];
	told_status = -1;
	told_text[0] = '\0';
	cap_reset(&c);
	if (sh_house_roll(&hs, &nh, house("web"), config, a, &c.c_err) == 0)
		return (0);
	(void) close(in[0]);
	(void) close(in[1]);
	(void) close(a->ha_fds[1]);
	free(a->ha_term);
	free(a);
	return (-1);
}

/* Until web's roll waits at the picker: no more than 20 s. */
static void
until_picker(void)
{
	time_t end = time(NULL) + 20;

	while (strstr(status(), " rolling picker") == NULL &&
	    time(NULL) < end)
		(void) one(50);
	CHECK(is(status(), "house web rolling picker\n"));
}

/*
 * Until the fake rebaser's record stands on DS, the kqueue handed on:
 * no more than 20 s, however many events come meanwhile.
 */
static void
until_open(const char *ds)
{
	time_t end = time(NULL) + 20;

	while (zfake_local(ds, SH_REBASE_TAG) == NULL && time(NULL) < end)
		(void) one(50);
	CHECK(zfake_local(ds, SH_REBASE_TAG) != NULL);
}

/*
 * Until the fake rebaser's record is gone from DS, the kqueue not
 * handed on: the run done, the job not yet told. No more than 20 s.
 */
static void
until_closed(const char *ds)
{
	time_t end = time(NULL) + 20;

	while (zfake_local(ds, SH_REBASE_TAG) != NULL && time(NULL) < end)
		(void) usleep(50000);
	CHECK(zfake_local(ds, SH_REBASE_TAG) == NULL);
}

/* Until fake.log holds S, the kqueue handed on: no more than 20 s. */
static void
until_logged(const char *s)
{
	time_t end = time(NULL) + 20;
	const char *text;

	while (((text = slurp("fake.log")) == NULL || strstr(text, s) ==
	    NULL) && time(NULL) < end)
		(void) one(50);
	CHECK((text = slurp("fake.log")) != NULL && strstr(text, s) != NULL);
}

/* The marker, shtetl:making, as DS itself holds it, or NULL. */
static const char *
marker(const char *ds)
{
	return (zfake_local(ds, "shtetl:making"));
}

/* The shtetl:kind of DS's newest snapshot. */
static const char *
newest_kind(const char *ds)
{
	char list[1024], snap[1300], *at;

	(void) snprintf(list, sizeof (list), "%s", snaps(ds));
	CHECK(strlen(list) > 0);
	list[strlen(list) - 1] = '\0';
	at = strrchr(list, ' ') != NULL ? strrchr(list, ' ') + 1 : list;
	(void) snprintf(snap, sizeof (snap), "%s@%s", ds, at);
	return (user(snap, "shtetl:kind"));
}

/*
 * Family O: web made, its option allow.raw_sockets, then rolled onto
 * V2, that version's option made allow.mlock by hand in its update
 * snapshot, to tell the two versions' recipes apart, the houses' status
 * WANT after: OLD the previous version, NEW the active; OLD's copy on the
 * lake as the beam leaves it, a stand-in holding its shtetl:house,
 * which is all the house reads.
 */
static void
onto_v2(const char *want)
{
	static const struct sh_zprop h = { "shtetl:house", "web" };

	char up[128], rel[512];

	next();
	CHECK(roll() == 0);
	CHECK(is(settle(), want));
	snap_at(NEW, 1, up, sizeof (up));
	(void) snprintf(rel, sizeof (rel), "containers/web/var/.zfs/snapshot/"
	    "%s/db/shtetl/house/jail.options", up);
	relay(rel, "allow.mlock;\n");
	CHECK(sh_zfs_create(z, LC "/15.1-releng-T-web", &h, 1, &c.c_err) ==
	    0);
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&c);
	cap_reset(&sys);
	beamed = 0;
	/*
	 * a restore's final save named by the second, as the roll's is:
	 * the own data takes both (m5-own-line)
	 */
	(void) sleep(1);
}

static void
rolled(void)
{
	made();
	onto_v2("house web active 15.1-releng-U-web\n");
}

/* Whether a restore is given --stop-nested (Q-N2 (c1)). */
static int stop;

/* sh_house_restore of web's version VN on the lake: 0, or -1. */
static int
restore(const char *vn)
{
	cap_reset(&c);
	return (sh_house_restore(&hs, &nh, house("web"), vn, stop, &c.c_err));
}

/* TOP's tree destroyed by hand, children first, snapshots first. */
static void
gone(const char *top)
{
	char snap[600];
	struct names t, s;
	size_t i, k;

	tree(top, &t);
	for (i = t.n; i > 0; i--) {
		s.n = 0;
		CHECK(sh_zfs_snapshots(z, t.v[i - 1], name_add, &s,
		    &c.c_err) == 0);
		for (k = 0; k < s.n; k++) {
			(void) snprintf(snap, sizeof (snap), "%s@%s",
			    t.v[i - 1], s.v[k]);
			CHECK(sh_zfs_destroy(z, snap, &c.c_err) == 0);
		}
		names_free(&s);
		CHECK(sh_zfs_destroy(z, t.v[i - 1], &c.c_err) == 0);
	}
	names_free(&t);
}

/*
 * OLD pruned from the run as the prune leaves it, then laid again as
 * sh_beam_restore leaves it before it tells the house: the copy's
 * datasets clones of g's at V, each canmount=noauto, the top web's, one
 * snapshot of no kind; OLD's recipe laid where its var mounts at
 * its own path, the fake keeping no files in a clone. A version holds
 * none of the house's own data (m5-own-line).
 */
static void
lake_only(void)
{
	static const struct sh_zprop born[2] = {
		{ "canmount", "noauto" }, { "shtetl:house", "web" }
	};
	static const struct sh_zprop noauto = { "canmount", "noauto" };
	static const char *const cp[] = { "", "/usr", "/usr/local", "/var" };
	static char snap[16][300];
	char a[600], b[600], conf[8192];
	const char *v[16], *text;
	struct names t;
	size_t i;

	CHECK(sh_zfs_mount(z, OLD, &c.c_err) == 0 &&
	    sh_zfs_mount(z, OLD "/var", &c.c_err) == 0);
	CHECK((text = slurp("containers/15.1-releng-T-web/"
	    SH_SHAKEN_HOUSE "/recipe")) != NULL);
	(void) snprintf(conf, sizeof (conf), "%s", text);
	CHECK(sh_zfs_unmount(z, OLD "/var", &c.c_err) == 0 &&
	    sh_zfs_unmount(z, OLD, &c.c_err) == 0);
	gone(OLD);
	for (i = 0; i < 4; i++) {
		(void) snprintf(a, sizeof (a), RF "/g%s@" V, cp[i]);
		(void) snprintf(b, sizeof (b), OLD "%s", cp[i]);
		CHECK(sh_zfs_clone(z, a, b, i == 0 ? born : &noauto,
		    i == 0 ? 2 : 1, &c.c_err) == 0);
	}
	tree(OLD, &t);
	for (i = 0; i < t.n; i++) {
		(void) snprintf(snap[i], sizeof (snap[i]), "%s@r1", t.v[i]);
		v[i] = snap[i];
	}
	CHECK(sh_zfs_snapshot(z, v, t.n, NULL, 0, &c.c_err) == 0);
	names_free(&t);
	relay("containers/15.1-releng-T-web/" SH_SHAKEN_HOUSE "/recipe", conf);
	relay("containers/15.1-releng-T-web/" SH_SHAKEN_HOUSE "/jail.options",
	    "allow.raw_sockets;\n");
}

/*
 * Family NS (m5-nest): web made, then app on V beside it, requiring
 * web's www and mounting its own app in it, at www/app; web given its
 * views, as the queue would when it is next idle (Q-N3 (b)); then web
 * rolled onto V2 as family O has it.
 */
static void
nested(void)
{
	made();
	relay("config/containers/app/recipe", APP);
	beside("app", V);
	sh_house_next(&hs, &nh, house("web"), config);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active 15.1-releng-T-web\n") && is(cap_text(&sys), ""));
	onto_v2("house app active 15.1-releng-T-app\n"
	    "house web active 15.1-releng-U-web\n");
}

/*
 * Family NS, Q-N2 (c1): web made and rolled onto V2, then app made on V2
 * beside it, with a package, mounting its app in web's www, which web's
 * views then take; web saved on V2, so that a revert of web to T goes
 * back to the roll's final save, from before app's directory. No flag.
 */
static void
stranded(void)
{
	made();
	onto_v2("house web active 15.1-releng-U-web\n");
	relay("config/containers/app/recipe", APP);
	beside("app", V2);
	sh_house_next(&hs, &nh, house("web"), config);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") && is(cap_text(&sys), ""));
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == 0);
	/* the revert's final save named by the second, after this one */
	(void) sleep(1);
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	stop = 0;
}

/* The four jail lines of a revert of web holding app, in their order. */
static int
held_order(void)
{
	char l[4][1024];
	const char *v[5];

	(void) snprintf(l[0], sizeof (l[0]), "jail -f %s/app.conf -r app\n",
	    jails);
	(void) snprintf(l[1], sizeof (l[1]), "jail -f %s/web.conf -r web\n",
	    jails);
	(void) snprintf(l[2], sizeof (l[2]), "jail -f %s/web.conf -c web\n",
	    jails);
	(void) snprintf(l[3], sizeof (l[3]), "jail -f %s/app.conf -c app\n",
	    jails);
	v[0] = l[0];
	v[1] = l[1];
	v[2] = l[2];
	v[3] = l[3];
	v[4] = NULL;
	return (in_order(slurp("fake.log"), v));
}

/* Whether DIR, below the scratch directory, is a directory. */
static int
isdir(const char *dir)
{
	struct stat st;

	return (stat(scratch_path(dir), &st) == 0 && S_ISDIR(st.st_mode));
}

/*
 * Family NS: a revert of web that would strand app's view, refused, or
 * holding app with --stop-nested (Q-N2 (c1)); one that strands none
 * holding no one.
 */
static void
test_hold(void)
{
	static const struct sh_zprop app = { "shtetl:house", "app" };
	static const char lost[] = "house web: nested: app sees www/app, "
	    "which the version predates: restore with --stop-nested\n";
	char want[2048], l[4][1024];
	const char *v[6], *text;

	/*
	 * NS9: app rolled onto V2: its pkg's scripts see web's www and
	 * its own www/app read-only, in path order, taken away the other
	 * way round
	 */
	nested();
	lay("15.1-releng-U-app", "releng/16.0");
	cap_reset(&c);
	CHECK(sh_house_roll(&hs, &nh, house("app"), config, NULL,
	    &c.c_err) == 0);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") && is(cap_text(&sys), ""));
	(void) snprintf(l[0], sizeof (l[0]), "mount -t nullfs -o ro "
	    "%s/web/www %s/15.1-releng-U-app/www\n", owns, conts);
	(void) snprintf(l[1], sizeof (l[1]), "mount -t nullfs -o ro "
	    "%s/app/app %s/15.1-releng-U-app/www/app\n", owns, conts);
	(void) snprintf(l[2], sizeof (l[2]), "umount "
	    "%s/15.1-releng-U-app/www/app\n", conts);
	(void) snprintf(l[3], sizeof (l[3]), "umount "
	    "%s/15.1-releng-U-app/www\n", conts);
	v[0] = l[0];
	v[1] = l[1];
	v[2] = " install -y -- x (resolv.conf)\n";
	v[3] = l[2];
	v[4] = l[3];
	v[5] = NULL;
	CHECK(in_order(slurp("fake.log"), v));

	/*
	 * NS32: a chain: php's dataset in app's, which php sees at /a, app's
	 * in web's www;
	 * app saved on V2, then reverted to T, from before php's directory:
	 * php and web, whose views hold php's dataset, refused by name
	 */
	relay("config/containers/php/recipe", "requires {\napp {\napp: /a\n"
	    "}\n}\ndatasets {\nphp: /a/php\n}\n");
	beside("php", V2);
	sh_house_next(&hs, &nh, house("app"), config);
	sh_house_next(&hs, &nh, house("web"), config);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house php active 15.1-releng-U-php\n"
	    "house web active 15.1-releng-U-web\n") && is(cap_text(&sys), ""));
	/* named by the second, after the views job's */
	(void) sleep(1);
	cap_reset(&c);
	CHECK(sh_house_save(house("app"), &c.c_err) == 0);
	(void) sleep(1);
	CHECK(sh_zfs_create(z, LC "/15.1-releng-T-app", &app, 1,
	    &c.c_err) == 0);
	CHECK(sh_house_restore(&hs, &nh, house("app"), "15.1-releng-T-app",
	    0, &c.c_err) == 0);
	rest.done(rest.arg, RC "/15.1-releng-T-app", NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house php active 15.1-releng-U-php\n"
	    "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house app: nested: php sees a/php, web "
	    "sees www/app/php, which the version predates: restore with "
	    "--stop-nested\n"));

	/*
	 * NS27: web reverted, nothing of its data past the line: the check
	 * finds nothing, no one held; NS16: a create that requires web's
	 * data refused meanwhile
	 */
	(void) unlink(scratch_path("fake.log"));
	cap_reset(&sys);
	CHECK(restore("15.1-releng-T-web") == 0 &&
	    is(status(), "house app active 15.1-releng-U-app\n"
	    "house php active 15.1-releng-U-php\n"
	    "house web restoring beam\n"));
	relay("config/containers/late/recipe",
	    "requires {\nweb {\nwww: /www\n}\n}\n");
	cap_reset(&c);
	CHECK(sh_house_create(&hs, &nh, "late", LF "/g", V, &env, config,
	    none, NULL, NULL, &c.c_err) == -1 &&
	    is(cap_text(&c), "requires.web: web is restoring\n") && nh == 3);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house php active 15.1-releng-U-php\n"
	    "house web stalled frozen\n") && is(cap_text(&sys), ""));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -r app\n") == NULL &&
	    strstr(text, " -r php\n") == NULL &&
	    times(slurp("logs/app.log"), "# restart\n") == 0);

	/*
	 * NS27: web saved on V2 and reverted: its trim goes back to the
	 * roll's final save, which holds app's directory: no one held
	 */
	nested();
	CHECK(sh_house_save(house("web"), &c.c_err) == 0);
	(void) sleep(1);
	(void) unlink(scratch_path("fake.log"));
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web stalled frozen\n") && is(cap_text(&sys), ""));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -r app\n") == NULL);

	/*
	 * NS28: the trim's snapshot from before app's directory, no flag:
	 * refused at the check, before any jail is stopped, undone
	 */
	stranded();
	CHECK(restore("15.1-releng-T-web") == 0 &&
	    is(status(), "house app active 15.1-releng-U-app\n"
	    "house web restoring beam\n"));
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), lost));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -r app\n") == NULL &&
	    strstr(text, " -r web\n") == NULL && marker(NEW) == NULL);

	/*
	 * NS29: the same with --stop-nested: app, and php, which requires
	 * www, held from the check, their acts refused; lone, which sees
	 * nothing, not; their jails stopped before web's, started again
	 * after its start, each by a job of its own; the directory back
	 */
	stranded();
	relay("config/containers/php/recipe",
	    "requires {\nweb {\nwww: /www\n}\n}\n");
	relay("config/containers/lone/recipe", "");
	beside("php", V2);
	beside("lone", V2);
	(void) unlink(scratch_path("fake.log"));
	stop = 1;
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(status(), "house app held web\n"
	    "house lone active 15.1-releng-U-lone\n"
	    "house php held web\nhouse web restoring jail\n"));
	cap_reset(&c);
	CHECK(sh_house_save(house("app"), &c.c_err) == -1 &&
	    is(cap_text(&c), "app: held\n"));
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house lone active 15.1-releng-U-lone\n"
	    "house php active 15.1-releng-U-php\n"
	    "house web stalled frozen\n") && is(cap_text(&sys), ""));
	CHECK(held_order() &&
	    times(slurp("logs/app.log"), "# restart\n") == 1 &&
	    times(slurp("logs/php.log"), "# restart\n") == 1 &&
	    times(slurp("logs/lone.log"), "# restart\n") == 0 &&
	    strstr(slurp("fake.log"), " -r lone\n") == NULL);
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/web/www "
	    "%s/app/www nullfs ro 0 0\";\n\tmount += \"%s/app/app "
	    "%s/app/www/app nullfs rw 0 0\";\n}\n", owns, conts, owns, conts);
	CHECK(ends(slurp("jails/app.conf"), want) && isdir("data/web/www/app"));

	/* NS30: app busy at the check: refused, with the flag */
	stranded();
	stop = 1;
	CHECK(sh_house_pkg(house("app"), &c.c_err) == 0);
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house web: nested: app is upgrading\n"));

	/* NS31: the beam refusing: no check, no one held or restarted */
	stranded();
	stop = 1;
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, NULL, "refused");
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house web: restore: refused\n") &&
	    times(slurp("logs/app.log"), "# restart\n") == 0);
	/* NS31: the final save refused, app's jail stopped already */
	stranded();
	stop = 1;
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail("snapshot");
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") &&
	    strstr(cap_text(&sys), "house web: save: ") != NULL);
	CHECK(held_order() && times(slurp("logs/app.log"), "# restart\n") == 1);
	/* NS31: the trim refused, after the update snapshot */
	stranded();
	stop = 1;
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail("rollback");
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web stalled frozen\n") &&
	    is(cap_text(&sys), "house web: trim: zfake: rollback failed as "
	    "asked\n"));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -r app\n") != NULL && ends(text, "-c app\n") &&
	    times(slurp("logs/app.log"), "# restart\n") == 1);

	/*
	 * NS35: app failed, no jail: not counted, the revert done without
	 * the flag; app's next start makes its directory again
	 */
	stranded();
	house("app")->h_state = SH_H_FAILED;
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house app failed\nhouse web stalled frozen\n") &&
	    is(cap_text(&sys), ""));
	restart();
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web stalled frozen\n") && isdir("data/web/www/app"));

	/*
	 * NS14: app reverted: no one held, web's view of app's dataset
	 * surviving its rollback (P7.5); the beam refusing it, undone
	 */
	nested();
	CHECK(sh_zfs_create(z, LC "/15.1-releng-S-app", &app, 1,
	    &c.c_err) == 0);
	cap_reset(&c);
	CHECK(sh_house_restore(&hs, &nh, house("app"), "15.1-releng-S-app",
	    0, &c.c_err) == 0 && is(status(), "house app restoring beam\n"
	    "house web active 15.1-releng-U-web\n"));
	rest.done(rest.arg, NULL, "refused");
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house app: restore: refused\n") &&
	    times(slurp("logs/web.log"), "# views\n") == 1);
}

/* NAME's queue in status, "" for none. */
static const char *
queued(const char *name)
{
	static char *buf;
	size_t len = 0;
	FILE *f;

	free(buf);
	buf = NULL;
	CHECK((f = open_memstream(&buf, &len)) != NULL);
	cap_reset(&c);
	CHECK(sh_house_queued(house(name), f, &c.c_err) == 0);
	(void) fclose(f);
	return (buf != NULL ? buf : "");
}

/*
 * Family ST, a house's queue in status (m7-status): what the queue
 * would take, oldest first, after the version a roll is on or else the
 * active version's origin.
 */
static void
test_queued(void)
{
	static const char *const raw[] = { RF "/g@raw" };

	/* ST9: nothing newer than web's origin, V */
	made();
	CHECK(is(queued("web"), ""));
	/* ST6: frozen, V2 and then V3 newer: both, oldest first */
	CHECK(sh_house_freeze(house("web"), &c.c_err) == 0);
	next();
	CHECK(is(queued("web"), "house web queued " V2 "\n"));
	/* ST7: V3's branch one web's ver refuses; one not arrived */
	third("releng/16.0");
	CHECK(sh_zfs_snapshot(z, raw, 1, NULL, 0, &c.c_err) == 0);
	CHECK(is(queued("web"), "house web queued " V2 "\n"));
	CHECK(sh_zfs_set(z, RF "/g@" V3, "shtetl:branch", "releng/15.1",
	    &c.c_err) == 0);
	CHECK(is(queued("web"), "house web queued " V2 " " V3 "\n"));
	/* ST8: rolled onto V2: V3 alone, under way and after */
	CHECK(roll() == 0);
	CHECK(strncmp(status(), "house web rolling ", 18) == 0 &&
	    is(queued("web"), "house web queued " V3 "\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(queued("web"), "house web queued " V3 "\n"));
	/* ST9: a house asked to be made, with no version yet */
	CHECK(sh_house_create(&hs, &nh, "app", LF "/g", V, &env, config,
	    none, NULL, NULL, &c.c_err) == 0);
	CHECK(is(queued("app"), ""));
}

/*
 * The notifier (family NO): shtetl.conf naming the script laid at
 * config/bin/notify, which writes the number of its arguments and
 * what it read to heard (tests/check_notify.c).
 */
#define	NOTIFY	"notify {\nprogram: bin/notify\n}\n"

/*
 * Until heard holds TEXT, the kqueue handed on: no more than 20 s;
 * then every event left until none comes for half a second.
 */
static void
until_heard(const char *text)
{
	time_t end = time(NULL) + 20;
	const char *got;

	while (((got = slurp("heard")) == NULL || strstr(got, text) == NULL) &&
	    time(NULL) < end)
		(void) one(50);
	CHECK((got = slurp("heard")) != NULL && strstr(got, text) != NULL);
	while (one(500))
		;
}

/*
 * NO6: a freeze, and a restore, which freezes the house, are the
 * person's: no stall to tell, nothing run
 */
static void
test_notices(void)
{
	made();
	relay("config/shtetl.conf", NOTIFY);
	(void) unlink(scratch_path("heard"));
	CHECK(sh_house_freeze(house("web"), &c.c_err) == 0);
	while (one(500))
		;
	CHECK(slurp("heard") == NULL);
	rolled();
	relay("config/shtetl.conf", NOTIFY);
	stop = 0;
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web stalled frozen\n"));
	while (one(500))
		;
	CHECK(slurp("heard") == NULL);
}

/* box, a system, made on g at V, the run holding none of it: active. */
static void
box_made(void)
{
	fresh();
	CHECK(sh_house_create(&hs, &nh, "box", LF "/g", V, &env, config,
	    none, NULL, NULL, &c.c_err) == 0);
	lay_in("systems", "15.1-releng-T-box", "releng/15.1");
	beam(V, NULL);
	cap_reset(&c);
	pull.done(pull.arg, RF "/g@" V, NULL);
	CHECK(is(settle(), "house box active 15.1-releng-T-box\n") &&
	    is(cap_text(&sys), "") && is(where(BOLD), ""));
}

static int
box_roll(void)
{
	cap_reset(&c);
	return (sh_house_roll(&hs, &nh, house("box"), config, NULL,
	    &c.c_err));
}

/*
 * Family SY (m6-boot-envs; ruled 2026-12-23, Q-Y1 to Q-Y3): a system's
 * roll and restore where the host does not run it, and both refused
 * where it does.
 */
static void
test_system(void)
{
	static const struct sh_zprop h = { "shtetl:house", "box" };
	char want[1024], cr[128], fin[128];
	const char *text;

	/*
	 * SY9: box rolled onto V2: nothing of a jail; the old version
	 * mounted at its own path for the replay; the final save; its own
	 * package installed in the new version; both versions unmounted at
	 * the end, each at its own path; the beam told once
	 */
	box_made();
	next();
	lay_in("systems", "15.1-releng-U-box", "releng/15.1");
	CHECK(box_roll() == 0);
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n") &&
	    is(cap_text(&sys), "") && beamed == 1);
	snap_at(BOLD, 0, cr, sizeof (cr));
	(void) snprintf(want, sizeof (want), "zfs_rebase -m -qq --from " BOLD
	    "@%s --onto " RF "/g@" V2 " --result " BNEW "\n", cr);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, want) != NULL && strstr(text, "jail") == NULL &&
	    strstr(text, "jls") == NULL);
	(void) snprintf(want, sizeof (want), "pkg -c %s/15.1-releng-U-box "
	    "install -y -- zsh (resolv.conf)\n", syss);
	CHECK(strstr(text, want) != NULL);
	CHECK(is(newest_kind(BOLD), "save") && is(newest_kind(BNEW), "update"));
	CHECK(is(where(BOLD), "") && is(where(BOLD "/var"), "") &&
	    is(where(BNEW), "") && is(where(BNEW "/var"), "") &&
	    is(where(RF "/g"), ""));
	CHECK(zfake_local(BOLD, "mountpoint") == NULL &&
	    zfake_local(BNEW, "mountpoint") == NULL &&
	    marker(BOLD) == NULL && marker(BNEW) == NULL);

	/*
	 * SY12: V3 arrived: the queue takes nothing of a system, which
	 * status shows queued (ruled 2026-12-23, Q-Y1)
	 */
	third("releng/15.1");
	lay_in("systems", "15.1-releng-W-box", "releng/15.1");
	asking = 1;
	converged();
	CHECK(is(status(), "house box active 15.1-releng-U-box\n") &&
	    is(queued("box"), "house box queued " V3 "\n"));
	asking = 0;

	/*
	 * SY13: BOLD restored from the lake's systems, the run holding it
	 * still: frozen on it, unmounted; BNEW kept at its own path
	 */
	CHECK(sh_zfs_create(z, LS "/15.1-releng-T-box", &h, 1, &c.c_err) == 0);
	(void) sleep(1);
	cap_reset(&c);
	CHECK(sh_house_restore(&hs, &nh, house("box"), "15.1-releng-T-box",
	    0, &c.c_err) == 0 && is(rest.top, LS "/15.1-releng-T-box") &&
	    is(rest.house, "box"));
	rest.done(rest.arg, BOLD, NULL);
	CHECK(is(settle(), "house box stalled frozen\n") &&
	    is(cap_text(&sys), "") && is(newest_kind(BOLD), "update") &&
	    is(where(BOLD), "") && is(where(BNEW), "") && there(BNEW));
	/* the own data's line trimmed back to BOLD's final save (Y17) */
	snap_at(BOLD, 1, fin, sizeof (fin));
	(void) snprintf(want, sizeof (want), "%s %s ", cr, fin);
	CHECK(is(snaps(RUN "/data/box"), want) &&
	    zfake_local(RUN "/data/box", "shtetl:trim") == NULL);

	/*
	 * SY14: web restored, box beside it: box's recipe, its version
	 * unmounted, not read for the nested check (Q-N2 (c1))
	 */
	rolled();
	CHECK(sh_house_create(&hs, &nh, "box", LF "/g", V2, &env, config,
	    none, NULL, NULL, &c.c_err) == 0);
	lay_in("systems", "15.1-releng-U-box", "releng/15.1");
	pull.done(pull.arg, RF "/g@" V2, NULL);
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n"
	    "house web active 15.1-releng-U-web\n"));
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n"
	    "house web stalled frozen\n") && is(cap_text(&sys), ""));

	/*
	 * SY10: a roll failed at its own package: stalled, said once; the
	 * new version destroyed, the old one active and unmounted again
	 */
	box_made();
	next();
	lay_in("systems", "15.1-releng-U-box", "releng/15.1");
	CHECK(setenv("FAKE_FAIL", "pkg", 1) == 0);
	CHECK(box_roll() == 0);
	CHECK(is(settle(), "house box stalled pkg: exited 1\n") &&
	    is(cap_text(&sys), "house box: pkg: exited 1\n"));
	CHECK(!there(BNEW) && is(where(BOLD), "") &&
	    is(where(BOLD "/var"), "") && is(where(RF "/g"), ""));
	(void) unsetenv("FAKE_FAIL");
}

#define	COPY	"shtetl-outer/root"
#define	REROOT	"host md 1073741824\nhost reroot " COPY "\n"
#define	REFUSED	"outer space: hostfake: reroot failed as asked"

/* box restored to VN by the person: sh_house_restore's return. */
static int
box_restore(const char *vn)
{
	cap_reset(&c);
	return (sh_house_restore(&hs, &nh, house("box"), vn, 0, &c.c_err));
}

/*
 * Family OS (m6-outer-space; ruled 2026-12-24, Q-O1 to Q-O5): box's
 * roll and restore where the host runs it, outer space's entry, the
 * act itself the daemon's there; a roll's replay past the entry's
 * snapshot.
 */
static void
test_outer(void)
{
	static const struct sh_zprop h = { "shtetl:house", "box" };
	char want[1024], cr[128], sv[128];
	const char *text;
	int was;

	/*
	 * OS1: box booted, stalled, V2 waiting: its stall lifted; the
	 * roll is the entry, "house box rolling outer space"; its tree
	 * snapshotted, kind outerspace, and copied with the record; init
	 * asked to reroot; box as it was, nothing of a roll's made
	 */
	box_made();
	next();
	CHECK(sh_house_freeze(house("box"), &c.c_err) == 0);
	CHECK(is(settle(), "house box stalled frozen\n"));
	CHECK(sh_zfs_create(z, LS "/15.1-releng-T-box", &h, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, LS "/15.1-releng-U-box", &h, 1, &c.c_err) == 0);
	zfake_boot(BOLD);
	CHECK(setenv("FAKE_ROOT", BOLD, 1) == 0);
	(void) unlink(scratch_path("fake.log"));
	was = beamed;
	CHECK(box_roll() == 0 &&
	    is(status(), "house box rolling outer space\n"));
	/* OS2: busy meanwhile, as ever */
	CHECK(box_roll() == -1 && is(cap_text(&c), "box: rolling\n"));
	CHECK(is(settle(), "house box active 15.1-releng-T-box\n") &&
	    is(cap_text(&sys), "") && is(slurp("fake.log"), REROOT));
	CHECK(is(zfake_local(COPY, "shtetl:act"), "roll") &&
	    is(zfake_local(COPY, "shtetl:act-house"), "box") &&
	    is(zfake_local(COPY, "shtetl:act-from"), BOLD) &&
	    zfake_local(COPY, "shtetl:act-version") == NULL);
	CHECK(is(newest_kind(BOLD), "outerspace") &&
	    is(newest_kind(BOLD "/var"), "outerspace") &&
	    zfake_local(BOLD, "shtetl:stall") == NULL && marker(BOLD) == NULL &&
	    !there(BNEW) && is(where(BOLD), "/") && beamed == was);

	/*
	 * OS3: a restore, the version refused first as ever; then the
	 * entry, "house box restoring outer space", the record's version
	 * the one asked; nothing of a restore's done, the beam not asked
	 */
	CHECK(box_restore("15.1-releng-T-box") == -1 &&
	    is(cap_text(&c), "15.1-releng-T-box: active\n"));
	/* the reboot takes the memory pool away; the next entry's later */
	CHECK(sh_zpool_destroy(z, "shtetl-outer", &c.c_err) == 0);
	(void) sleep(1);
	(void) unlink(scratch_path("fake.log"));
	rest.top[0] = '\0';
	CHECK(box_restore("15.1-releng-U-box") == 0 &&
	    is(status(), "house box restoring outer space\n"));
	CHECK(is(settle(), "house box active 15.1-releng-T-box\n") &&
	    is(cap_text(&sys), "") && is(slurp("fake.log"), REROOT) &&
	    is(rest.top, ""));
	CHECK(is(zfake_local(COPY, "shtetl:act"), "restore") &&
	    is(zfake_local(COPY, "shtetl:act-version"), "15.1-releng-U-box") &&
	    marker(BOLD) == NULL);

	/*
	 * OS6: the reroot refused: what the entry made taken away, its
	 * snapshot kept; a roll stalled as one failed before its update
	 * snapshot, said once, the notifier told; a restore said only
	 */
	/* the reboot takes the memory pool away; the next entry's later */
	CHECK(sh_zpool_destroy(z, "shtetl-outer", &c.c_err) == 0);
	(void) sleep(1);
	relay("config/shtetl.conf", NOTIFY);
	(void) unlink(scratch_path("heard"));
	(void) unlink(scratch_path("fake.log"));
	CHECK(setenv("FAKE_FAIL", "reroot", 1) == 0);
	CHECK(box_roll() == 0);
	CHECK(is(settle(), "house box stalled " REFUSED "\n") &&
	    is(cap_text(&sys), "house box: " REFUSED "\n"));
	(void) sleep(1);
	CHECK(is(slurp("fake.log"), REROOT "host unmd 0\n") &&
	    !there("shtetl-outer") && is(newest_kind(BOLD), "outerspace") &&
	    is(zfake_local(BOLD, "shtetl:stall"), REFUSED));
	while (one(500))
		;
	CHECK((text = slurp("heard")) != NULL &&
	    strstr(text, "house box stalled " REFUSED "\n") != NULL);
	cap_reset(&sys);
	CHECK(box_restore("15.1-releng-U-box") == 0);
	CHECK(is(settle(), "house box stalled " REFUSED "\n") &&
	    is(cap_text(&sys), "house box: " REFUSED "\n") &&
	    !there("shtetl-outer"));
	(void) unsetenv("FAKE_FAIL");
	(void) unsetenv("FAKE_ROOT");

	/*
	 * OS18: box not booted, its version holding an outerspace
	 * snapshot and a save after it, roll.depth 3: the replay takes
	 * the create snapshot, the save and the roll's own final save,
	 * and nothing of the other
	 */
	box_made();
	next();
	lay_in("systems", "15.1-releng-U-box", "releng/15.1");
	take(BOLD, "2026-12-24T00_00_00Z-outerspace", "outerspace");
	(void) sleep(1);
	CHECK(sh_house_save(house("box"), &c.c_err) == 0);
	(void) sleep(1);
	relay("config/shtetl.conf", "roll {\ndepth: 3\n}\n");
	snap_at(BOLD, 0, cr, sizeof (cr));
	snap_at(BOLD, 2, sv, sizeof (sv));
	(void) unlink(scratch_path("fake.log"));
	CHECK(box_roll() == 0);
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n") &&
	    is(cap_text(&sys), ""));
	(void) snprintf(want, sizeof (want), "--from " BOLD "@%s --onto", cr);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, want) != NULL &&
	    strstr(text, "outerspace") == NULL);
	(void) snprintf(want, sizeof (want), "--from " BOLD "@%s ", sv);
	CHECK(strstr(text, want) != NULL);

	/*
	 * OS4, OS5, LD9: box activated, the host on a root no house owns: the
	 * entry, "house box starting outer space", busy meanwhile; its
	 * failure said only; where the host runs box, bootfs alone (LD9)
	 */
	CHECK(sh_zfs_create(z, "fast/host", NULL, 0, &c.c_err) == 0);
	zfake_boot("fast/host");
	CHECK(setenv("FAKE_ROOT", "fast/host", 1) == 0);
	cap_reset(&c);
	CHECK(sh_house_activate(house("box"), &c.c_err) == 0 &&
	    is(status(), "house box starting outer space\n"));
	CHECK(sh_house_activate(house("box"), &c.c_err) == -1 &&
	    is(cap_text(&c), "box: starting\n"));
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n") &&
	    is(cap_text(&sys), "") &&
	    is(zfake_local(COPY, "shtetl:act"), "activate") &&
	    is(zfake_local(COPY, "shtetl:act-house"), "box") &&
	    is(zfake_local(COPY, "shtetl:act-from"), "fast/host") &&
	    is(snaps("fast/host"), ""));
	CHECK(sh_zpool_destroy(z, "shtetl-outer", &c.c_err) == 0);
	(void) sleep(1);
	CHECK(setenv("FAKE_FAIL", "reroot", 1) == 0);
	CHECK(sh_house_activate(house("box"), &c.c_err) == 0);
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n") &&
	    is(cap_text(&sys), "house box: " REFUSED "\n") &&
	    !there("shtetl-outer"));
	(void) unsetenv("FAKE_FAIL");
	zfake_boot(BNEW);
	cap_reset(&c);
	CHECK(sh_house_activate(house("box"), &c.c_err) == 0 &&
	    is(cap_text(&c), "") && is(zfake_bootfs(), BNEW) &&
	    is(status(), "house box active 15.1-releng-U-box\n"));
	(void) unsetenv("FAKE_ROOT");

	/*
	 * SY16: an older version of box booted by hand, its active one
	 * not: its roll and its restore refused, nothing done, box's
	 * freeze kept (ruled 2026-12-25)
	 */
	box_made();
	next();
	lay_in("systems", "15.1-releng-U-box", "releng/15.1");
	CHECK(box_roll() == 0);
	CHECK(is(settle(), "house box active 15.1-releng-U-box\n"));
	if (!there(LS "/15.1-releng-T-box"))
		CHECK(sh_zfs_create(z, LS "/15.1-releng-T-box", &h, 1,
		    &c.c_err) == 0);
	zfake_boot(BOLD);
	CHECK(setenv("FAKE_ROOT", BOLD, 1) == 0);
	CHECK(sh_house_freeze(house("box"), &c.c_err) == 0);
	(void) unlink(scratch_path("fake.log"));
	CHECK(box_roll() == -1 &&
	    is(cap_text(&c), "box: the host runs 15.1-releng-T-box\n"));
	CHECK(box_restore("15.1-releng-T-box") == -1 &&
	    is(cap_text(&c), "box: the host runs 15.1-releng-T-box\n"));
	CHECK(is(status(), "house box stalled frozen\n") &&
	    slurp("fake.log") == NULL && !there("shtetl-outer") &&
	    marker(BNEW) == NULL);
	(void) unsetenv("FAKE_ROOT");
}

#define	DATA	RUN "/data/web"

/* web saved, in a second of its own; the save's name into BUF. */
static const char *
saved(char *buf, size_t len)
{
	char list[1024];

	(void) sleep(1);
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == 0);
	(void) snprintf(list, sizeof (list), "%s", snaps(OLD));
	list[strlen(list) - 1] = '\0';
	(void) snprintf(buf, len, "%s", strrchr(list, ' ') + 1);
	return (buf);
}

/* The saves NAME can go back to, "A B ", as shtetl facts gives them. */
static const char *
offered(const char *name)
{
	static char buf[1024];
	char **v;
	size_t i, n;

	buf[0] = '\0';
	CHECK(sh_house_saves(house(name), &v, &n, &c.c_err) == 0);
	for (i = 0; i < n; i++) {
		(void) strlcat(buf, v[i], sizeof (buf));
		(void) strlcat(buf, " ", sizeof (buf));
		free(v[i]);
	}
	free(v);
	return (buf);
}

/*
 * Family RS (sprint 3, step 13): a restore to a save of the active
 * version.
 */
static void
test_save(void)
{
	char s1[128], s2[128], s3[128], cr[128], want[600];
	const char *os[] = { OLD "@outer", OLD "/var@outer" };
	const char *text;

	/*
	 * RS1, RS2, RS17: web saved three times, taken back to the first:
	 * what came after gone from the version and the data; the jail
	 * stopped, then started; no snapshot taken; not frozen
	 */
	made();
	snap_at(OLD, 0, cr, sizeof (cr));
	CHECK(zfake_put(OLD "/var", "kept") == 0 &&
	    zfake_put(DATA "/www", "kept") == 0);
	(void) saved(s1, sizeof (s1));
	CHECK(zfake_put(OLD "/var", "later") == 0 &&
	    zfake_put(DATA "/www", "later") == 0);
	(void) saved(s2, sizeof (s2));
	(void) saved(s3, sizeof (s3));
	(void) snprintf(want, sizeof (want), "%s %s %s %s ", cr, s1, s2, s3);
	CHECK(is(offered("web"), want));
	CHECK(is(fact(facts_of(NULL, 0, hs, nh, NULL), "houses.0.saves.3"),
	    s3));
	(void) unlink(scratch_path("fake.log"));
	beamed = 0;
	CHECK(restore(s1) == 0);
	CHECK(is(status(), "house web restoring jail\n"));
	CHECK(restore(s1) == -1 && is(cap_text(&c), "web: restoring\n"));
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") && beamed == 1 && rest.top[0] == '\0');
	(void) snprintf(want, sizeof (want), "%s %s ", cr, s1);
	CHECK(is(snaps(OLD), want) && is(snaps(OLD "/var"), want) &&
	    is(snaps(DATA), want) && is(snaps(DATA "/www"), want));
	CHECK(zfake_has(OLD "/var", "kept") && !zfake_has(OLD "/var",
	    "later") && zfake_has(DATA "/www", "kept") &&
	    !zfake_has(DATA "/www", "later"));
	CHECK(zfake_local(OLD, "shtetl:back") == NULL &&
	    is(zfake_local(OLD, "shtetl:lakeback"), s1) &&
	    marker(OLD) == NULL);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -r web\n") != NULL && ends(text, "-c web\n"));

	/*
	 * RS3, RS6, RS16: the newest save, with no lake, web frozen: what
	 * was written since gone, the freeze kept
	 */
	CHECK(zfake_put(DATA "/www", "later") == 0 &&
	    sh_house_freeze(house("web"), &c.c_err) == 0);
	env.he_lake = NULL;
	CHECK(restore("15.1-releng-T-web") == -1 &&
	    is(cap_text(&c), "no lake space\n"));
	CHECK(restore(s1) == 0);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), "") && is(snaps(DATA "/www"), want) &&
	    !zfake_has(DATA "/www", "later"));
	env.he_lake = LAKE;

	/*
	 * RS4, RS1: the create snapshot; outer space's snapshot, of the
	 * version alone, not offered, refused, and destroyed with the rest
	 */
	CHECK(sh_zfs_snapshot(z, os, 2, NULL, 0, &c.c_err) == 0);
	CHECK(is(offered("web"), want));
	CHECK(restore("outer") == -1 &&
	    is(cap_text(&c), "outer: no save to go back to\n"));
	CHECK(restore(cr) == 0);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), ""));
	(void) snprintf(want, sizeof (want), "%s ", cr);
	CHECK(is(snaps(OLD), want) && is(snaps(OLD "/var"), want) &&
	    is(snaps(DATA "/www"), want));

	/*
	 * RS7: a destroy refused: said, the jail not touched; asked again,
	 * done
	 */
	made();
	(void) saved(s1, sizeof (s1));
	(void) saved(s2, sizeof (s2));
	(void) unlink(scratch_path("fake.log"));
	zfake_fail_nth("destroy", 2);
	CHECK(restore(s1) == 0);
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "house web: newer: zfake: destroy failed as "
	    "asked\n") && zfake_local(OLD, "shtetl:back") == NULL);
	CHECK((text = slurp("fake.log")) == NULL ||
	    strstr(text, " -r web\n") == NULL);
	cap_reset(&sys);
	CHECK(restore(s1) == 0);
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), ""));
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(want, sizeof (want), "%s %s ", cr, s1);
	CHECK(is(snaps(OLD), want) && is(snaps(DATA "/www"), want));

	/*
	 * RS8: a rollback refused, the second: the jail not started; the
	 * next start finishes, the version too
	 */
	CHECK(zfake_put(OLD "/var", "later") == 0 &&
	    zfake_put(DATA "/www", "later") == 0);
	(void) unlink(scratch_path("fake.log"));
	zfake_fail_nth("rollback", 2);
	CHECK(restore(s1) == 0);
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "house web: trim: zfake: rollback failed as "
	    "asked\n") && is(zfake_local(OLD, "shtetl:back"), s1));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "-c web\n") == NULL);
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") &&
	    zfake_local(OLD, "shtetl:back") == NULL &&
	    !zfake_has(OLD "/var", "later") &&
	    !zfake_has(DATA "/www", "later"));
	CHECK(ends(slurp("fake.log"), "-c web\n"));

	/*
	 * RS9: the daemon stopped as the jail stops, the saves destroyed
	 * already: the next start keeps what was written
	 */
	(void) saved(s2, sizeof (s2));
	CHECK(zfake_put(DATA "/www", "later") == 0);
	CHECK(restore(s1) == 0 &&
	    is(status(), "house web restoring jail\n"));
	sh_house_stop(house("web"));
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") && is(snaps(DATA "/www"), want) &&
	    zfake_has(DATA "/www", "later"));

	/*
	 * RS10: app's data nested in web's since the save: refused at the
	 * check, nothing destroyed; with the flag, app held and restarted
	 */
	made();
	(void) saved(s1, sizeof (s1));
	relay("config/containers/app/recipe", APP);
	beside("app", V);
	sh_house_next(&hs, &nh, house("web"), config);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active 15.1-releng-T-web\n"));
	(void) saved(s2, sizeof (s2));
	cap_reset(&sys);
	stop = 0;
	CHECK(restore(s1) == 0);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active 15.1-releng-T-web\n") &&
	    strstr(cap_text(&sys), "house web: nested: app sees ") != NULL &&
	    strstr(cap_text(&sys), ", which the save predates: restore with "
	    "--stop-nested\n") != NULL);
	(void) snprintf(want, sizeof (want), DATA "/www@%s", s2);
	CHECK(there(want));
	cap_reset(&sys);
	stop = 1;
	(void) unlink(scratch_path("fake.log"));
	CHECK(restore(s1) == 0 &&
	    strstr(status(), "house app held web\n") != NULL);
	CHECK(is(settle(), "house app active 15.1-releng-T-app\n"
	    "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") && !there(want) && held_order());
	stop = 0;

	/*
	 * RS5, RS1: web rolled: neither its update snapshot, which the data
	 * does not hold, nor the save it was rolled from is offered
	 */
	rolled();
	CHECK(is(offered("web"), ""));
	snap_at(NEW, 1, s1, sizeof (s1));
	snap_at(NEW, 0, s2, sizeof (s2));
	(void) snprintf(want, sizeof (want), "%s: no save to go back to\n",
	    s1);
	CHECK(restore(s1) == -1 && is(cap_text(&c), want));
	(void) snprintf(want, sizeof (want), "%s: no save to go back to\n",
	    s2);
	CHECK(restore(s2) == -1 && is(cap_text(&c), want));

	/*
	 * RS11: box, a system: with no jail; where the host runs it, outer
	 * space's entry, the save its version
	 */
	box_made();
	snap_at(BOLD, 0, s1, sizeof (s1));
	(void) sleep(1);
	CHECK(sh_house_save(house("box"), &c.c_err) == 0);
	(void) unlink(scratch_path("fake.log"));
	CHECK(box_restore(s1) == 0);
	(void) snprintf(want, sizeof (want), "%s ", s1);
	CHECK(is(settle(), "house box active 15.1-releng-T-box\n") &&
	    is(cap_text(&sys), "") && is(snaps(BOLD), want) &&
	    is(where(BOLD), "") && slurp("fake.log") == NULL);
	zfake_boot(BOLD);
	CHECK(setenv("FAKE_ROOT", BOLD, 1) == 0);
	CHECK(box_restore(s1) == 0 &&
	    is(status(), "house box restoring outer space\n"));
	CHECK(is(settle(), "house box active 15.1-releng-T-box\n") &&
	    is(cap_text(&sys), "") &&
	    is(zfake_local(COPY, "shtetl:act"), "restore") &&
	    is(zfake_local(COPY, "shtetl:act-version"), s1) &&
	    zfake_local(BOLD, "shtetl:back") == NULL);
	(void) unsetenv("FAKE_ROOT");
}

int
main(void)
{
	char path[1024], cwd[1024], want[4096], cr[128], fin[128], up[128];
	char l[8][1024];
	const char *v[10], *text;
	char *rp;
	int i;

	none = sh_node_new(SH_OBJECT, "t");
	cap_open(&c);
	cap_open(&sys);
	CHECK(sh_zfs_open(&z, &c.c_err) == 0);
	(void) snprintf(path, sizeof (path), "%s/tests/bin:%s",
	    getcwd(cwd, sizeof (cwd)), getenv("PATH"));
	CHECK(setenv("PATH", path, 1) == 0);
	CHECK(setenv("FAKE_LOG", scratch_path("fake.log"), 1) == 0);
	(void) scratch_write("resolv.conf", "nameserver 127.0.0.1\n");
	(void) snprintf(config, sizeof (config), "%s", scratch_path("config"));
	(void) snprintf(conts, sizeof (conts), "%s",
	    scratch_path("containers"));
	(void) snprintf(copies, sizeof (copies), "%s", scratch_path("copies"));
	(void) snprintf(jails, sizeof (jails), "%s", scratch_path("jails"));
	(void) snprintf(owns, sizeof (owns), "%s", scratch_path("data"));
	(void) snprintf(syss, sizeof (syss), "%s", scratch_path("systems"));
	CHECK(mkdir(scratch_path("logs"), 0755) == 0);
	/* the notifier's script (family NO) */
	(void) scratch_write("config/bin/notify", "#!/bin/sh\n"
	    "{ echo \"args $#\"; cat; } >> \"$NOTIFY_HEARD\"\n");
	CHECK(chmod(scratch_path("config/bin/notify"), 0755) == 0);
	CHECK(setenv("NOTIFY_HEARD", scratch_path("heard"), 1) == 0);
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
	env.he_restore = restore_asked;
	env.he_beam = told;
	env.he_idle = idle_ask;
	(void) snprintf(store, sizeof (store), "%s", scratch_path("zfake"));
	zfake_files(store);
	rbfake_runs(scratch_path("zfs_rebase"));
	CHECK((plog = open_memstream(&plogbuf, &ploglen)) != NULL);

	/*
	 * W1, W5, W6, W19: web rolled onto V2, its recipe in zconfig since
	 * changed, which no roll reads: "rolling jail" at once; the jail
	 * stopped; the final save; the replay per dataset, parent first, the
	 * clone form then the dataset form, each -m -qq; no setup script run
	 * again, its own packages installed, the foundation's not; the jail
	 * started last; the beam told once
	 */
	made();
	next();
	relay("config/containers/web/recipe", "ver: <15\npkg: curl\n");
	CHECK(roll() == 0 && is(status(), "house web rolling jail\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));
	CHECK(is(cap_text(&sys), "") && beamed == 1);
	snap_at(OLD, 0, cr, sizeof (cr));
	snap_at(OLD, 1, fin, sizeof (fin));
	(void) snprintf(l[0], sizeof (l[0]), "%s@%s", OLD, fin);
	CHECK(is(user(l[0], "shtetl:kind"), "save"));
	(void) snprintf(l[0], sizeof (l[0]), "jail -f %s/web.conf -r web\n",
	    jails);
	(void) snprintf(l[1], sizeof (l[1]), "zfs_rebase -m -qq --from " OLD
	    "@%s --onto " RF "/g@" V2 " --result " NEW "\n", cr);
	(void) snprintf(l[2], sizeof (l[2]), "zfs_rebase -m -qq -u -b " OLD
	    "@%s --from " OLD "@%s --onto " NEW " --result %s\n", cr, fin, cr);
	(void) snprintf(l[3], sizeof (l[3]), "zfs_rebase -m -qq --from " OLD
	    "/usr/local@%s --onto " RF "/g/usr/local@" V2 " --result " NEW
	    "/usr/local\n", cr);
	(void) snprintf(l[4], sizeof (l[4]), "pkg -c %s/15.1-releng-U-web "
	    "install -y -- nginx (resolv.conf)\n", conts);
	(void) snprintf(l[5], sizeof (l[5]), "jail -f %s/web.conf -c web\n",
	    jails);
	v[0] = "jls -j web\n";
	v[1] = l[0];
	v[2] = l[1];
	v[3] = l[2];
	v[4] = l[3];
	v[5] = l[4];
	v[6] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	CHECK(ends(text, l[5]));
	CHECK(strstr(text, "echo web") == NULL &&
	    strstr(text, "--abort") == NULL);
	/*
	 * W2: the new version: named for V2 less its kind, then web; a
	 * clone of the copy at V2, each dataset of it, opt new in V2 too;
	 * shtetl:house; canmount noauto, the placeholders off; nothing of
	 * the clone form's left set; its snapshots the replayed saves' but
	 * the last, then the update, kind update
	 */
	CHECK(is(origin(NEW), RF "/g@" V2) &&
	    is(origin(NEW "/usr"), RF "/g/usr@" V2) &&
	    is(origin(NEW "/usr/local"), RF "/g/usr/local@" V2) &&
	    is(origin(NEW "/var"), RF "/g/var@" V2) &&
	    is(origin(NEW "/opt"), RF "/g/opt@" V2));
	CHECK(is(user(NEW, "shtetl:house"), "web"));
	CHECK(is(native(NEW, "canmount"), "noauto") &&
	    is(native(NEW "/usr", "canmount"), "off") &&
	    is(native(NEW "/usr/local", "canmount"), "noauto") &&
	    is(native(NEW "/opt", "canmount"), "noauto"));
	/* CR28: the versions it may roll onto, beside its owner */
	CHECK(is(zfake_local(NEW, "shtetl:ver"), "<16"));
	/*
	 * Y9: the own data no version's, nothing of it cloned: its line
	 * the create's and the final save's, both on V, and no update; the
	 * packages' scripts saw it read-only in the new version's tree
	 */
	CHECK(!there(NEW "/www") && !there(NEW "/srv"));
	(void) snprintf(want, sizeof (want), "%s %s ", cr, fin);
	CHECK(is(snaps(RUN "/data/web/www"), want) &&
	    is(snaps(RUN "/data/web/srv/db"), want) &&
	    is(snaps(RUN "/data/web"), want));
	{
		uint64_t g, txg;
		char on[32];

		CHECK(sh_zfs_snapinfo(z, RF "/g@" V, &g, &txg, &c.c_err) == 0);
		(void) snprintf(on, sizeof (on), "%ju", (uintmax_t)g);
		(void) snprintf(l[0], sizeof (l[0]), RUN "/data/web/www@%s",
		    fin);
		CHECK(is(user(l[0], "shtetl:kind"), "save") &&
		    is(user(l[0], "shtetl:on"), on));
	}
	(void) snprintf(l[0], sizeof (l[0]), "mount -t nullfs -o ro "
	    "%s/web/www %s/15.1-releng-U-web/www\n", owns, conts);
	(void) snprintf(l[1], sizeof (l[1]), "mount -t nullfs -o ro "
	    "%s/web/srv/db %s/15.1-releng-U-web/srv/db\n", owns, conts);
	(void) snprintf(l[2], sizeof (l[2]), "umount "
	    "%s/15.1-releng-U-web/srv/db\n", conts);
	(void) snprintf(l[3], sizeof (l[3]), "umount "
	    "%s/15.1-releng-U-web/www\n", conts);
	/* sorted by path, srv/db first (m5-nest) */
	v[0] = l[1];
	v[1] = l[0];
	v[2] = " install -y -- nginx (resolv.conf)\n";
	v[3] = l[3];
	v[4] = l[2];
	v[5] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	CHECK(zfake_local(NEW, "readonly") == NULL &&
	    zfake_local(NEW, "mountpoint") != NULL &&
	    zfake_local(NEW "/var", "mountpoint") == NULL &&
	    zfake_local(NEW, SH_REBASE_TAG) == NULL &&
	    zfake_local(NEW "/var", SH_REBASE_TAG) == NULL);
	snap_at(NEW, 1, up, sizeof (up));
	(void) snprintf(want, sizeof (want), "%s %s ", cr, up);
	CHECK(is(snaps(NEW), want) && is(snaps(NEW "/var"), want));
	(void) snprintf(want, sizeof (want), "%s ", up);
	CHECK(is(snaps(NEW "/usr"), want) && is(snaps(NEW "/opt"), want));
	(void) snprintf(l[0], sizeof (l[0]), "%s@%s", NEW, up);
	CHECK(is(user(l[0], "shtetl:kind"), "update"));
	/*
	 * W1: the swap: the new at /web, the old back at its own path; W20:
	 * the marker let go there, on neither version
	 */
	(void) snprintf(want, sizeof (want), "%s/15.1-releng-T-web", conts);
	CHECK(is(where(NEW), "/web") &&
	    is(where(NEW "/opt"), "/web/opt") && is(where(OLD), "") &&
	    is(native(OLD, "mountpoint"), want));
	CHECK(marker(OLD) == NULL && marker(NEW) == NULL);
	/* the copy unmounted; its recipe the old version's */
	CHECK(is(where(RF "/g"), "") && is(where(RF "/g/var"), ""));
	CHECK((text = slurp("containers/web/" SH_SHAKEN_HOUSE "/recipe")) !=
	    NULL && strstr(text, "nginx") != NULL &&
	    strstr(text, "curl") == NULL);
	CHECK(is(slurp("containers/web/" SH_SHAKEN_HOUSE "/setup/site.sh"),
	    "echo web"));
	(void) snprintf(want, sizeof (want), "\tpath = \"%s/web\";\n", conts);
	CHECK((text = slurp("jails/web.conf")) != NULL &&
	    strstr(text, want) != NULL);
	(void) snprintf(want, sizeof (want), "\tmount += \"%s/web/www "
	    "%s/web/www nullfs rw 0 0\";\n", owns, conts);
	CHECK(strstr(text, want) != NULL);

	/*
	 * W13: started again, two complete versions: the newest active,
	 * the other left unmounted at its own path. Y14: the trim finds
	 * nothing past the line, the own data's snapshots on V, older
	 * than V2: no rollback asked, which the fake would refuse
	 */
	zfake_fail("rollback");
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(where(OLD), "") && is(where(NEW), "/web") &&
	    is(cap_text(&sys), ""));
	/*
	 * Y14: a snapshot whose shtetl:on is a guid the run's copy does not
	 * hold, and one with none: on the line, kept, no rollback
	 */
	{
		static const struct sh_zprop odd = { "shtetl:on", "12345" };
		const char *const x[] = { RUN "/data/web/www@x" };
		const char *const y[] = { RUN "/data/web/www@y" };

		CHECK(sh_zfs_snapshot(z, x, 1, &odd, 1, &c.c_err) == 0 &&
		    sh_zfs_snapshot(z, y, 1, NULL, 0, &c.c_err) == 0);
		zfake_fail("rollback");
		restart();
		CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
		    is(cap_text(&sys), "") && there(x[0]) && there(y[0]));
		/* the failure asked still armed: no start asked a rollback */
		CHECK(sh_zfs_rollback(z, RUN "/data/web/www", "y",
		    &c.c_err) == -1);
		/*
		 * Y15: a trim cut short, the marker naming fin: what is
		 * newer destroyed, rolled back, the marker let go
		 */
		(void) snprintf(l[0], sizeof (l[0]), RUN "/data/web/www@%s",
		    fin);
		{
			uint64_t g, txg;
			char mk[32];

			CHECK(sh_zfs_snapinfo(z, l[0], &g, &txg,
			    &c.c_err) == 0);
			(void) snprintf(mk, sizeof (mk), "%ju", (uintmax_t)g);
			CHECK(sh_zfs_set(z, RUN "/data/web/www", "shtetl:trim",
			    mk, &c.c_err) == 0);
		}
		restart();
		CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
		    is(cap_text(&sys), "") && !there(x[0]) && !there(y[0]) &&
		    zfake_local(RUN "/data/web/www", "shtetl:trim") == NULL);
		(void) snprintf(want, sizeof (want), "%s %s ", cr, fin);
		CHECK(is(snaps(RUN "/data/web/www"), want));
	}
	/*
	 * W13, H14: a swap a crash cut short, the old version placed again
	 * and the new at its own path, both unmounted: the newest placed
	 * and started, the other given back its own path
	 */
	sh_houses_free(hs, nh);
	hs = NULL;
	nh = 0;
	{
		struct names t;
		size_t k;

		tree(NEW, &t);
		for (k = t.n; k > 0; k--)
			CHECK(sh_zfs_unmount(z, t.v[k - 1], &c.c_err) == 0);
		names_free(&t);
	}
	CHECK(sh_zfs_inherit(z, NEW, "mountpoint", &c.c_err) == 0);
	(void) snprintf(want, sizeof (want), "%s/web", conts);
	CHECK(sh_zfs_set(z, OLD, "mountpoint", want, &c.c_err) == 0);
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(where(NEW), "/web") && is(where(OLD), "") &&
	    zfake_local(OLD, "mountpoint") == NULL);
	CHECK(is(cap_text(&sys), ""));

	/*
	 * W3: roll.depth: every snapshot (0, the built-in); the newest
	 * three; those younger than a day
	 */
	text = depth(NULL, 0);
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(want, sizeof (want), "%s s1 s2", cr);
	CHECK(is(text, want));
	CHECK(is(depth("3", 0), "s1 s2"));
	CHECK(is(depth("1d", 2 * 86400), "s2"));

	/*
	 * W4: a dataset web took from g that V2 lacks, var: stalled before
	 * anything is made, said once; the copy unmounted, the jail started
	 * again; nothing rebased
	 */
	made();
	CHECK(sh_zfs_destroy(z, LF "/g/var@" V, &c.c_err) == 0 &&
	    sh_zfs_destroy(z, LF "/g/var", &c.c_err) == 0);
	next();
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web stalled replay: var: not in " RF "/g@"
	    V2 "\n"));
	CHECK(is(cap_text(&sys), "house web: replay: var: not in " RF "/g@"
	    V2 "\n"));
	CHECK(is(user(OLD, "shtetl:stall"), "replay: var: not in " RF "/g@"
	    V2) && !there(NEW) && marker(OLD) == NULL);
	CHECK(is(where(RF "/g"), "") && is(where(OLD), "/web"));
	(void) snprintf(want, sizeof (want), "jail -f %s/web.conf -c web\n",
	    jails);
	CHECK((text = slurp("fake.log")) != NULL && ends(text, want) &&
	    strstr(text, "zfs_rebase") == NULL);

	/*
	 * W7: a conflict in the root's dataset form: its run aborted, the
	 * pre-apply snapshot rolled back to; the new version destroyed, the
	 * copy unmounted, the old version's jail started again; stalled,
	 * "replay: exited 1", said once
	 */
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web stalled replay: exited 1\n"));
	CHECK(is(cap_text(&sys), "house web: replay: exited 1\n"));
	CHECK(is(user(OLD, "shtetl:stall"), "replay: exited 1") &&
	    !there(NEW) && is(where(RF "/g"), "") && is(where(OLD), "/web"));
	/* W20: the marker let go by the undo, the new version destroyed */
	CHECK(marker(OLD) == NULL);
	v[0] = want;
	v[1] = "zfs_rebase --abort " NEW "\n";
	v[2] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	/*
	 * W10: stalled: active, its jail running; a save as ever; the
	 * stall read again at a start; shtetl roll H clears it and rolls
	 */
	(void) sleep(1);
	CHECK(sh_house_save(house("web"), &c.c_err) == 0);
	CHECK(is(status(), "house web stalled replay: exited 1\n"));
	restart();
	CHECK(is(settle(), "house web stalled replay: exited 1\n"));
	rbfake_reset();
	(void) sleep(1);
	/* the tree the replay makes, gone with the version W7 destroyed */
	lay("15.1-releng-U-web", "releng/16.0");
	CHECK(roll() == 0 && is(status(), "house web rolling jail\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(user(OLD, "shtetl:stall"), "(unset)"));

	/*
	 * W17: the root's dataset form failing part way, its run left in
	 * applying2: aborted twice, the first --abort stepping it back to
	 * the conflicts gate; then destroyed and stalled as W7
	 */
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 3);
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web stalled replay: exited 3\n"));
	CHECK(is(cap_text(&sys), "house web: replay: exited 3\n") &&
	    !there(NEW));
	(void) snprintf(want, sizeof (want), "jail -f %s/web.conf -c web\n",
	    jails);
	v[0] = want;
	v[1] = "zfs_rebase --abort " NEW "\n";
	v[2] = "zfs_rebase --abort " NEW "\n";
	v[3] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	CHECK(strstr(text, "no rebase") == NULL);

	/*
	 * W18: the undo refused, ZFS refusing the new version's destroy
	 * (the second destroy, after the abort's of its pre-apply
	 * snapshot): the old version's jail started all the same, before
	 * it, and stalled; both said once; the next start cleans it up
	 */
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	zfake_fail_nth("destroy", 2);
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web stalled replay: exited 1\n"));
	CHECK(is(cap_text(&sys), "house web: replay: exited 1\n"
	    "house web: undo: zfake: destroy failed as asked\n") &&
	    there(NEW) && is(user(OLD, "shtetl:stall"), "replay: exited 1"));
	v[0] = want;
	v[1] = "zfs_rebase --abort " NEW "\n";
	v[2] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	/* W20: the marker kept while the new version stands, then let go */
	CHECK(is(marker(OLD), NEW));
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web stalled replay: exited 1\n") &&
	    !there(NEW) && is(cap_text(&sys), "") && marker(OLD) == NULL);

	/*
	 * W8: a failure at another step, as W7, its step's words, nothing
	 * to abort: the final save; pkg; the recipe; the update snapshot,
	 * the fifth snapshot of the roll after the final save and the
	 * three dataset forms' pre-apply snapshots
	 */
	for (i = 0; i < 4; i++) {
		static const char *const why[] = {
			"save: zfake: snapshot failed as asked",
			"pkg: exited 1",
			"recipe: ",
			"update: zfake: snapshot failed as asked"
		};

		made();
		next();
		relay("config/shtetl.conf", NOTIFY);
		(void) unlink(scratch_path("heard"));
		if (i == 1)
			CHECK(setenv("FAKE_FAIL", "pkg", 1) == 0);
		if (i == 2)
			relay("containers/15.1-releng-U-web/" SH_SHAKEN_HOUSE,
			    "a file");
		CHECK(roll() == 0);
		if (i == 0)
			zfake_fail("snapshot");
		if (i == 3)
			zfake_fail_nth("snapshot", 5);
		(void) snprintf(want, sizeof (want), "house web stalled %s",
		    why[i]);
		CHECK(strncmp(settle(), want, strlen(want)) == 0);
		(void) snprintf(want, sizeof (want), "house web: %s", why[i]);
		CHECK(strncmp(cap_text(&sys), want, strlen(want)) == 0 &&
		    strchr(cap_text(&sys), '\n') ==
		    cap_text(&sys) + strlen(cap_text(&sys)) - 1);
		CHECK(!there(NEW) && is(where(RF "/g"), "") &&
		    is(where(OLD), "/web"));
		(void) snprintf(want, sizeof (want),
		    "jail -f %s/web.conf -c web\n", jails);
		CHECK((text = slurp("fake.log")) != NULL && ends(text, want) &&
		    strstr(text, "--abort") == NULL);
		(void) unsetenv("FAKE_FAIL");
		/* NO3: the stall's line, as status shows it, to the notifier */
		(void) snprintf(want, sizeof (want),
		    "args 0\nhouse web stalled %s", why[i]);
		until_heard(want);
		CHECK(strchr(slurp("heard") + 7, '\n') ==
		    slurp("heard") + strlen(slurp("heard")) - 1);
	}

	/*
	 * W9: refusals: no newer version on the run; a roll under way,
	 * which a save is refused as; a start under way
	 */
	made();
	CHECK(roll() == -1 && is(cap_text(&c), "web: up to date\n"));
	next();
	CHECK(roll() == 0 && roll() == -1 &&
	    is(cap_text(&c), "web: rolling\n"));
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "web: rolling\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));
	restart();
	CHECK(roll() == -1 && is(cap_text(&c), "web: starting\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));
	CHECK(roll() == -1 && is(cap_text(&c), "web: up to date\n"));

	/*
	 * W11, W15: the daemon stopped in the replay, a clone form's run
	 * open: its result read-only, mountpoint none, the record on it;
	 * at the next start the run aborted, the new version destroyed,
	 * the old one placed and started, no stall, nothing said
	 */
	made();
	next();
	rbfake_end(NEW "/usr/local", -1);
	CHECK(roll() == 0);
	until_open(NEW "/usr/local");
	CHECK(is(status(), "house web rolling replay\n"));
	/*
	 * W1: the copy mounted for the replay but its placeholder, usr: a
	 * copy is noauto, and usr mounted would hide the directory
	 * usr/local mounts on (build run 13)
	 */
	CHECK(where(RF "/g")[0] != '\0' &&
	    where(RF "/g/usr/local")[0] != '\0' && is(where(RF "/g/usr"), ""));
	CHECK(is(zfake_local(NEW "/usr/local", "readonly"), "on") &&
	    is(zfake_local(NEW "/usr/local", "mountpoint"), "none"));
	/*
	 * W20: the marker on OLD's root itself, NEW its value; OLD's
	 * children inherit it, and hold none of their own
	 */
	CHECK(is(marker(OLD), NEW) && marker(OLD "/var") == NULL &&
	    is(user(OLD "/var", "shtetl:making"), NEW) && marker(NEW) == NULL);
	(void) unlink(scratch_path("fake.log"));
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), ""));
	CHECK(!there(NEW) && is(user(OLD, "shtetl:stall"), "(unset)") &&
	    is(where(OLD), "/web") && is(where(RF "/g"), "") &&
	    marker(OLD) == NULL);
	(void) snprintf(want, sizeof (want), "jail -f %s/web.conf -c web\n",
	    jails);
	v[0] = want;
	v[1] = "zfs_rebase --abort " NEW "/usr/local\n";
	v[2] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	/*
	 * W11, W15: and in a dataset form, its run open, the pre-apply
	 * snapshot taken, the record on the version's root: the root
	 * rolled back to it at the next start, then destroyed
	 */
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], -1);
	CHECK(roll() == 0);
	until_open(NEW);
	CHECK(there(l[0]) && is(where(NEW), ""));
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") && !there(NEW) && marker(OLD) == NULL);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "zfs_rebase --abort " NEW "\n") != NULL);

	/*
	 * W21, W20: the daemon stopped with the root's clone form run open,
	 * an attended roll waiting at its conflicts gate: NEW a clone with
	 * the run's record and no shtetl:house, web's by the marker on OLD
	 * alone; at the next start its run aborted, which takes the clone
	 * away, nothing left of it, the marker let go, OLD started, no
	 * stall, nothing said; the next roll runs, its name free
	 */
	{
		int fd;

		made();
		next();
		rbfake_end(NEW, 1);
		CHECK(attended(&fd) == 0);
		until_picker();
		CHECK(is(marker(OLD), NEW) &&
		    zfake_local(NEW, SH_REBASE_TAG) != NULL &&
		    is(user(NEW, "shtetl:house"), "(unset)"));
		(void) unlink(scratch_path("fake.log"));
		restart();
		(void) close(fd);
		CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
		    is(cap_text(&sys), "") && !there(NEW) &&
		    marker(OLD) == NULL &&
		    is(user(OLD, "shtetl:stall"), "(unset)"));
		(void) snprintf(want, sizeof (want),
		    "jail -f %s/web.conf -c web\n", jails);
		v[0] = want;
		v[1] = "zfs_rebase --abort " NEW "\n";
		v[2] = NULL;
		CHECK((text = slurp("fake.log")) != NULL && in_order(text, v) &&
		    times(text, "--abort") == 1);
		rbfake_reset();
		/* the rerun's final save not in the second the first's was */
		(void) sleep(1);
		lay("15.1-releng-U-web", "releng/16.0");
		CHECK(roll() == 0);
		CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
		    is(cap_text(&sys), "") && marker(OLD) == NULL &&
		    is(user(NEW, "shtetl:house"), "web"));
	}

	/*
	 * W22: the daemon stopped between the root's clone form's done and
	 * its placing: NEW read-only, mountpoint none, no record, no
	 * shtetl:house; destroyed at the next start, nothing aborted, the
	 * marker let go
	 */
	made();
	next();
	rbfake_end(NEW, -2);
	CHECK(roll() == 0);
	until_open(NEW);
	until_closed(NEW);
	CHECK(is(zfake_local(NEW, "readonly"), "on") &&
	    is(zfake_local(NEW, "mountpoint"), "none") &&
	    is(user(NEW, "shtetl:house"), "(unset)") && is(marker(OLD), NEW));
	(void) unlink(scratch_path("fake.log"));
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") && !there(NEW) && marker(OLD) == NULL);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "zfs_rebase") == NULL);

	/*
	 * W23: the daemon stopped in the replay before its first run has
	 * made anything: the marker names no dataset; let go at the next
	 * start, nothing aborted or destroyed, OLD started
	 */
	made();
	next();
	rbfake_end(NEW, -3);
	CHECK(roll() == 0);
	until_logged("zfs_rebase -m -qq --from ");
	CHECK(is(marker(OLD), NEW) && !there(NEW));
	(void) unlink(scratch_path("fake.log"));
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), "") && marker(OLD) == NULL &&
	    is(where(OLD), "/web"));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "zfs_rebase") == NULL);

	/*
	 * W12: the swap refused part way, after the update snapshot, the
	 * old version not unmounted (the fourth unmount, after the three
	 * dataset forms'): failed, said once; the next start finishes it,
	 * the new version placed and started. W24: the marker, not let go,
	 * names a complete version: NEW kept, the marker let go
	 */
	made();
	next();
	CHECK(roll() == 0);
	zfake_fail_nth("unmount", 4);
	CHECK(is(settle(), "house web failed\n"));
	CHECK(is(cap_text(&sys), "house web: swap: zfake: unmount failed as "
	    "asked\n"));
	CHECK(roll() == -1 && is(cap_text(&c), "web: failed\n"));
	CHECK(is(marker(OLD), NEW));
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), ""));
	CHECK(is(where(NEW), "/web") && is(where(OLD), "") &&
	    zfake_local(OLD, "mountpoint") == NULL && marker(OLD) == NULL);

	/*
	 * Family Q: every house idle again asked to take the next version,
	 * as the daemon asks it, and a convergence's end asking them all.
	 * Q9, Q1: nothing waiting, nothing done or said; V2 arrived, web
	 * rolls onto it by itself, nothing in syslog
	 */
	asking = 1;
	made();
	converged();
	CHECK(is(status(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), ""));
	next();
	converged();
	CHECK(is(status(), "house web rolling jail\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), ""));

	/* Q2: V2 not arrived yet, its kind not set: not taken; then it is */
	made();
	next();
	CHECK(sh_zfs_inherit(z, RF "/g@" V2, "shtetl:kind", &c.c_err) == 0);
	converged();
	CHECK(is(status(), "house web active 15.1-releng-T-web\n"));
	CHECK(sh_zfs_set(z, RF "/g@" V2, "shtetl:kind", "create",
	    &c.c_err) == 0);
	converged();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));

	/*
	 * Q3: V2 on a branch web's ver refuses, or on none: nothing waits;
	 * then V3, allowed, taken over it; and web's ver changed in
	 * zconfig, V2 taken at the next ask
	 */
	made();
	next();
	CHECK(sh_zfs_set(z, RF "/g@" V2, "shtetl:branch", "releng/16.0",
	    &c.c_err) == 0);
	converged();
	CHECK(is(status(), "house web active 15.1-releng-T-web\n"));
	CHECK(sh_zfs_inherit(z, RF "/g@" V2, "shtetl:branch", &c.c_err) == 0);
	converged();
	CHECK(is(status(), "house web active 15.1-releng-T-web\n") &&
	    is(cap_text(&sys), ""));
	third("releng/15.1");
	converged();
	CHECK(is(settle(), "house web active 15.1-releng-W-web\n") &&
	    !there(NEW));
	made();
	next();
	CHECK(sh_zfs_set(z, RF "/g@" V2, "shtetl:branch", "releng/16.0",
	    &c.c_err) == 0);
	converged();
	CHECK(is(status(), "house web active 15.1-releng-T-web\n"));
	CHECK(sh_zfs_set(z, OLD, "shtetl:ver", "<17", &c.c_err) == 0);
	converged();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));

	/*
	 * Q4: V2 and V3 waiting: one at a time, in order, the end of the
	 * roll onto V2 asking for V3
	 */
	made();
	next();
	third("releng/15.1");
	/*
	 * the second roll a second after the first, or their updates
	 * collide, and its final save a second after the first's, or the
	 * own data's two collide (m5-own-line)
	 */
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), RC "/15.1-releng-W-web@%s", cr);
	rbfake_end(l[0], -2);
	rbfake_end(NEW, -2);
	converged();
	CHECK(is(settle(), "house web active 15.1-releng-W-web\n") &&
	    there(NEW) && is(origin(NEW), RF "/g@" V2) &&
	    is(origin(RC "/15.1-releng-W-web"), RF "/g@" V3));

	/* Q5: web upgrading at the ask: not taken then; at the end, it is */
	made();
	next();
	CHECK(sh_house_pkg(house("web"), &c.c_err) == 0);
	converged();
	CHECK(strstr(status(), " upgrading ") != NULL);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));

	/*
	 * Q7, Q6: an automatic roll's conflict: undone, stalled, said once;
	 * stalled, never taken again by an ask
	 */
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	converged();
	CHECK(is(settle(), "house web stalled replay: exited 1\n"));
	CHECK(is(cap_text(&sys), "house web: replay: exited 1\n"));
	converged();
	CHECK(is(settle(), "house web stalled replay: exited 1\n") &&
	    is(cap_text(&sys), "house web: replay: exited 1\n"));

	/*
	 * Q8: an automatic roll refused before it begins, its log one that
	 * cannot be made: stalled "next: why", said once; not asked again
	 */
	made();
	next();
	CHECK(unlink(scratch_path("logs/web.log")) == 0 &&
	    mkdir(scratch_path("logs/web.log"), 0755) == 0);
	(void) snprintf(l[0], sizeof (l[0]), "next: %s/web.log: Is a "
	    "directory", logdir);
	(void) snprintf(l[1], sizeof (l[1]), "house web stalled %s\n", l[0]);
	(void) snprintf(l[2], sizeof (l[2]), "house web: %s\n", l[0]);
	/* NO4: the queue's stall told to the notifier, once */
	relay("config/shtetl.conf", NOTIFY);
	(void) unlink(scratch_path("heard"));
	converged();
	until_heard("house web stalled next: ");
	CHECK(is(status(), l[1]));
	CHECK(is(cap_text(&sys), l[2]) && is(user(OLD, "shtetl:stall"), l[0]));
	converged();
	CHECK(is(cap_text(&sys), l[2]));
	while (one(500))
		;
	(void) snprintf(want, sizeof (want), "args 0\n%s", l[1]);
	CHECK(is(slurp("heard"), want));
	CHECK(rmdir(scratch_path("logs/web.log")) == 0);

	/*
	 * Q10: the daemon stopped in the replay, a run open: at the next
	 * start the version cleaned (W11), the old one started, then the
	 * roll asked again and run
	 */
	made();
	next();
	rbfake_end(NEW "/usr/local", -1);
	CHECK(roll() == 0);
	until_open(NEW "/usr/local");
	rbfake_reset();
	/* the rerun's final save not in the second the first's was */
	(void) sleep(1);
	relay_vn = "15.1-releng-U-web";
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), ""));
	relay_vn = NULL;

	/*
	 * Q11: web frozen, V2 waiting: stalled "frozen" on its active
	 * version, nothing said; not taken at an ask, nor after a start;
	 * shtetl roll web lifts it and rolls
	 */
	made();
	next();
	CHECK(sh_house_freeze(house("web"), &c.c_err) == 0);
	CHECK(is(status(), "house web stalled frozen\n") &&
	    is(user(OLD, "shtetl:stall"), "frozen") && is(cap_text(&sys), ""));
	converged();
	restart();
	CHECK(is(settle(), "house web stalled frozen\n"));
	CHECK(roll() == 0 && is(settle(), "house web active "
	    "15.1-releng-U-web\n") && is(user(OLD, "shtetl:stall"), "(unset)"));

	/*
	 * Q12: refused while rolling, "web: rolling"; a house stalled
	 * already, frozen again, its stall replaced
	 */
	made();
	next();
	CHECK(roll() == 0);
	cap_reset(&c);
	CHECK(sh_house_freeze(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "web: rolling\n"));
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	CHECK(roll() == 0 && is(settle(), "house web stalled replay: "
	    "exited 1\n"));
	CHECK(sh_house_freeze(house("web"), &c.c_err) == 0 &&
	    is(status(), "house web stalled frozen\n") &&
	    is(user(OLD, "shtetl:stall"), "frozen"));

	/*
	 * Q14, W19: shtetl roll web attended, the root's dataset form
	 * stopping at its conflicts: next the picker, zfs_rebase -c -m -i
	 * the run's pre-apply snapshot (no -qq: the start latched it), on
	 * the person's descriptors, web down meanwhile; answered, the roll
	 * goes on and ends active, the person told 0 and nothing, syslog
	 * nothing
	 */
	{
		int fd;

		made();
		next();
		snap_at(OLD, 0, cr, sizeof (cr));
		(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
		rbfake_end(l[0], 1);
		CHECK(attended(&fd) == 0);
		until_picker();
		CHECK(write(fd, "keep\n", 5) == 5);
		CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
		    told_status == 0 && is(told_text, "") &&
		    is(cap_text(&sys), ""));
		(void) close(fd);
		(void) snprintf(want, sizeof (want),
		    "zfs_rebase -c -m -i %s\n", l[0]);
		CHECK((text = slurp("fake.log")) != NULL &&
		    strstr(text, want) != NULL);

		/*
		 * Q14: answered otherwise: undone, stalled, the person told
		 * zfs_rebase's last line, which was its error's (HO8)
		 */
		made();
		next();
		snap_at(OLD, 0, cr, sizeof (cr));
		(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
		rbfake_end(l[0], 1);
		CHECK(attended(&fd) == 0);
		until_picker();
		CHECK(write(fd, "no\n", 3) == 3);
		rp = sh_rebase_resolution(NEW);
		(void) snprintf(path, sizeof (path), "stalled picker: "
		    "zfs_rebase: 1 name unanswered in the resolution %s", rp);
		free(rp);
		(void) snprintf(want, sizeof (want), "house web %s\n", path);
		CHECK(is(settle(), want) && told_status == 1 &&
		    strncmp(told_text, "web: ", 5) == 0 &&
		    is(told_text + 5, path) && !there(NEW));
		(void) close(fd);

		/*
		 * Q15: the person hung up while the picker waits: the picker
		 * ended, not the roll, which is undone and stalled
		 */
		made();
		next();
		snap_at(OLD, 0, cr, sizeof (cr));
		(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
		rbfake_end(l[0], 1);
		CHECK(attended(&fd) == 0);
		until_picker();
		sh_house_hangup(house("web"));
		CHECK(is(settle(), "house web stalled picker: killed by "
		    "signal 15\n") && told_status == 1 &&
		    is(told_text, "web: stalled picker: killed by signal 15"));
		(void) close(fd);

		/*
		 * Q15: hung up before the conflict: it waits on no one, the
		 * replay's 1 a failure as an unattended roll's
		 */
		made();
		next();
		snap_at(OLD, 0, cr, sizeof (cr));
		(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
		rbfake_end(l[0], 1);
		CHECK(attended(&fd) == 0);
		sh_house_hangup(house("web"));
		CHECK(is(settle(), "house web stalled replay: exited 1\n") &&
		    told_status == 1 &&
		    is(told_text, "web: stalled replay: exited 1"));
		(void) close(fd);
	}

	/*
	 * E5, E9, E11, E12, E15: web's recipe deriving etc/pwd.db and
	 * etc/spwd.db by one script, and var/db/services.db from the
	 * root's etc/services; unattended, the root's clone form stopping at
	 * a conflict on pwd.db, its dataset form at pwd.db and at spwd.db,
	 * answered already, var's clone form at /db/services.db: each
	 * answered keep and taken on to done, the documents gone; after the
	 * replay and the house's own datasets, before the packages, devfs on
	 * the new version's dev and a chroot of its tree each script once,
	 * two; the derived files in the new version what the scripts made
	 * of the sources the replay left there; active, nothing said
	 */
	made_deriving();
	next();
	relay("containers/15.1-releng-U-web/etc/master.passwd",
	    "root:0\nweb:80\n");
	relay("containers/15.1-releng-U-web/etc/services", "http 80\n");
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(NEW, 1);
	rbfake_conflicts(NEW, DOC(1, 1, ETC("        pwd.db conflict 1 -\n")));
	rbfake_end(l[0], 1);
	rbfake_conflicts(l[0], DOC(2, 1, ETC("        pwd.db conflict 1 -\n"
	    "        spwd.db conflict 2 keep\n")));
	rbfake_end(NEW "/var", 1);
	rbfake_conflicts(NEW "/var", DOC(1, 1, "    db/\n"
	    "        services.db conflict 1 -\n    ..\n"));
	CHECK(setenv("FAKE_CHROOT", "run", 1) == 0);
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), ""));
	CHECK(unsetenv("FAKE_CHROOT") == 0);
	(void) snprintf(l[1], sizeof (l[1]), "zfs_rebase -c %s\n", l[0]);
	(void) snprintf(l[2], sizeof (l[2]), "mount -t devfs devfs "
	    "%s/15.1-releng-U-web/dev\n", conts);
	(void) snprintf(l[3], sizeof (l[3]), "chroot %s/15.1-releng-U-web "
	    "/bin/sh -e -c " PWD "\n", conts);
	(void) snprintf(l[4], sizeof (l[4]), "chroot %s/15.1-releng-U-web "
	    "/bin/sh -e -c " SERV "\n", conts);
	(void) snprintf(l[5], sizeof (l[5]), "umount %s/15.1-releng-U-web/"
	    "dev\n", conts);
	v[0] = "zfs_rebase -c " NEW "\n";
	v[1] = l[1];
	v[2] = "zfs_rebase -c " NEW "/var\n";
	v[3] = l[2];
	v[4] = l[3];
	v[5] = l[4];
	v[6] = l[5];
	v[7] = "pkg -c ";
	v[8] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v) &&
	    times(text, "chroot ") == 2);
	CHECK((text = slurp("containers/web/etc/pwd.db")) != NULL &&
	    is(text, "ROOT:0\nWEB:80\n"));
	CHECK((text = slurp("containers/web/var/db/services.db")) != NULL &&
	    is(text, "HTTP 80\n"));
	CHECK(access(scratch_path("zfs_rebase/" NEW "/resolution"), F_OK) !=
	    0 && access(scratch_path("zfs_rebase/" NEW "/var/resolution"),
	    F_OK) != 0);

	/*
	 * E6: a derived path's conflict and another's, unattended: stalled
	 * as W7, said once; nothing taken on, nothing derived
	 */
	made_deriving();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	rbfake_conflicts(l[0], DOC(2, 2, ETC("        motd conflict 1 -\n"
	    "        pwd.db conflict 2 -\n")));
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web stalled replay: exited 1\n") &&
	    is(cap_text(&sys), "house web: replay: exited 1\n") && !there(NEW));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "chroot") == NULL &&
	    strstr(text, "zfs_rebase -c") == NULL);

	/*
	 * E7, E10: attended, the dataset form's conflicts on pwd.db and on
	 * its source, master.passwd: the picker opened on the document with
	 * pwd.db answered keep and master.passwd the person's, who answers
	 * from; the derivation after the picker's done
	 */
	{
		int fd;

		made_deriving();
		next();
		snap_at(OLD, 0, cr, sizeof (cr));
		(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
		rbfake_end(l[0], 1);
		rbfake_conflicts(l[0], DOC(2, 2, ETC("        master.passwd "
		    "conflict 1 -\n        pwd.db conflict 2 -\n")));
		CHECK(attended(&fd) == 0);
		until_picker();
		CHECK(write(fd, "from\n", 5) == 5);
		CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
		    told_status == 0 && is(cap_text(&sys), ""));
		(void) close(fd);
		CHECK((text = slurp("term")) != NULL &&
		    strstr(text, "#unanswered 1\n") != NULL &&
		    strstr(text, " master.passwd conflict 1 -\n") != NULL &&
		    strstr(text, " pwd.db conflict 2 keep\n") != NULL);
		(void) snprintf(l[1], sizeof (l[1]), "zfs_rebase -c -m -i %s\n",
		    l[0]);
		(void) snprintf(l[2], sizeof (l[2]), "chroot "
		    "%s/15.1-releng-U-web /bin/sh -e -c " PWD "\n", conts);
		v[0] = l[1];
		v[1] = l[2];
		v[2] = NULL;
		CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	}

	/*
	 * E8: a derive script failing: the roll's failure, the step named
	 * for its source, said once; undone
	 */
	made_deriving();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	rbfake_conflicts(l[0], DOC(1, 1, ETC("        spwd.db conflict 1 "
	    "-\n")));
	CHECK(setenv("FAKE_FAIL", "chroot", 1) == 0);
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web stalled derive: etc/master.passwd: "
	    "exited 1\n") && is(cap_text(&sys), "house web: derive: "
	    "etc/master.passwd: exited 1\n") && !there(NEW) &&
	    is(user(OLD, "shtetl:stall"), "derive: etc/master.passwd: "
	    "exited 1"));
	CHECK(unsetenv("FAKE_FAIL") == 0);

	/*
	 * E13: a resolution the reader refuses: the replay's failure, the
	 * stall naming the file and the fault, said once; undone, the run
	 * not taken on
	 */
	made();
	next();
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], 1);
	rbfake_conflicts(l[0], DOC(1, 1, ETC("        motd conflict 0 -\n")));
	CHECK(roll() == 0);
	(void) snprintf(want, sizeof (want), "replay: %s/" NEW "/resolution: "
	    "line 10: conflict wants a group number",
	    scratch_path("zfs_rebase"));
	(void) snprintf(l[1], sizeof (l[1]), "house web stalled %s\n", want);
	CHECK(is(settle(), l[1]));
	(void) snprintf(l[1], sizeof (l[1]), "house web: %s\n", want);
	CHECK(is(cap_text(&sys), l[1]) && !there(NEW) &&
	    is(user(OLD, "shtetl:stall"), want));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, "zfs_rebase -c") == NULL);

	/*
	 * Q20: one roll at a time on a copy: web's roll from g's copy under
	 * way, app's asked by hand refused, "app: web is rolling on g", and
	 * left waiting by an ask; web's end asks every house, and app rolls
	 */
	made();
	beside("app", V);
	next();
	lay("15.1-releng-U-app", "releng/16.0");
	snap_at(OLD, 0, cr, sizeof (cr));
	(void) snprintf(l[0], sizeof (l[0]), NEW "@%s", cr);
	rbfake_end(l[0], -2);
	CHECK(roll() == 0);
	until_open(NEW);
	cap_reset(&c);
	CHECK(sh_house_roll(&hs, &nh, house("app"), config, NULL,
	    &c.c_err) == -1 && is(cap_text(&c), "app: web is rolling on g\n"));
	converged();
	CHECK(strstr(status(), "house app active 15.1-releng-T-app\n") != NULL);
	CHECK(is(settle(), "house app active 15.1-releng-U-app\n"
	    "house web active 15.1-releng-U-web\n") && is(cap_text(&sys), ""));

	/*
	 * O2, O9, O15: OLD restored, the run holding it still: "restoring
	 * beam" until the beam tells; O10: refused meanwhile, and a version
	 * of another house, and one the lake does not hold
	 */
	rolled();
	CHECK(restore("15.1-releng-T-web") == 0 &&
	    is(status(), "house web restoring beam\n") &&
	    is(rest.top, LC "/15.1-releng-T-web") && is(rest.house, "web"));
	/* O18: the marker on NEW's root itself, before the beam was asked */
	CHECK(is(marker(NEW), OLD) && marker(NEW "/var") == NULL);
	CHECK(restore("15.1-releng-T-web") == -1 &&
	    is(cap_text(&c), "web: restoring\n"));
	cap_reset(&c);
	CHECK(sh_house_save(house("web"), &c.c_err) == -1 &&
	    is(cap_text(&c), "web: restoring\n"));
	/*
	 * then the placeholders as NEW's, the jail stopped, NEW's final
	 * save, OLD frozen (O26) and its update snapshot, the swap, the
	 * start: frozen on OLD, its block from its update snapshot's
	 * recipe, not NEW's; NEW kept, unmounted, at its own path, for
	 * the prune; the beam told once
	 */
	snap_at(OLD, 0, cr, sizeof (cr));
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), "") && beamed == 1 &&
	    is(user(OLD, "shtetl:stall"), "frozen") && there(NEW));
	/* O18: let go at the swap */
	CHECK(marker(NEW) == NULL && marker(OLD) == NULL);
	(void) snprintf(want, sizeof (want), "%s/15.1-releng-U-web", conts);
	CHECK(is(where(OLD), "/web") &&
	    is(where(OLD "/usr"), "") && is(where(NEW), "") &&
	    is(native(NEW, "mountpoint"), want));
	CHECK(is(newest_kind(OLD), "update") && is(newest_kind(NEW), "save"));
	/*
	 * Y17, Y13: the own data's final save taken with NEW's, on V2, and
	 * trimmed by the start: its line back to OLD's final save, the
	 * marker let go; no update snapshot of it
	 */
	snap_at(OLD, 1, fin, sizeof (fin));
	(void) snprintf(want, sizeof (want), "%s %s ", cr, fin);
	CHECK(is(snaps(RUN "/data/web/www"), want) &&
	    is(snaps(RUN "/data/web"), want) &&
	    zfake_local(RUN "/data/web/www", "shtetl:trim") == NULL &&
	    zfake_local(RUN "/data/web", "shtetl:trim") == NULL);
	CHECK((text = slurp("jails/web.conf")) != NULL &&
	    strstr(text, "allow.raw_sockets;") != NULL &&
	    strstr(text, "allow.mlock;") == NULL);
	(void) snprintf(l[0], sizeof (l[0]), "jail -f %s/web.conf -r web\n",
	    jails);
	(void) snprintf(l[1], sizeof (l[1]), "jail -f %s/web.conf -c web\n",
	    jails);
	v[0] = l[0];
	v[1] = l[1];
	v[2] = NULL;
	CHECK((text = slurp("fake.log")) != NULL && in_order(text, v));
	/*
	 * O7, O25: the next start, the daemon stopped before the
	 * convergence's prune: OLD active by its update snapshot, frozen;
	 * NEW, complete, put back unmounted at its own path, nothing
	 * kept beside ZFS but what the prune reads
	 */
	restart();
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(where(OLD), "/web") && is(where(NEW), "") && there(NEW));
	/* O14, O26: frozen, the queue takes nothing, V2 waiting or not */
	asking = 1;
	converged();
	CHECK(is(status(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), ""));
	asking = 0;
	/*
	 * O28: shtetl roll web before the convergence's prune: onto V2,
	 * whose version's name NEW still holds; zfs_rebase refuses it, and
	 * the undo leaves NEW, complete, not the roll's, whole; web
	 * stalled, OLD started again, the marker let go
	 */
	/* a final save named by the second, as OLD's first one is */
	(void) sleep(1);
	CHECK(roll() == 0);
	CHECK(strncmp(settle(), "house web stalled replay: ", 26) == 0 &&
	    there(NEW) && is(newest_kind(NEW), "save") &&
	    is(where(OLD), "/web") && is(where(NEW), "") &&
	    marker(OLD) == NULL);
	cap_reset(&sys);
	/*
	 * O21, O23: the convergence's prune, NEW's copy on the lake a clone
	 * of g's V2: NEW pruned on the run, past the end of web's line,
	 * then its copy; OLD and its copy kept
	 */
	{
		static const struct sh_zprop web = { "shtetl:house", "web" };

		CHECK(sh_zfs_clone(z, LF "/g@" V2, LC "/15.1-releng-U-web",
		    &web, 1, &c.c_err) == 0);
	}
	CHECK(pruned() == 0 && is(cap_text(&c), "") && !there(NEW) &&
	    !there(LC "/15.1-releng-U-web") && there(OLD) &&
	    there(LC "/15.1-releng-T-web"));
	CHECK(strstr(plogbuf, "# prune " NEW "\n# prune " LC
	    "/15.1-releng-U-web\n") != NULL);
	/*
	 * O27: shtetl roll web then: the stall lifted; onto V2, a fresh
	 * build from OLD's saves, the clone form --from OLD's oldest,
	 * --result NEW's name, free on the run; active on it. O14: read
	 * from the run alone, a copy of web's on V2 put back on the lake,
	 * as a refusal there would leave it (O31), changing nothing
	 */
	{
		static const struct sh_zprop web = { "shtetl:house", "web" };

		CHECK(sh_zfs_clone(z, LF "/g@" V2, LC "/15.1-releng-U-web",
		    &web, 1, &c.c_err) == 0);
	}
	lay("15.1-releng-U-web", "releng/16.0");
	(void) unlink(scratch_path("fake.log"));
	/* a final save named by the second, as the last roll's is */
	(void) sleep(1);
	CHECK(roll() == 0);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "") && is(user(OLD, "shtetl:stall"), "(unset)"));
	(void) snprintf(l[0], sizeof (l[0]), "zfs_rebase -m -qq --from " OLD
	    "@%s --onto " RF "/g@" V2 " --result " NEW "\n", cr);
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, l[0]) != NULL);
	CHECK(is(origin(NEW), RF "/g@" V2) && is(where(NEW), "/web") &&
	    is(newest_kind(NEW), "update"));
	/*
	 * O10: another house's version; one the lake does not hold; the
	 * active version, its copy on the lake: refused, nothing asked of
	 * the beam, the jail not touched
	 */
	rolled();
	{
		static const struct sh_zprop app = { "shtetl:house", "app" };
		static const struct sh_zprop web = { "shtetl:house", "web" };

		CHECK(sh_zfs_create(z, LC "/x", &app, 1, &c.c_err) == 0);
		CHECK(sh_zfs_create(z, LC "/15.1-releng-U-web", &web, 1,
		    &c.c_err) == 0);
	}
	CHECK(restore("x") == -1 && is(cap_text(&c), "x: not web's\n"));
	CHECK(restore("nope") == -1 && strstr(cap_text(&c), LC "/nope") !=
	    NULL && is(status(), "house web active 15.1-releng-U-web\n"));
	CHECK(restore("15.1-releng-U-web") == -1 &&
	    is(cap_text(&c), "15.1-releng-U-web: active\n") &&
	    is(status(), "house web active 15.1-releng-U-web\n") &&
	    rest.done == NULL && slurp("fake.log") == NULL);

	/*
	 * O1, O9: OLD gone from the run, its copy brought back as the beam
	 * brings it: usr, a placeholder, made canmount=off as NEW's is, not
	 * mounted; active on OLD, its block from its update snapshot
	 */
	rolled();
	snap_at(OLD, 0, cr, sizeof (cr));
	snap_at(OLD, 1, fin, sizeof (fin));
	lake_only();
	CHECK(is(native(OLD "/usr", "canmount"), "noauto") &&
	    is(user(OLD, "shtetl:kind"), "(unset)"));
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), ""));
	CHECK(is(native(OLD "/usr", "canmount"), "off") &&
	    is(native(OLD "/usr/local", "canmount"), "noauto") &&
	    is(where(OLD "/usr"), "") &&
	    is(where(OLD "/usr/local"), "/web/usr/local"));
	CHECK(is(newest_kind(OLD), "update") &&
	    (text = slurp("jails/web.conf")) != NULL &&
	    strstr(text, "allow.raw_sockets;") != NULL);
	restart();
	CHECK(is(settle(), "house web stalled frozen\n"));
	/*
	 * Y17, Y21: OLD from the lake, the own data from the run: its line
	 * trimmed back to OLD's final save; the convergence's prune: NEW
	 * gone, nothing promoted, the own data's line as the trim left it
	 */
	(void) snprintf(want, sizeof (want), "%s %s ", cr, fin);
	CHECK(is(snaps(RUN "/data/web/www"), want) && there(NEW));
	CHECK(pruned() == 0 && is(cap_text(&c), "") && !there(NEW) &&
	    is(snaps(RUN "/data/web/www"), want) &&
	    is(snaps(RUN "/data/web/srv/db"), want));
	restart();
	(void) snprintf(want, sizeof (want), "%s/web/www", owns);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    sh_zfs_mounted(z, RUN "/data/web/www", path, sizeof (path),
	    &c.c_err) == 1 && is(path, want));

	/*
	 * O12: the daemon stopped after the transfer, the jail stopping:
	 * at the next start OLD, not complete, destroyed, NEW started
	 */
	rolled();
	snap_at(OLD, 1, fin, sizeof (fin));
	lake_only();
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(strncmp(status(), "house web restoring ", 20) == 0);
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "") && !there(OLD) && is(where(NEW), "/web"));
	/*
	 * O12: and in a stream, a receive to resume left on OLD, made
	 * web's by the receive: taken away, OLD gone
	 */
	{
		static const struct sh_zprop born = { "shtetl:house", "web" };

		zfake_cut();
		CHECK(sh_zfs_send(z, RF "/g@" V, NULL, OLD "@" V, NULL, &born,
		    1, &c.c_err) == -1);
		CHECK(sh_zfs_resumable(z, OLD, &c.c_err) == 1);
	}
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "") && !there(OLD));
	/*
	 * O18, O19: OLD restored again, the marker on NEW naming it; its
	 * stream cut and the daemon stopped, the partial top holding no
	 * shtetl:house, as a cut whole receive may leave it on the box
	 * (Z19): at the next start web's by the marker, its receive taken
	 * away, OLD gone, the marker let go, NEW started, nothing said; the
	 * name free for the stream of a retry
	 */
	CHECK(restore("15.1-releng-T-web") == 0 && is(marker(NEW), OLD));
	zfake_cut();
	CHECK(sh_zfs_send(z, RF "/g@" V, NULL, OLD "@" V, NULL, NULL, 0,
	    &c.c_err) == -1);
	CHECK(sh_zfs_resumable(z, OLD, &c.c_err) == 1 &&
	    is(user(OLD, "shtetl:house"), "(unset)"));
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "") && !there(OLD) && marker(NEW) == NULL &&
	    is(where(NEW), "/web"));
	CHECK(sh_zfs_send(z, RF "/g@" V, NULL, OLD "@" V, NULL, NULL, 0,
	    &c.c_err) == 0);

	/*
	 * O20: OLD, which the run holds, its restore cut in the job before
	 * its update snapshot, OLD mounted at its own path: the marker names
	 * a complete version; at the next start OLD kept, unmounted, a
	 * previous version, NEW active, the marker let go
	 */
	rolled();
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(strncmp(status(), "house web restoring ", 20) == 0 &&
	    is(marker(NEW), OLD) && where(OLD)[0] != '\0');
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "") && there(OLD) && is(where(OLD), "") &&
	    is(where(NEW), "/web") && marker(NEW) == NULL);

	/*
	 * Y16, Y15: the restore's trim refused at data/web's rollback,
	 * after its destroy: said once, the jail not started, the marker
	 * left; the next start rolls back to the snapshot it names, lets it
	 * go, and trims the rest by the line
	 */
	rolled();
	snap_at(OLD, 0, cr, sizeof (cr));
	snap_at(OLD, 1, fin, sizeof (fin));
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail("rollback");
	rest.done(rest.arg, OLD, NULL);
	(void) settle();
	CHECK(is(cap_text(&sys), "house web: trim: zfake: rollback failed "
	    "as asked\n") && is(where(OLD), "/web"));
	CHECK(zfake_local(RUN "/data/web", "shtetl:trim") != NULL &&
	    zfake_local(RUN "/data/web/www", "shtetl:trim") == NULL);
	(void) snprintf(want, sizeof (want), "%s %s ", cr, fin);
	CHECK(is(snaps(RUN "/data/web"), want) &&
	    !is(snaps(RUN "/data/web/www"), want));
	CHECK((text = slurp("fake.log")) != NULL &&
	    strstr(text, " -c web") == NULL);
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), "") &&
	    zfake_local(RUN "/data/web", "shtetl:trim") == NULL &&
	    is(snaps(RUN "/data/web"), want) &&
	    is(snaps(RUN "/data/web/www"), want));

	/*
	 * O3: the beam's failure: said once, OLD as far as it came
	 * destroyed, the jail never stopped; O18: the marker let go
	 */
	rolled();
	snap_at(OLD, 1, fin, sizeof (fin));
	lake_only();
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, NULL, "send x: broken");
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house web: restore: send x: broken\n") &&
	    !there(OLD) && is(where(NEW), "/web") && marker(NEW) == NULL);
	CHECK((text = slurp("fake.log")) == NULL ||
	    strstr(text, " -r web") == NULL);

	/*
	 * O13: the final save refused: said once, OLD destroyed, NEW
	 * started again, not stalled; a version the run holds, complete,
	 * kept; O18: the marker let go either way
	 */
	rolled();
	snap_at(OLD, 1, fin, sizeof (fin));
	lake_only();
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail("snapshot");
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house web: save: zfake: snapshot failed as "
	    "asked\n") && !there(OLD) && is(where(NEW), "/web") &&
	    is(user(NEW, "shtetl:stall"), "(unset)") && marker(NEW) == NULL);
	rolled();
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail("snapshot");
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    there(OLD) && is(where(OLD), "") && marker(NEW) == NULL);
	/*
	 * O13, O26: the freeze refused, the second set of the job after the
	 * placeholder usr's: a step before the switch as any, OLD
	 * destroyed, nothing switched, at the next start either
	 */
	rolled();
	snap_at(OLD, 1, fin, sizeof (fin));
	lake_only();
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail_nth("set", 2);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n") &&
	    is(cap_text(&sys), "house web: update: zfake: set failed as "
	    "asked\n") && !there(OLD) && marker(NEW) == NULL);
	restart();
	CHECK(is(settle(), "house web active 15.1-releng-U-web\n"));

	/*
	 * O13: the swap refused after the update snapshot: failed; the
	 * next start finishes it, OLD active. O20: the marker, not let go,
	 * names a complete version: OLD kept, the marker let go
	 */
	rolled();
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail_nth("unmount", 1);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web failed\n") &&
	    strncmp(cap_text(&sys), "house web: swap: ", 17) == 0 &&
	    is(marker(NEW), OLD));
	cap_reset(&sys);
	restart();
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(cap_text(&sys), "") && is(where(OLD), "/web") &&
	    is(where(NEW), "") && marker(NEW) == NULL);

	/*
	 * O11: a frozen house restored, not refused: frozen on OLD, after
	 * the switch and after a restart
	 */
	rolled();
	cap_reset(&c);
	CHECK(sh_house_freeze(house("web"), &c.c_err) == 0);
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(user(OLD, "shtetl:stall"), "frozen"));
	restart();
	CHECK(is(settle(), "house web stalled frozen\n"));
	/*
	 * O11: a house a roll stalled: restored, frozen, the stall replaced
	 * (PROPOSAL); a restore of it failing before the update snapshot
	 * leaves it stalled as it was
	 */
	rolled();
	CHECK(sh_zfs_set(z, NEW, "shtetl:stall", "replay: exited 1",
	    &c.c_err) == 0);
	restart();
	CHECK(is(settle(), "house web stalled replay: exited 1\n"));
	CHECK(restore("15.1-releng-T-web") == 0);
	zfake_fail("snapshot");
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web stalled replay: exited 1\n") &&
	    is(user(NEW, "shtetl:stall"), "replay: exited 1"));
	cap_reset(&sys);
	CHECK(restore("15.1-releng-T-web") == 0);
	rest.done(rest.arg, OLD, NULL);
	CHECK(is(settle(), "house web stalled frozen\n") &&
	    is(user(OLD, "shtetl:stall"), "frozen") && is(cap_text(&sys), ""));
	restart();
	CHECK(is(settle(), "house web stalled frozen\n"));

	test_hold();
	test_queued();
	test_system();
	test_outer();
	test_save();
	test_notices();

	sh_houses_free(hs, nh);
	(void) close(env.he_kq);
	(void) fclose(plog);
	free(plogbuf);
	sh_zfs_close(z);
	cap_close(&c);
	cap_close(&sys);
	scratch_clean();
	sh_node_free(none);
	return (0);
}
