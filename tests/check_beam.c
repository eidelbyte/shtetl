/*
 * The beam, src/core/beam.c: family B of tests/MATRIX.md, over the
 * fake, whose state the beam's forked streams share (Z18).
 *
 * The lake is tank/lake and the run fast/run, their skeleton made as
 * the daemon makes it. The foundation g is g, g/usr a placeholder,
 * g/usr/local and g/var; a house's versions are clones of its copy's.
 */

#include <sys/types.h>
#include <sys/event.h>
#include <sys/time.h>

#include <stdint.h>
#include <time.h>

#include "check.h"
#include "factread.h"
#include "core/beam.h"
#include "core/job.h"
#include "core/prune.h"
#include "core/spaces.h"
#include "core/zfs.h"
#include "zfake.h"

#define	LAKE	"tank/lake"
#define	RUN	"fast/run"
#define	LF	LAKE "/foundations"
#define	RF	RUN "/foundations"
#define	LC	LAKE "/containers"
#define	RC	RUN "/containers"
#define	LS	LAKE "/systems"
#define	RS	RUN "/systems"

static struct cap c;
static struct cap sys;		/* the beam's error sink, syslog's */
static struct sh_zfs *z;
static struct sh_beamenv env;
static struct sh_beam *b;
static FILE *logf;
static char *logbuf;
static size_t loglen, logmark;
static int timers;		/* the timer's events handed to the beam */
static int prunes;		/* convergences that told the prune */
static const char *refuse;	/* what the next prune is refused with */
static struct timespec fired;	/* when the last was */

/* The log from here on is what since() reads. */
static void
mark(void)
{
	(void) fflush(logf);
	logmark = loglen;
}

static const char *
since(void)
{
	(void) fflush(logf);
	return (logbuf != NULL ? logbuf + logmark : "");
}

/* How many times S is in the log since the mark. */
static int
count(const char *s)
{
	const char *p = since();
	int n = 0;

	while ((p = strstr(p, s)) != NULL) {
		n++;
		p++;
	}
	return (n);
}

/* How many times S is in TEXT. */
static int
count_in(const char *text, const char *s)
{
	int n = 0;

	while ((text = strstr(text, s)) != NULL) {
		n++;
		text++;
	}
	return (n);
}

/* Whether A and B are in the log since the mark, A first. */
static int
before(const char *a, const char *b2)
{
	const char *pa = strstr(since(), a), *pb = strstr(since(), b2);

	return (pa != NULL && pb != NULL && pa < pb);
}

static int
is(const char *a, const char *b2)
{
	return (a != NULL && strcmp(a, b2) == 0);
}

/* One event of the kqueue handed on, within MS: 1, or 0 for none. */
static int
one(int ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
	struct kevent ev;

	if (kevent(env.be_kq, NULL, 0, &ev, 1, &ts) != 1)
		return (0);
	if (*(enum sh_ev *)ev.udata == SH_EV_BEAM) {
		timers++;
		(void) clock_gettime(CLOCK_MONOTONIC, &fired);
		sh_beam_timer(ev.udata);
	} else {
		sh_job_event(ev.udata, env.be_kq, &ev);
	}
	return (1);
}

static const char *
status(void)
{
	static char *buf;
	size_t len = 0;
	FILE *f;

	free(buf);
	buf = NULL;
	CHECK((f = open_memstream(&buf, &len)) != NULL);
	sh_beam_status(b, f);
	(void) fclose(f);
	/* FA9: the beam's facts say the same */
	CHECK(is(fact_lines(facts_of(NULL, 0, NULL, 0, b)), buf));
	return (buf);
}

/* The convergence under way, if any, run to its end: its status. */
static const char *
settle(void)
{
	while (strncmp(status(), "beam converging", 15) == 0)
		CHECK(one(20000));
	return (status());
}

static void
begin(void)
{
	b = sh_beam_start(&env);
	(void) settle();
}

static const char *
again(void)
{
	sh_beam_converge(b);
	return (settle());
}

/*
 * ST12: ST, a status after a convergence that failed, its last line
 * "beam retrying at HH:MM", the local time be_retry on, in whole
 * seconds, as the wait after a first failure, or after any where the
 * period is the retry; the second before it taken too, the clock having
 * moved since the convergence's end: ST without it.
 */
static const char *
retried(const char *st)
{
	static char rest[8192];
	char want[2][40];
	const char *l = st + strlen(st) - 1;
	time_t t = time(NULL) + (env.be_retry + 999) / 1000;
	struct tm tm;
	int i;

	for (i = 0; i < 2; i++, t--)
		(void) strftime(want[i], sizeof (want[i]),
		    "beam retrying at %H:%M\n", localtime_r(&t, &tm));
	while (l > st && l[-1] != '\n')
		l--;
	CHECK(strcmp(l, want[0]) == 0 || strcmp(l, want[1]) == 0);
	(void) snprintf(rest, sizeof (rest), "%.*s", (int)(l - st), st);
	return (rest);
}

/* The lake and the run, marked, their skeleton made; the log marked. */
static void
fresh(void)
{
	static const struct sh_zprop lake = { "shtetl:space", "lake" };
	static const struct sh_zprop run = { "shtetl:space", "run" };
	struct sh_spaces sp;

	zfake_reset();
	zfake_pool("tank");
	zfake_pool("fast");
	cap_reset(&c);
	CHECK(sh_zfs_create(z, LAKE, &lake, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, RUN, &run, 1, &c.c_err) == 0);
	CHECK(sh_spaces_find(z, &sp, &c.c_err) == 0);
	CHECK(sh_spaces_skeleton(z, &sp, &c.c_err) == 0);
	sh_spaces_free(&sp);
	mark();
}

static void
mk(const char *ds)
{
	CHECK(sh_zfs_create(z, ds, NULL, 0, &c.c_err) == 0);
}

static void
clone(const char *origin, const char *ds)
{
	CHECK(sh_zfs_clone(z, origin, ds, NULL, 0, &c.c_err) == 0);
}

/* Names, as a walk finds them. */
struct names {
	char	*v[128];
	size_t	n;
};

static int
name_add(void *arg, const char *name)
{
	struct names *n = arg;

	CHECK(n->n < 128);
	n->v[n->n++] = strdup(name);
	return (0);
}

static void
names_free(struct names *n)
{
	while (n->n > 0)
		free(n->v[--n->n]);
}

/* ROOT and every filesystem below it into N, each before its children. */
static void
tree(const char *root, struct names *n)
{
	size_t i;

	n->n = 0;
	(void) name_add(n, root);
	for (i = 0; i < n->n; i++)
		CHECK(sh_zfs_children(z, n->v[i], name_add, n, &c.c_err) == 0);
}

/* Every filesystem of TREE's snapshotted at once as SNAP, kind KIND. */
static void
take(const char *top, const char *snap, const char *kind)
{
	struct sh_zprop p[2] = {
		{ "shtetl:kind", kind }, { "shtetl:commit", snap }
	};
	struct names t;
	char buf[128][256];
	const char *v[128];
	size_t i;

	tree(top, &t);
	for (i = 0; i < t.n; i++) {
		(void) snprintf(buf[i], sizeof (buf[i]), "%s@%s", t.v[i], snap);
		v[i] = buf[i];
	}
	CHECK(sh_zfs_snapshot(z, v, t.n, p, 2, &c.c_err) == 0);
	names_free(&t);
}

/*
 * The run's copy of the foundation F made whole at SNAP, a parent
 * first, as a house's pull will make it: the beam makes no foundation
 * copy (B1).
 */
static void
pull(const char *f, const char *snap)
{
	char from[300], to[300];
	struct names t;
	size_t i;

	(void) snprintf(from, sizeof (from), "%s/%s", LF, f);
	tree(from, &t);
	for (i = 0; i < t.n; i++) {
		(void) snprintf(from, sizeof (from), "%s@%s", t.v[i], snap);
		(void) snprintf(to, sizeof (to), "%s%s@%s", RF,
		    t.v[i] + strlen(LF), snap);
		CHECK(sh_zfs_send(z, from, NULL, to, NULL, NULL, 0,
		    &c.c_err) == 0);
	}
	names_free(&t);
}

/* TOP's tree destroyed, its snapshots first, children before parents. */
static void
destroy(const char *top)
{
	struct names t, s;
	char name[512];
	size_t i, k;

	tree(top, &t);
	for (i = t.n; i > 0; i--) {
		s.n = 0;
		CHECK(sh_zfs_snapshots(z, t.v[i - 1], name_add, &s, &c.c_err) ==
		    0);
		for (k = 0; k < s.n; k++) {
			(void) snprintf(name, sizeof (name), "%s@%s",
			    t.v[i - 1], s.v[k]);
			CHECK(sh_zfs_destroy(z, name, &c.c_err) == 0);
		}
		names_free(&s);
		CHECK(sh_zfs_destroy(z, t.v[i - 1], &c.c_err) == 0);
	}
	names_free(&t);
}

/* The snapshot SNAP of every filesystem of TOP's that has it destroyed. */
static void
unsnap(const char *top, const char *snap)
{
	struct names t;
	char name[512];
	uint64_t g, x;
	size_t i;

	tree(top, &t);
	for (i = 0; i < t.n; i++) {
		(void) snprintf(name, sizeof (name), "%s@%s", t.v[i], snap);
		if (sh_zfs_snapinfo(z, name, &g, &x, &c.c_err) == 0)
			CHECK(sh_zfs_destroy(z, name, &c.c_err) == 0);
	}
	names_free(&t);
	cap_reset(&c);
}

static uint64_t
guid(const char *snap)
{
	uint64_t g = 0, x;

	return (sh_zfs_snapinfo(z, snap, &g, &x, &c.c_err) == 0 ? g : 0);
}

/* Whether the snapshots A and B are there and share a guid. */
static int
same(const char *a, const char *b2)
{
	return (guid(a) != 0 && guid(a) == guid(b2));
}

/* Whether NAME, a filesystem or a snapshot, is there. */
static int
there(const char *name)
{
	int r = strchr(name, '@') != NULL ? guid(name) != 0 :
	    sh_zfs_resumable(z, name, &c.c_err) >= 0;

	cap_reset(&c);
	return (r);
}

/* The snapshot DS is a clone of, or "". */
static const char *
origin(const char *ds)
{
	static char buf[512];

	if (sh_zfs_origin(z, ds, buf, sizeof (buf), &c.c_err) != 1)
		buf[0] = '\0';
	return (buf);
}

/* The user property PROP of NAME, or "(unset)". */
static const char *
user(const char *name, const char *prop)
{
	static char buf[4][256];
	static int n;

	n = (n + 1) % 4;
	if (sh_zfs_user(z, name, prop, buf[n], sizeof (buf[n]), &c.c_err) != 0)
		return ("(unset)");
	return (buf[n]);
}

/* Every snapshot's guid below ROOT into G. */
static size_t
guids(const char *root, uint64_t *g)
{
	struct names t, s;
	char name[512];
	size_t i, k, n = 0;

	tree(root, &t);
	for (i = 0; i < t.n; i++) {
		s.n = 0;
		CHECK(sh_zfs_snapshots(z, t.v[i], name_add, &s, &c.c_err) ==
		    0);
		for (k = 0; k < s.n; k++) {
			(void) snprintf(name, sizeof (name), "%s@%s", t.v[i],
			    s.v[k]);
			CHECK(n < 512);
			g[n++] = guid(name);
		}
		names_free(&s);
	}
	names_free(&t);
	return (n);
}

/* Whether the space RECV holds every snapshot below OWN, by guid. */
static int
mirrored(const char *own, const char *recv)
{
	uint64_t want[512], have[512];
	size_t nw = guids(own, want), nh = guids(recv, have), i, k;

	for (i = 0; i < nw; i++) {
		for (k = 0; k < nh && have[k] != want[i]; k++)
			;
		if (k == nh)
			return (0);
	}
	return (nw > 0);
}

static void
done(void)
{
	sh_beam_stop(b);
	b = NULL;
}

/* The prune the beam tells at each convergence's end: counted. */
static int
pruned(void *arg, struct sh_err *e)
{
	(void) arg;
	prunes++;
	if (refuse == NULL)
		return (0);
	sh_errf(e, "%s", refuse);
	refuse = NULL;
	return (-1);
}

/*
 * The houses' lines the beam begins each convergence with (Y19): the
 * real ones with LINE_REAL, else counted, with whether a stream had
 * been sent by then.
 */
static int lines, line_real, line_late;

static int
lined(void *arg, struct sh_err *e)
{
	(void) arg;
	lines++;
	if (strstr(logbuf + logmark, "# send ") != NULL)
		line_late = 1;
	return (line_real ? sh_prune_line(z, LAKE, RUN, logf, e) : 0);
}

/* What a pull's asker was told, and the prunes counted by then. */
static int told_n, told_prunes;
static char told_copy[300], told_why[300];

static void
told(void *arg, const char *copy, const char *why)
{
	(void) arg;
	told_n++;
	told_prunes = prunes;
	(void) snprintf(told_copy, sizeof (told_copy), "%s",
	    copy != NULL ? copy : "");
	(void) snprintf(told_why, sizeof (told_why), "%s",
	    why != NULL ? why : "");
}

/* A pull of SNAP asked, and the convergence it starts run to its end. */
static const char *
pull_of(const char *snap)
{
	told_n = 0;
	prunes = 0;
	sh_beam_pull(b, snap, told, NULL);
	if (strncmp(status(), "beam converging", 15) != 0)
		CHECK(one(5000));
	return (settle());
}

/* g on the lake, as a foundation roll makes it. */
static void
foundation(void)
{
	static const struct sh_zprop off = { "canmount", "off" };

	mk(LF "/g");
	CHECK(sh_zfs_create(z, LF "/g/usr", &off, 1, &c.c_err) == 0);
	mk(LF "/g/usr/local");
	mk(LF "/g/var");
}

/*
 * The house's first version on the run, V1, from the foundation's v1:
 * V1 and V1/var clones of its copy's, V1/www the house's own; created,
 * then saved.
 */
static void
house1(void)
{
	clone(RF "/g@v1", RC "/V1");
	clone(RF "/g/var@v1", RC "/V1/var");
	mk(RC "/V1/www");
	take(RC "/V1", "c", "create");
	take(RC "/V1", "s1", "save");
}

/* V2, from v2; its www cloned from V1's final save. */
static void
house2(void)
{
	clone(RF "/g@v2", RC "/V2");
	clone(RF "/g/var@v2", RC "/V2/var");
	clone(RC "/V1/www@s1", RC "/V2/www");
	take(RC "/V2", "u", "update");
}

/* The foundation g with versions v1 and v2, pulled at v1, beamed. */
static void
beamed(void)
{
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	pull("g", "v1");
	take(LF "/g", "v2", "update");
	begin();
	CHECK(is(status(), "beam converged\n"));
}

/*
 * B12: a convergence cut at its Kth stream, for each K of its N: it
 * fails with the stream's words, and the next resumes the receive and
 * goes on to the end. SETUP makes the fixture up to the convergence.
 */
static void
cuts(void (*setup)(void), int n, const char *own, const char *recv,
    int arrivals)
{
	int k;

	for (k = 1; k <= n; k++) {
		setup();
		mark();
		zfake_cut_nth(k);
		CHECK(strstr(again(), "the stream broken off") != NULL);
		CHECK(strstr(again(), "beam converged") != NULL);
		CHECK(count("# resume ") == 1 && count("# failed: ") == 1);
		CHECK(mirrored(own, recv) && count("# arrived ") == arrivals);
		done();
	}
}

/* The fixtures B12 cuts. */
static void
later(void)
{
	beamed();
	take(LF "/g", "v3", "update");
	take(LF "/g", "v4", "update");
}

static void
newer_dataset(void)
{
	beamed();
	mk(LF "/g/new");
	take(LF "/g", "v3", "update");
}

static void
h1(void)
{
	beamed();
	house1();
}

static void
h2(void)
{
	beamed();
	house1();
	CHECK(is(again(), "beam converged\n"));
	house2();
}

static void
h2promoted(void)
{
	h2();
	CHECK(sh_zfs_promote(z, RC "/V2/www", &c.c_err) == 0);
}

int
main(void)
{
	struct timespec t0;
	char last[512];
	long ms;
	int i;

	cap_open(&c);
	cap_open(&sys);
	CHECK((logf = open_memstream(&logbuf, &loglen)) != NULL);
	CHECK(sh_zfs_open(&z, &c.c_err) == 0);
	CHECK((env.be_kq = kqueue()) >= 0);
	env.be_z = z;
	env.be_lake = LAKE;
	env.be_run = RUN;
	env.be_log = logf;
	env.be_err = &sys.c_err;
	env.be_period = 60000;
	env.be_retry = 60000;
	env.be_done = pruned;
	env.be_line = lined;

	/*
	 * B1: a foundation the run does not hold: nothing sent, as no
	 * house there needs it (ruled 2026-11-03); B24: its copy pulled
	 * whole at v1, the beam makes its properties the owner's, arrived
	 */
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	begin();
	CHECK(is(status(), "beam converged\n") && is(since(), "") &&
	    !there(RF "/g"));
	pull("g", "v1");
	mark();
	CHECK(is(again(), "beam converged\n") && count("# send ") == 0);
	CHECK(same(LF "/g/usr/local@v1", RF "/g/usr/local@v1") &&
	    is(origin(RF "/g"), "") && is(origin(RF "/g/var"), ""));
	CHECK(is(user(RF "/g/var@v1", "shtetl:kind"), "create") &&
	    is(user(RF "/g@v1", "shtetl:commit"), "v1"));
	CHECK(count("# arrived " RF "/g@v1\n") == 1 &&
	    count("# arrived ") == 1);

	/* B3, B17: up to date: nothing sent, said, or arrived again */
	mark();
	CHECK(is(again(), "beam converged\n") && is(since(), ""));

	/*
	 * B2: later versions, oldest first, incrementals; ST11: each
	 * version counted once over its datasets' streams, the stream
	 * under way's among them: two at the first, one at the last
	 */
	take(LF "/g", "v2", "update");
	take(LF "/g", "v3", "update");
	mark();
	sh_beam_converge(b);
	CHECK(is(status(), "beam converging send " LF "/g@v2, 2 versions "
	    "left\n"));
	while (strncmp(status(), "beam converging", 15) == 0) {
		(void) snprintf(last, sizeof (last), "%s", status());
		CHECK(one(20000));
	}
	CHECK(strstr(last, "@v3, 1 version left\n") != NULL);
	CHECK(is(status(), "beam converged\n"));
	CHECK(same(LF "/g@v3", RF "/g@v3") &&
	    same(LF "/g/usr/local@v2", RF "/g/usr/local@v2"));
	CHECK(before("# send " LF "/g@v2\n", "# send " LF "/g@v3\n"));
	CHECK(before("# arrived " RF "/g@v2\n", "# arrived " RF "/g@v3\n") &&
	    count("# arrived ") == 2);

	/* B4: a dataset new in a version: a full stream of it */
	mk(LF "/g/new");
	take(LF "/g", "v4", "update");
	mark();
	CHECK(is(again(), "beam converged\n"));
	CHECK(same(LF "/g/new@v4", RF "/g/new@v4") &&
	    same(LF "/g@v4", RF "/g@v4") && is(origin(RF "/g/new"), ""));
	CHECK(count("# arrived " RF "/g@v4\n") == 1);

	/* B15: a filesystem's shtetl:* made the owner's, the rest left */
	CHECK(sh_zfs_set(z, LF "/g", "shtetl:stall", "patches: x",
	    &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RF "/g", "shtetl:x", "y", &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RF "/g", "org.example:note", "kept",
	    &c.c_err) == 0);
	CHECK(is(again(), "beam converged\n"));
	CHECK(is(zfake_local(RF "/g", "shtetl:stall"), "patches: x") &&
	    zfake_local(RF "/g", "shtetl:x") == NULL &&
	    is(zfake_local(RF "/g", "org.example:note"), "kept"));
	CHECK(sh_zfs_inherit(z, LF "/g", "shtetl:stall", &c.c_err) == 0);
	CHECK(is(again(), "beam converged\n"));
	CHECK(zfake_local(RF "/g", "shtetl:stall") == NULL);

	/* B11: a snapshot pruned on the copy, older than its newest */
	unsnap(RF "/g", "v1");
	mark();
	CHECK(is(again(), "beam converged\n") && is(since(), "") &&
	    !there(RF "/g@v1"));

	/*
	 * B16: a version cut after its top's stream: the streams not
	 * needing the cut one sent, the version not arrived; then resumed
	 */
	take(LF "/g", "v5", "update");
	zfake_cut_nth(2);
	mark();
	CHECK(is(retried(again()), "beam failing send " LF "/g/usr@v5: zfake: "
	    RF "/g/usr@v5: the stream broken off\n"));
	CHECK(count("# failed: send " LF "/g/usr@v5: zfake: ") == 1 &&
	    count("# arrived ") == 0);
	CHECK(there(RF "/g@v5") && there(RF "/g/var@v5") &&
	    there(RF "/g/usr/local@v5") && is(user(RF "/g@v5", "shtetl:kind"),
	    "(unset)") && sh_zfs_resumable(z, RF "/g/usr", &c.c_err) == 1);
	mark();
	/* ST11: a resume counted by its top */
	sh_beam_converge(b);
	CHECK(is(status(), "beam converging resume " RF "/g/usr, 1 version "
	    "left\n"));
	CHECK(is(settle(), "beam converged\n") && count("# send ") == 0);
	CHECK(before("# resume " RF "/g/usr\n", "# arrived " RF "/g@v5\n"));
	CHECK(is(user(RF "/g@v5", "shtetl:kind"), "update") &&
	    count("# arrived " RF "/g@v5\n") == 1);

	/* B16: a version's properties failing part way: its top's last */
	take(LF "/g", "v8", "update");
	zfake_fail_nth("set", 2);
	CHECK(strncmp(again(), "beam failing look: zfake: set failed", 36) ==
	    0);
	CHECK(is(user(RF "/g@v8", "shtetl:kind"), "(unset)") &&
	    is(user(RF "/g/usr/local@v8", "shtetl:kind"), "update"));
	mark();
	CHECK(is(again(), "beam converged\n") &&
	    count("# arrived " RF "/g@v8\n") == 1);

	/* B13: a receive to resume whose stream's snapshot is gone */
	take(LF "/g", "v6", "update");
	zfake_cut();
	CHECK(strstr(again(), "the stream broken off") != NULL);
	unsnap(LF "/g", "v6");
	CHECK(is(retried(again()), "beam failing resume " RF "/g: zfake: " LF
	    "/g@v6: no such snapshot\n"));
	CHECK(sh_zfs_resumable(z, RF "/g", &c.c_err) == 1);
	/*
	 * the person's receive -A, and the copies of the version they
	 * destroyed taken away: then it converges
	 */
	CHECK(sh_zfs_abort(z, RF "/g", &c.c_err) == 0);
	unsnap(RF "/g", "v6");
	CHECK(is(again(), "beam converged\n"));

	/*
	 * B14: a copy with a snapshot of its own: refused, nothing
	 * destroyed; the others' streams sent, the version not arrived
	 */
	{
		const char *mine[] = { RF "/g@mine" };

		CHECK(sh_zfs_snapshot(z, mine, 1, NULL, 0, &c.c_err) == 0);
	}
	take(LF "/g", "v7", "update");
	mark();
	CHECK(is(retried(again()), "beam failing send " LF "/g@v7: zfake: " RF
	    "/g: newest snapshot is not " LF "/g@v8's counterpart\n"));
	CHECK(there(RF "/g/var@v7") && there(RF "/g@mine") &&
	    count("# arrived ") == 0);
	CHECK(sh_zfs_destroy(z, RF "/g@mine", &c.c_err) == 0);
	CHECK(is(again(), "beam converged\n") &&
	    same(LF "/g/var@v7", RF "/g/var@v7"));
	done();

	/*
	 * B30, B31: a failing stream holds up only the streams that need
	 * it: another foundation beamed and arrived in the same
	 * convergence. Syslog hears a failure once, a new one when it
	 * comes, nothing when it is over.
	 */
	beamed();
	mk(LF "/h");
	take(LF "/h", "v1", "create");
	pull("h", "v1");
	take(LF "/h", "v2", "update");
	{
		const char *mine[] = { RF "/g@mine" };

		CHECK(sh_zfs_snapshot(z, mine, 1, NULL, 0, &c.c_err) == 0);
	}
	take(LF "/g", "v3", "update");
	mark();
	cap_reset(&sys);
	CHECK(is(retried(again()), "beam failing send " LF "/g@v3: zfake: " RF
	    "/g: newest snapshot is not " LF "/g@v2's counterpart\n"));
	CHECK(same(LF "/h@v2", RF "/h@v2") &&
	    count("# arrived " RF "/h@v2\n") == 1 &&
	    same(LF "/g/var@v3", RF "/g/var@v3"));
	CHECK(is(cap_text(&sys), "beam: send " LF "/g@v3: zfake: " RF
	    "/g: newest snapshot is not " LF "/g@v2's counterpart\n"));
	cap_reset(&sys);
	CHECK(strncmp(again(), "beam failing send ", 18) == 0 &&
	    is(cap_text(&sys), ""));
	{
		const char *mine[] = { RF "/h@mine" };

		CHECK(sh_zfs_snapshot(z, mine, 1, NULL, 0, &c.c_err) == 0);
	}
	take(LF "/h", "v3", "update");
	/* B23: a line for each failure */
	CHECK(is(retried(again()), "beam failing send " LF "/g@v3: zfake: " RF
	    "/g: newest snapshot is not " LF "/g@v2's counterpart\n"
	    "beam failing send " LF "/h@v3: zfake: " RF
	    "/h: newest snapshot is not " LF "/h@v2's counterpart\n"));
	CHECK(is(cap_text(&sys), "beam: send " LF "/h@v3: zfake: " RF
	    "/h: newest snapshot is not " LF "/h@v2's counterpart\n"));
	CHECK(sh_zfs_destroy(z, RF "/g@mine", &c.c_err) == 0 &&
	    sh_zfs_destroy(z, RF "/h@mine", &c.c_err) == 0);
	cap_reset(&sys);
	CHECK(is(again(), "beam converged\n") && is(cap_text(&sys), "") &&
	    mirrored(LF, RUN));
	done();

	/* B12: a cut at each stream of B2 and B4 */
	cuts(later, 8, LF, RUN, 2);
	cuts(newer_dataset, 5, LF, RUN, 1);

	/* B5: a house version: clone streams onto the lake's foundation */
	h1();
	mark();
	CHECK(is(again(), "beam converged\n"));
	CHECK(is(origin(LC "/V1"), LF "/g@v1") &&
	    is(origin(LC "/V1/var"), LF "/g/var@v1") &&
	    is(origin(LC "/V1/www"), ""));
	CHECK(same(RC "/V1@s1", LC "/V1@s1") &&
	    same(RC "/V1/www@c", LC "/V1/www@c") &&
	    is(user(LC "/V1/www@s1", "shtetl:kind"), "save"));
	CHECK(count("# arrived " LC "/V1@c\n") == 1 &&
	    count("# arrived " LC "/V1@s1\n") == 1);

	/* B6: its own dataset cloned from the version before's */
	house2();
	CHECK(is(again(), "beam converged\n"));
	CHECK(is(origin(LC "/V2/www"), LC "/V1/www@s1") &&
	    is(origin(LC "/V2"), LF "/g@v2") &&
	    same(RC "/V2/www@u", LC "/V2/www@u"));

	/* B8: a promote on the run after the beam: nothing again */
	CHECK(sh_zfs_promote(z, RC "/V2/www", &c.c_err) == 0);
	mark();
	CHECK(is(again(), "beam converged\n") && count("# send ") == 0);
	take(RC "/V2", "s2", "save");
	CHECK(is(again(), "beam converged\n") &&
	    same(RC "/V2/www@s2", LC "/V2/www@s2"));

	/* B9: the lake's copy promoted: nothing again; the next lands */
	CHECK(sh_zfs_promote(z, LC "/V2/www", &c.c_err) == 0);
	mark();
	CHECK(is(again(), "beam converged\n") && count("# send ") == 0);
	take(RC "/V2", "s3", "save");
	CHECK(is(again(), "beam converged\n") &&
	    same(RC "/V2/www@s3", LC "/V2/www@s3"));

	/* B10: the old version destroyed on the run after the beam */
	destroy(RC "/V1");
	mark();
	CHECK(is(again(), "beam converged\n") && count("# send ") == 0 &&
	    there(LC "/V1@c") && there(LC "/V1/var@s1"));

	/* B26: both pairs lacking: the foundation's streams first */
	take(LF "/g", "v3", "update");
	take(RC "/V2", "s4", "save");
	mark();
	CHECK(is(again(), "beam converged\n") &&
	    before("# send " LF "/g@v3\n", "# send " RC "/V2@s4\n"));
	done();

	/* B7, B10: promoted, the old version destroyed, before the beam */
	h2promoted();
	destroy(RC "/V1");
	mark();
	CHECK(is(again(), "beam converged\n"));
	CHECK(is(origin(LC "/V2/www"), LC "/V1/www@s1") &&
	    same(RC "/V2/www@u", LC "/V2/www@u"));
	CHECK(count("# send " RC "/V2/www@u\n") == 1 &&
	    count("# send " RC "/V2/www@s1\n") == 0 &&
	    count("# send " RC "/V2/www@c\n") == 0 && there(LC "/V1@s1"));
	done();

	/* B29: a clone the walk finds before its origin's dataset */
	h1();
	clone(RC "/V1/www@s1", RC "/W");
	take(RC "/W", "c", "create");
	CHECK(is(again(), "beam converged\n"));
	CHECK(is(origin(LC "/W"), LC "/V1/www@s1") &&
	    same(RC "/W@c", LC "/W@c"));
	done();

	/* B12: a cut at each stream of B5, B6 and B7 */
	cuts(h1, 6, RC, LAKE, 2);
	cuts(h2, 3, RC, LAKE, 1);
	cuts(h2promoted, 3, RC, LAKE, 1);

	/* B25: a receive to resume outside the beam's roots: left */
	beamed();
	zfake_cut();
	CHECK(sh_zfs_send(z, LF "/g@v1", NULL, RUN "/elsewhere@v1", NULL,
	    NULL, 0, &c.c_err) == -1);
	CHECK(sh_zfs_resumable(z, RUN "/elsewhere", &c.c_err) == 1);
	mark();
	CHECK(is(again(), "beam converged\n") && is(since(), ""));
	done();

	/* B27: a system version, as a house's */
	beamed();
	clone(RF "/g@v2", RS "/S1");
	take(RS "/S1", "c", "create");
	CHECK(is(again(), "beam converged\n"));
	CHECK(is(origin(LS "/S1"), LF "/g@v2") &&
	    same(RS "/S1@c", LS "/S1@c"));
	done();

	/* B18: told while converging: once more at its end */
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	pull("g", "v1");
	take(LF "/g", "v2", "update");
	zfake_fail("send");
	mark();
	b = sh_beam_start(&env);
	sh_beam_converge(b);
	CHECK(is(settle(), "beam converged\n") && same(LF "/g@v2", RF "/g@v2"));
	CHECK(count("# failed: send " LF "/g@v2: zfake: send failed as "
	    "asked\n") == 1 && count("# failed: ") == 1);
	done();

	/* B19: the timer, after the period; told meanwhile, at once */
	env.be_period = 300;
	env.be_retry = 100;
	beamed();
	(void) clock_gettime(CLOCK_MONOTONIC, &t0);
	take(LF "/g", "v3", "update");
	timers = 0;
	while (timers == 0)
		CHECK(one(5000));
	ms = (fired.tv_sec - t0.tv_sec) * 1000 +
	    (fired.tv_nsec - t0.tv_nsec) / 1000000;
	CHECK(ms >= 290 && is(settle(), "beam converged\n") &&
	    same(LF "/g@v3", RF "/g@v3"));
	take(LF "/g", "v4", "update");
	CHECK(is(again(), "beam converged\n") && timers == 1 &&
	    same(LF "/g@v4", RF "/g@v4"));
	done();

	/*
	 * B20, B21: the run's pool gone: failing, the retry doubled each
	 * time to the period; back, converged, and the period again
	 */
	env.be_retry = 50;
	env.be_period = 400;
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	pull("g", "v1");
	take(LF "/g", "v2", "update");
	zfake_export("fast");
	cap_reset(&sys);
	(void) clock_gettime(CLOCK_MONOTONIC, &t0);
	b = sh_beam_start(&env);
	CHECK(is(retried(status()), "beam failing look: zfake: " RUN
	    ": no such filesystem\n"));
	{
		static const long least[] = { 50, 100, 200, 400, 400 };

		for (i = 0, timers = 0; i < 5; i++) {
			while (timers == i)
				CHECK(one(5000));
			ms = (fired.tv_sec - t0.tv_sec) * 1000 +
			    (fired.tv_nsec - t0.tv_nsec) / 1000000;
			CHECK(ms >= least[i] - 10 && (i < 4 || ms < 800));
			t0 = fired;
			CHECK(strncmp(status(), "beam failing look: ", 19) ==
			    0);
		}
	}
	/* B31: said once, however often it fails so */
	CHECK(count_in(cap_text(&sys), "beam: look: ") == 1);
	zfake_import();
	while (timers == 5)
		CHECK(one(5000));
	CHECK(is(settle(), "beam converged\n") && same(LF "/g@v2", RF "/g@v2"));
	(void) clock_gettime(CLOCK_MONOTONIC, &t0);
	while (timers == 6)
		CHECK(one(5000));
	ms = (fired.tv_sec - t0.tv_sec) * 1000 +
	    (fired.tv_nsec - t0.tv_nsec) / 1000000;
	CHECK(ms >= 390);
	(void) settle();
	done();
	env.be_period = 60000;
	env.be_retry = 60000;

	/* B22: stopped while converging: nothing ended; begun again */
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	pull("g", "v1");
	take(LF "/g", "v2", "update");
	mark();
	b = sh_beam_start(&env);
	CHECK(strncmp(status(), "beam converging send ", 21) == 0);
	done();
	CHECK(count("# failed") == 0);
	/* what the stopped job left queued names it: the kqueue anew */
	(void) close(env.be_kq);
	CHECK((env.be_kq = kqueue()) >= 0);
	begin();
	CHECK(is(status(), "beam converged\n") && mirrored(LF, RUN));
	done();

	/*
	 * B33: a pull of g@v2, the run holding none of g: full streams of
	 * v2, a parent first, none of v1; the asker told once, the copy
	 * arrived, before the convergence's prune; from then on the copy
	 * is the beam's
	 */
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	take(LF "/g", "v2", "update");
	begin();
	mark();
	CHECK(is(pull_of(LF "/g@v2"), "beam converged\n"));
	CHECK(told_n == 1 && is(told_copy, RF "/g@v2") && is(told_why, "") &&
	    told_prunes == 0 && prunes == 1);
	CHECK(same(LF "/g@v2", RF "/g@v2") &&
	    same(LF "/g/usr/local@v2", RF "/g/usr/local@v2") &&
	    same(LF "/g/var@v2", RF "/g/var@v2") && !there(RF "/g@v1"));
	CHECK(before("# send " LF "/g@v2\n", "# send " LF "/g/usr@v2\n") &&
	    count("# arrived " RF "/g@v2\n") == 1);
	take(LF "/g", "v3", "update");
	CHECK(is(again(), "beam converged\n") && same(LF "/g@v3", RF "/g@v3") &&
	    told_n == 1);
	done();

	/* B34: a pull of a version the run's copy is behind: brought to it */
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	pull("g", "v1");
	begin();
	take(LF "/g", "v2", "update");
	CHECK(is(pull_of(LF "/g@v2"), "beam converged\n"));
	CHECK(told_n == 1 && is(told_copy, RF "/g@v2") &&
	    same(LF "/g@v2", RF "/g@v2"));
	/* a version the copy holds: told from the loop, never in the call */
	told_n = 0;
	sh_beam_pull(b, LF "/g@v2", told, NULL);
	CHECK(told_n == 0 && one(5000) && is(settle(), "beam converged\n") &&
	    told_n == 1 && is(told_copy, RF "/g@v2"));
	done();

	/*
	 * B35: a pull whose stream fails: told the failure, once, nothing
	 * left; a pull asked while converging, taken in that convergence
	 * or the next
	 */
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	begin();
	zfake_fail("send");
	CHECK(strncmp(pull_of(LF "/g@v1"), "beam failing send ", 18) == 0);
	CHECK(told_n == 1 && is(told_copy, "") &&
	    strstr(told_why, "send failed as asked") != NULL &&
	    !there(RF "/g"));
	done();
	fresh();
	foundation();
	take(LF "/g", "v1", "create");
	pull("g", "v1");
	mk(LF "/h");
	take(LF "/h", "v1", "create");
	begin();
	take(LF "/g", "v2", "update");
	told_n = 0;
	sh_beam_converge(b);
	CHECK(strncmp(status(), "beam converging send ", 21) == 0);
	sh_beam_pull(b, LF "/h@v1", told, NULL);
	CHECK(is(settle(), "beam converged\n") && told_n == 1 &&
	    is(told_copy, RF "/h@v1") && same(LF "/h@v1", RF "/h@v1") &&
	    same(LF "/g@v2", RF "/g@v2"));
	done();

	/*
	 * O1: V1's copy on the lake restored, V1 gone from the run as the
	 * prune leaves it, V2's www, cloned from V1's final save s2,
	 * promoted; g's copy holding v1 (O8). The root and var clone
	 * streams onto the copy's v1, found by guid, then incrementals;
	 * www, whose every snapshot the run holds, a clone of V2's s2; db,
	 * whose history it holds none of, a full stream; the top web's
	 * from its birth, no kind copied; told once, before the prune
	 */
	beamed();
	house1();
	mk(RC "/V1/db");
	take(RC "/V1", "s2", "save");
	clone(RF "/g@v2", RC "/V2");
	clone(RF "/g/var@v2", RC "/V2/var");
	clone(RC "/V1/www@s2", RC "/V2/www");
	take(RC "/V2", "u", "update");
	CHECK(is(again(), "beam converged\n"));
	CHECK(sh_zfs_promote(z, RC "/V2/www", &c.c_err) == 0);
	destroy(RC "/V1");
	mark();
	told_n = 0;
	prunes = 0;
	sh_beam_restore(b, LC "/V1", "web", told, NULL);
	CHECK(told_n == 0 && one(5000) && is(settle(), "beam converged\n"));
	CHECK(told_n == 1 && is(told_copy, RC "/V1") && is(told_why, "") &&
	    told_prunes == 0 && prunes == 1);
	CHECK(is(origin(RC "/V1"), RF "/g@v1") &&
	    is(origin(RC "/V1/var"), RF "/g/var@v1") &&
	    is(origin(RC "/V1/www"), RC "/V2/www@s2") &&
	    is(origin(RC "/V1/db"), ""));
	CHECK(same(LC "/V1@c", RC "/V1@c") && same(LC "/V1@s2", RC "/V1@s2") &&
	    same(LC "/V1/var@s2", RC "/V1/var@s2") &&
	    same(LC "/V1/db@s2", RC "/V1/db@s2"));
	CHECK(before("# send " LC "/V1@c\n", "# send " LC "/V1/var@c\n") &&
	    count("# clone " RC "/V1/www\n") == 1 &&
	    count("# send " LC "/V1/www") == 0);
	CHECK(is(zfake_local(RC "/V1", "shtetl:house"), "web") &&
	    is(zfake_local(RC "/V1", "canmount"), "noauto") &&
	    is(zfake_local(RC "/V1/www", "canmount"), "noauto") &&
	    zfake_local(RC "/V1/var", "shtetl:house") == NULL &&
	    is(user(RC "/V1@c", "shtetl:kind"), "(unset)") &&
	    is(user(RC "/V1@s2", "shtetl:kind"), "(unset)"));
	/*
	 * O4: not complete on the run, V1 is left alone: its copy's
	 * properties as they were, nothing sent
	 */
	mark();
	CHECK(is(again(), "beam converged\n") && count("# send ") == 0 &&
	    is(user(LC "/V1@c", "shtetl:kind"), "create") &&
	    is(user(LC "/V1@s2", "shtetl:kind"), "save"));
	/*
	 * O5: complete, its update snapshot taken: sent, www's an
	 * incremental from the snapshot it is a clone of; the copy's
	 * kinds made V1's, the old ones let go; arrived
	 */
	take(RC "/V1", "r", "update");
	mark();
	CHECK(is(again(), "beam converged\n"));
	CHECK(same(RC "/V1@r", LC "/V1@r") &&
	    same(RC "/V1/www@r", LC "/V1/www@r") &&
	    same(RC "/V1/db@r", LC "/V1/db@r"));
	CHECK(is(user(LC "/V1@r", "shtetl:kind"), "update") &&
	    is(user(LC "/V1@c", "shtetl:kind"), "(unset)") &&
	    count("# arrived " LC "/V1@r\n") == 1);
	/* O2: a version the run holds still: nothing sent, told */
	mark();
	told_n = 0;
	sh_beam_restore(b, LC "/V2", "web", told, NULL);
	CHECK(one(5000) && is(settle(), "beam converged\n") && told_n == 1 &&
	    is(told_copy, RC "/V2") && count("# send ") == 0 &&
	    count("# clone ") == 0);
	/*
	 * O3: a top the lake does not hold: told so; a restore whose
	 * stream fails: told the failure, once, nothing destroyed
	 */
	told_n = 0;
	sh_beam_restore(b, LC "/V9", "web", told, NULL);
	CHECK(one(5000) && is(settle(), "beam converged\n") && told_n == 1 &&
	    is(told_copy, "") &&
	    is(told_why, LC "/V9: no such filesystem"));
	destroy(RC "/V1");
	zfake_fail("send");
	told_n = 0;
	sh_beam_restore(b, LC "/V1", "web", told, NULL);
	CHECK(one(5000) && strncmp(settle(), "beam failing send ", 18) == 0);
	CHECK(told_n == 1 && is(told_copy, "") &&
	    strstr(told_why, "send failed as asked") != NULL &&
	    !there(RC "/V1") && there(LC "/V1@c"));
	done();

	/*
	 * P21: the prune told once at the end of each convergence; P22:
	 * its refusal a failure of it, said once to syslog and in status,
	 * and in the log; the next ending well, converged
	 */
	beamed();
	prunes = 0;
	CHECK(is(again(), "beam converged\n") && prunes == 1);
	refuse = "tank/x: busy";
	cap_reset(&sys);
	mark();
	CHECK(is(retried(again()), "beam failing prune: tank/x: busy\n") &&
	    prunes == 2);
	CHECK(is(cap_text(&sys), "beam: prune: tank/x: busy\n") &&
	    count("# failed: prune: tank/x: busy\n") == 1);
	CHECK(is(again(), "beam converged\n") && prunes == 3);
	done();

	/*
	 * Y18: a house's own data, data/h a placeholder and data/h/www,
	 * with no create snapshot: a create's under way, nothing sent; then
	 * created: full streams, the parent first, its shtetl:* and its
	 * snapshots' made the owner's, arrived. Y19: the line told first,
	 * before any stream
	 */
	beamed();
	{
		static const struct sh_zprop h[2] = {
			{ "shtetl:house", "h" }, { "canmount", "off" }
		};

		CHECK(sh_zfs_create(z, RUN "/data/h", h, 2, &c.c_err) == 0);
	}
	mk(RUN "/data/h/www");
	mark();
	lines = line_late = 0;
	CHECK(is(again(), "beam converged\n") && !there(LAKE "/data/h") &&
	    lines == 1);
	take(RUN "/data/h", "c", "create");
	CHECK(sh_zfs_set(z, RUN "/data/h/www@c", "shtetl:on", "42",
	    &c.c_err) == 0);
	mark();
	CHECK(is(again(), "beam converged\n") && lines == 2 && !line_late);
	CHECK(same(RUN "/data/h@c", LAKE "/data/h@c") &&
	    same(RUN "/data/h/www@c", LAKE "/data/h/www@c") &&
	    before("# send " RUN "/data/h@c\n",
	    "# send " RUN "/data/h/www@c\n"));
	CHECK(is(user(LAKE "/data/h", "shtetl:house"), "h") &&
	    is(user(LAKE "/data/h/www@c", "shtetl:on"), "42") &&
	    is(user(LAKE "/data/h/www@c", "shtetl:kind"), "create") &&
	    count("# arrived " LAKE "/data/h@c\n") == 1);
	/* and a save after it, an incremental */
	take(RUN "/data/h", "s1", "save");
	CHECK(is(again(), "beam converged\n") &&
	    same(RUN "/data/h/www@s1", LAKE "/data/h/www@s1"));
	/*
	 * Y20: a revert: the run's own data trimmed back to c by the
	 * house's start, then saved, s2: the next convergence's line trims
	 * the lake's copy back to c first, and s2 goes onto it as an
	 * incremental; nothing fails
	 */
	CHECK(sh_zfs_destroy(z, RUN "/data/h/www@s1", &c.c_err) == 0 &&
	    sh_zfs_destroy(z, RUN "/data/h@s1", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h/www", "c", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h", "c", &c.c_err) == 0);
	take(RUN "/data/h", "s2", "save");
	line_real = 1;
	mark();
	cap_reset(&sys);
	CHECK(is(again(), "beam converged\n") && is(cap_text(&sys), ""));
	CHECK(!there(LAKE "/data/h/www@s1") && !there(LAKE "/data/h@s1") &&
	    same(RUN "/data/h/www@s2", LAKE "/data/h/www@s2") &&
	    same(RUN "/data/h/www@c", LAKE "/data/h/www@c"));
	line_real = 0;
	/* Y22: the line's refusal said as the prune's */
	CHECK(sh_zfs_destroy(z, RUN "/data/h/www@s2", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h/www", "c", &c.c_err) == 0);
	line_real = 1;
	zfake_fail("destroy");
	cap_reset(&sys);
	CHECK(strncmp(again(), "beam failing prune: zfake: destroy failed",
	    41) == 0);
	CHECK(strncmp(cap_text(&sys), "beam: prune: zfake: destroy failed",
	    34) == 0 && there(LAKE "/data/h/www@s2"));
	CHECK(is(again(), "beam converged\n") &&
	    !there(LAKE "/data/h/www@s2"));
	line_real = 0;
	done();

	(void) close(env.be_kq);
	sh_zfs_close(z);
	(void) fclose(logf);
	free(logbuf);
	cap_close(&c);
	return (0);
}
