/*
 * Family P of tests/MATRIX.md: the prune (src/core/prune.h) over the
 * fake, and the houses' lines (O21, O23, Y19, Y21, Y22). The spaces are
 * made as the beam leaves them: g on the lake, its run copy pulled and
 * brought up to date by hand, house versions on the run cloned from the
 * copy, and their copies on the lake sent as clone streams, each
 * arrived when its top's snapshots hold shtetl:kind. A house's own
 * data, below <run>/data, is a filesystem of no version (m5-own-line).
 */

#include <stdint.h>

#include "check.h"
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
#define	RS	RUN "/systems"

static struct cap c;
static struct sh_zfs *z;
static FILE *logf;
static char *logbuf;
static size_t loglen, logmark;

/* The lake and the run, marked, their skeleton made; the log anew. */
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
	(void) fflush(logf);
	logmark = loglen;
}

static int
is(const char *a, const char *b)
{
	return (strcmp(a, b) == 0);
}

static void
mk(const char *ds)
{
	CHECK(sh_zfs_create(z, ds, NULL, 0, &c.c_err) == 0);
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

/* ROOT and every filesystem below it, each before its children. */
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

/* NAME's twin in the other space: RUN for LAKE, LAKE for RUN. */
static void
twin(const char *name, char *buf, size_t len)
{
	if (strncmp(name, RUN, strlen(RUN)) == 0)
		(void) snprintf(buf, len, "%s%s", LAKE, name + strlen(RUN));
	else
		(void) snprintf(buf, len, "%s%s", RUN, name + strlen(LAKE));
}

/*
 * What TOP's tree has that its twin lacks, sent, oldest first, as the
 * beam sends it: a clone stream where TOP's dataset is a clone, a full
 * stream where not, then incrementals. With ARRIVE, the twin's
 * snapshots given their owners' shtetl:kind, the top's last, and its
 * shtetl:house.
 */
static void
send(const char *top, int arrive)
{
	char to[300], from[300], org[300], tw[300], kind[64];
	struct names t, s;
	size_t i, k;
	uint64_t g, x;

	tree(top, &t);
	for (i = 0; i < t.n; i++) {
		twin(t.v[i], tw, sizeof (tw));
		s.n = 0;
		CHECK(sh_zfs_snapshots(z, t.v[i], name_add, &s, &c.c_err) ==
		    0);
		from[0] = '\0';
		if (sh_zfs_origin(z, t.v[i], from, sizeof (from), &c.c_err) ==
		    1)
			twin(from, org, sizeof (org));
		for (k = 0; k < s.n; k++) {
			(void) snprintf(to, sizeof (to), "%s@%s", tw, s.v[k]);
			if (sh_zfs_snapinfo(z, to, &g, &x, &c.c_err) != 0) {
				char snap[300];

				(void) snprintf(snap, sizeof (snap), "%s@%s",
				    t.v[i], s.v[k]);
				CHECK(sh_zfs_send(z, snap, from[0] != '\0' ?
				    from : NULL, to, k == 0 && from[0] !=
				    '\0' ? org : NULL, NULL, 0, &c.c_err) == 0);
			}
			(void) snprintf(from, sizeof (from), "%s@%s", t.v[i],
			    s.v[k]);
		}
		cap_reset(&c);
		for (k = 0; arrive && k < s.n; k++) {
			(void) snprintf(from, sizeof (from), "%s@%s", t.v[i],
			    s.v[k]);
			(void) snprintf(to, sizeof (to), "%s@%s", tw, s.v[k]);
			if (sh_zfs_user(z, from, "shtetl:kind", kind,
			    sizeof (kind), &c.c_err) == 0)
				CHECK(sh_zfs_set(z, to, "shtetl:kind", kind,
				    &c.c_err) == 0);
		}
		if (arrive && i == 0 && sh_zfs_user(z, t.v[0], "shtetl:house",
		    kind, sizeof (kind), &c.c_err) == 0)
			CHECK(sh_zfs_set(z, tw, "shtetl:house", kind,
			    &c.c_err) == 0);
		names_free(&s);
	}
	names_free(&t);
	cap_reset(&c);
}

/* g on the lake, as a foundation roll makes it, its first version v1. */
static void
foundation(void)
{
	static const struct sh_zprop off = { "canmount", "off" };

	mk(LF "/g");
	CHECK(sh_zfs_create(z, LF "/g/usr", &off, 1, &c.c_err) == 0);
	mk(LF "/g/var");
	take(LF "/g", "v1", "create");
}

/*
 * The house HOUSE's version V on the run, cloned from g's copy at FV:
 * V and V/var the copy's; its update snapshot uN and a save sN.
 */
static void
version(const char *root, const char *v, const char *fv,
    const char *house, int n)
{
	struct sh_zprop h = { "shtetl:house", house };
	char a[300], b[300];

	(void) snprintf(a, sizeof (a), RF "/g@%s", fv);
	(void) snprintf(b, sizeof (b), "%s/%s", root, v);
	CHECK(sh_zfs_clone(z, a, b, &h, 1, &c.c_err) == 0);
	(void) snprintf(a, sizeof (a), RF "/g/var@%s", fv);
	(void) snprintf(b, sizeof (b), "%s/%s/var", root, v);
	CHECK(sh_zfs_clone(z, a, b, NULL, 0, &c.c_err) == 0);
	(void) snprintf(b, sizeof (b), "%s/%s", root, v);
	(void) snprintf(a, sizeof (a), "u%d", n);
	take(b, a, n == 1 ? "create" : "update");
	(void) snprintf(a, sizeof (a), "s%d", n);
	take(b, a, "save");
}

/*
 * g's versions v1 to vN on the lake and its copy on the run, pulled at
 * v1; the house h's versions V1 to VN on the run, each on its own, and
 * their copies on the lake, arrived.
 */
static void
chain(int n)
{
	char fv[8], v[8], top[64];
	int i;

	fresh();
	foundation();
	send(LF "/g", 0);
	for (i = 1; i <= n; i++) {
		(void) snprintf(fv, sizeof (fv), "v%d", i);
		if (i > 1) {
			take(LF "/g", fv, "update");
			send(LF "/g", 0);
		}
		(void) snprintf(v, sizeof (v), "V%d", i);
		version(RC, v, fv, "h", i);
		(void) snprintf(top, sizeof (top), RC "/%s", v);
		send(top, 1);
	}
}

/* TOP's tree destroyed by hand, children first, snapshots first. */
static void
gone(const char *top)
{
	char snap[300];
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

static int
prune(int64_t run_keep, int64_t lake_keep)
{
	int r = sh_prune_line(z, LAKE, RUN, logf, &c.c_err);

	if (sh_prune(z, LAKE, RUN, run_keep, lake_keep, logf, &c.c_err) != 0)
		r = -1;
	(void) fflush(logf);
	return (r);
}

static int
logged(const char *line)
{
	char want[300];

	(void) snprintf(want, sizeof (want), "# prune %s\n", line);
	return (strstr(logbuf + logmark, want) != NULL);
}

/* Whether the log, since fresh(), says A pruned before B. */
static int
before(const char *a, const char *b)
{
	char wa[300], wb[300];
	const char *pa, *pb;

	(void) snprintf(wa, sizeof (wa), "# prune %s\n", a);
	(void) snprintf(wb, sizeof (wb), "# prune %s\n", b);
	pa = strstr(logbuf + logmark, wa);
	pb = strstr(logbuf + logmark, wb);
	return (pa != NULL && pb != NULL && pa < pb);
}

/*
 * h's own data on the run, data/h/www below the placeholder data/h,
 * snapshotted at each of h's versions' foundation versions v1 to vN as
 * dN, shtetl:on the guid of the run's copy's vN, and sent to the lake,
 * arrived (m5-own-line).
 */
static void
own(int n)
{
	static const struct sh_zprop h[2] = {
		{ "shtetl:house", "h" }, { "canmount", "off" }
	};
	struct sh_zprop p[2] = { { "shtetl:kind", "save" },
	    { "shtetl:on", NULL } };
	const char *v[2];
	char a[64], b[64], on[32], fv[64];
	uint64_t g, x;
	int i;

	CHECK(sh_zfs_create(z, RUN "/data/h", h, 2, &c.c_err) == 0);
	mk(RUN "/data/h/www");
	for (i = 1; i <= n; i++) {
		(void) snprintf(fv, sizeof (fv), RF "/g@v%d", i);
		CHECK(sh_zfs_snapinfo(z, fv, &g, &x, &c.c_err) == 0);
		(void) snprintf(on, sizeof (on), "%ju", (uintmax_t)g);
		p[1].zp_value = on;
		(void) snprintf(a, sizeof (a), RUN "/data/h@d%d", i);
		(void) snprintf(b, sizeof (b), RUN "/data/h/www@d%d", i);
		v[0] = a;
		v[1] = b;
		CHECK(sh_zfs_snapshot(z, v, 2, p, 2, &c.c_err) == 0);
	}
	send(RUN "/data/h", 1);
}

/* DS's snapshots, "a b ", oldest first. */
static const char *
snaps(const char *ds)
{
	static char buf[512];
	struct names s;
	size_t i;

	s.n = 0;
	buf[0] = '\0';
	CHECK(sh_zfs_snapshots(z, ds, name_add, &s, &c.c_err) == 0);
	for (i = 0; i < s.n; i++) {
		(void) strlcat(buf, strchr(s.v[i], '@') != NULL ?
		    strchr(s.v[i], '@') + 1 : s.v[i], sizeof (buf));
		(void) strlcat(buf, " ", sizeof (buf));
	}
	names_free(&s);
	return (buf);
}

int
main(void)
{
	cap_open(&c);
	CHECK((logf = open_memstream(&logbuf, &loglen)) != NULL);
	CHECK(sh_zfs_open(&z, &c.c_err) == 0);

	/*
	 * P1, P2, P3: the run keeps 1; V3 the newest, V2's copy short of
	 * its newest snapshot, V1's arrived, V4 not complete
	 */
	chain(3);
	take(RC "/V2", "late", "save");
	CHECK(sh_zfs_clone(z, RF "/g@v3", RC "/V4", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_set(z, RC "/V4", "shtetl:house", "h", &c.c_err) == 0);
	CHECK(prune(1, 5) == 0 && is(cap_text(&c), ""));
	CHECK(!there(RC "/V1") && there(RC "/V2") && there(RC "/V3") &&
	    there(RC "/V4"));
	CHECK(logged(RC "/V1") && !logged(RC "/V2"));
	/* P6: the lake's copies within its keep, kept */
	CHECK(there(LC "/V1") && there(LC "/V2") && there(LC "/V3"));
	/*
	 * P9, O8: g's copy keeps v1, V2 the oldest on the run, for V1's
	 * copy on the lake, a clone of the lake's v1
	 */
	CHECK(there(RF "/g@v1") && there(RF "/g/var@v1") &&
	    there(RF "/g@v2") && !logged(RF "/g@v1"));
	/* P13: the lake's v1, which LC/V1 is a clone of, kept */
	CHECK(there(LF "/g@v1") && there(LF "/g@v2"));

	/*
	 * P5, P16: the lake keeps 2; V1 beyond it and gone from the run:
	 * destroyed; v1 then nothing's clone and older than the run's
	 * newest: destroyed on every dataset
	 */
	CHECK(sh_zfs_destroy(z, RC "/V2@late", &c.c_err) == 0);
	CHECK(prune(1, 2) == 0 && is(cap_text(&c), ""));
	CHECK(!there(LC "/V1") && there(LC "/V2"));
	CHECK(!there(RC "/V2") && there(RC "/V3"));
	CHECK(!there(LF "/g@v1") && !there(LF "/g/var@v1") &&
	    !there(LF "/g/usr@v1") && logged(LF "/g@v1"));
	CHECK(there(LF "/g@v2") && there(LF "/g@v3"));
	/* O8: and the run's copy's v1, older than every origin in both */
	CHECK(!there(RF "/g@v1") && !there(RF "/g/var@v1") &&
	    there(RF "/g@v2") && logged(RF "/g@v1"));

	/*
	 * P2: V1's copy holds its newest snapshot, its properties not yet
	 * made the owner's: not arrived, V1 kept
	 */
	chain(2);
	CHECK(sh_zfs_inherit(z, LC "/V1@s1", "shtetl:kind", &c.c_err) == 0);
	CHECK(prune(1, 5) == 0 && there(RC "/V1"));

	/* P6: a copy beyond the lake's keep the run still holds: kept */
	chain(3);
	take(RC "/V1", "late", "save");
	CHECK(prune(1, 2) == 0);
	CHECK(there(RC "/V1") && there(LC "/V1") && !there(RC "/V2") &&
	    there(LC "/V2"));

	/*
	 * P7: a copy not arrived is neither counted nor pruned: the run's
	 * V1 and V2 gone, LC/V1's kinds taken away, the lake keeping 2
	 */
	chain(3);
	CHECK(prune(1, 5) == 0 && !there(RC "/V1") && !there(RC "/V2"));
	CHECK(sh_zfs_inherit(z, LC "/V1@u1", "shtetl:kind", &c.c_err) == 0 &&
	    sh_zfs_inherit(z, LC "/V1@s1", "shtetl:kind", &c.c_err) == 0);
	CHECK(prune(1, 2) == 0);
	CHECK(there(LC "/V1") && there(LC "/V2") && there(LC "/V3"));

	/* P10, P19: k's one version on v1 keeps v1 and v2 on the run */
	chain(3);
	version(RC, "W1", "v1", "k", 1);
	send(RC "/W1", 1);
	CHECK(prune(1, 5) == 0);
	CHECK(!there(RC "/V1") && !there(RC "/V2") && there(RC "/V3") &&
	    there(RC "/W1"));
	CHECK(there(RF "/g@v1") && there(RF "/g@v2") && there(RF "/g@v3"));

	/*
	 * P11, P12, P16: no house: the run's copy destroyed whole; the
	 * lake's newest kept, the rest gone
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	take(LF "/g", "v2", "update");
	send(LF "/g", 0);
	CHECK(prune(2, 5) == 0 && is(cap_text(&c), ""));
	CHECK(!there(RF "/g") && logged(RF "/g"));
	CHECK(!there(LF "/g@v1") && there(LF "/g@v2") && there(LF "/g/var@v2"));
	/* P12: the newest alone, kept */
	CHECK(prune(2, 5) == 0 && there(LF "/g@v2"));

	/*
	 * P14: a house version on the run not yet on the lake keeps its
	 * clone stream's origin there
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	take(LF "/g", "v2", "update");
	send(LF "/g", 0);
	version(RC, "V1", "v1", "h", 1);
	CHECK(prune(2, 5) == 0);
	CHECK(there(LF "/g@v1") && there(RF "/g@v1"));

	/*
	 * P15: forward: v2 and v3, newer than v1, which V1 is a clone of,
	 * kept though nothing is a clone of them, and not yet on the run
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	version(RC, "V1", "v1", "h", 1);
	send(RC "/V1", 1);
	take(LF "/g", "v2", "update");
	take(LF "/g", "v3", "update");
	CHECK(prune(2, 5) == 0);
	CHECK(there(LF "/g@v1") && there(LF "/g@v2") && there(LF "/g@v3"));

	/*
	 * O7: the order by the newest create or update snapshot's
	 * createtxg: A, on v2, is newer than Z, on v1, though its name
	 * sorts first; Z given an update snapshot after A's, as a restore
	 * gives one, is the newest, though its origin is the older: Z kept,
	 * the end of h's line, and A, past it, pruned from both spaces
	 * (O21, O23), the lake keeping 5
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	take(LF "/g", "v2", "update");
	send(LF "/g", 0);
	version(RC, "Z", "v1", "h", 1);
	send(RC "/Z", 1);
	version(RC, "A", "v2", "h", 2);
	send(RC "/A", 1);
	take(RC "/Z", "r", "update");
	send(RC "/Z", 1);
	CHECK(prune(1, 5) == 0);
	CHECK(there(RC "/Z") && there(LC "/Z") && !there(RC "/A") &&
	    !there(LC "/A"));

	/*
	 * O6, O21, O23: a restore of V1, which the run held, given its
	 * update snapshot after V3's final save; V3's copy not arrived, as
	 * the beam leaves one it had not finished. The run keeping 3, the
	 * lake 5: V3 and V2, past the end of h's line, pruned on the run,
	 * the latest first, then their copies on the lake, complete or not;
	 * V1 kept in both; g's v2 and v3 kept on the run's copy, later than
	 * V1's v1, for the next roll (O27). Y19: h's own data on the lake
	 * trimmed back to what the run's holds, the run's trimmed by h's
	 * start as it went back: d3 and d2 gone, d1 kept; the run's own data
	 * not touched by the prune
	 */
	chain(3);
	take(RC "/V3", "fin", "save");
	send(RC "/V3", 1);
	CHECK(sh_zfs_inherit(z, LC "/V3@u3", "shtetl:kind", &c.c_err) == 0 &&
	    sh_zfs_inherit(z, LC "/V3@s3", "shtetl:kind", &c.c_err) == 0 &&
	    sh_zfs_inherit(z, LC "/V3@fin", "shtetl:kind", &c.c_err) == 0);
	take(RC "/V1", "r", "update");
	send(RC "/V1", 1);
	own(3);
	CHECK(sh_zfs_destroy(z, RUN "/data/h@d3", &c.c_err) == 0 &&
	    sh_zfs_destroy(z, RUN "/data/h/www@d3", &c.c_err) == 0 &&
	    sh_zfs_destroy(z, RUN "/data/h@d2", &c.c_err) == 0 &&
	    sh_zfs_destroy(z, RUN "/data/h/www@d2", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h", "d1", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h/www", "d1", &c.c_err) == 0);
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), ""));
	CHECK(there(RC "/V1") && !there(RC "/V2") && !there(RC "/V3") &&
	    there(LC "/V1") && !there(LC "/V2") && !there(LC "/V3"));
	CHECK(before(RC "/V3", RC "/V2") && before(RC "/V2", LC "/V3") &&
	    before(LC "/V3", LC "/V2"));
	CHECK(is(snaps(LAKE "/data/h/www"), "d1 ") &&
	    is(snaps(LAKE "/data/h"), "d1 ") &&
	    is(snaps(RUN "/data/h/www"), "d1 ") &&
	    zfake_local(LAKE "/data/h/www", "shtetl:trim") == NULL);
	CHECK(there(RF "/g@v1") && there(RF "/g@v2") && there(RF "/g@v3") &&
	    there(LF "/g@v2") && there(LF "/g@v3"));
	/*
	 * O21: then a roll's version under way onto v2, not complete: not
	 * judged, kept
	 */
	CHECK(sh_zfs_clone(z, RF "/g@v2", RC "/V2", NULL, 0, &c.c_err) == 0 &&
	    sh_zfs_set(z, RC "/V2", "shtetl:house", "h", &c.c_err) == 0);
	CHECK(prune(3, 5) == 0 && there(RC "/V2"));

	/*
	 * Y19: a lake copy's snapshot past what the run holds, its
	 * shtetl:on not yet copied, as the beam leaves a stream it sent
	 * before the run's trim: past all the same, gone; one the run still
	 * holds, untagged on the lake, kept; Y21: the keeps take nothing of
	 * the own data in either space
	 */
	chain(2);
	own(2);
	CHECK(sh_zfs_inherit(z, LAKE "/data/h/www@d2", "shtetl:on",
	    &c.c_err) == 0 && sh_zfs_inherit(z, LAKE "/data/h/www@d1",
	    "shtetl:on", &c.c_err) == 0);
	CHECK(prune(1, 1) == 0 && is(cap_text(&c), "") &&
	    is(snaps(LAKE "/data/h/www"), "d1 d2 ") &&
	    is(snaps(RUN "/data/h/www"), "d1 d2 "));
	CHECK(sh_zfs_destroy(z, RUN "/data/h/www@d2", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h/www", "d1", &c.c_err) == 0);
	CHECK(prune(1, 1) == 0 && is(cap_text(&c), "") &&
	    is(snaps(LAKE "/data/h/www"), "d1 ") &&
	    is(snaps(LAKE "/data/h"), "d1 d2 "));
	/*
	 * Y22, Y15: the lake's trim refused at its rollback, after its
	 * destroy: said as the prune's refusals are, the marker left on the
	 * copy; the next line rolls back to the snapshot it names, though
	 * nothing newer is left, and lets it go
	 */
	CHECK(sh_zfs_destroy(z, RUN "/data/h@d2", &c.c_err) == 0 &&
	    sh_zfs_rollback(z, RUN "/data/h", "d1", &c.c_err) == 0);
	zfake_fail("rollback");
	CHECK(prune(1, 1) == -1 &&
	    is(cap_text(&c), "zfake: rollback failed as asked\n") &&
	    is(snaps(LAKE "/data/h"), "d1 ") &&
	    zfake_local(LAKE "/data/h", "shtetl:trim") != NULL);
	cap_reset(&c);
	CHECK(prune(1, 1) == 0 && is(cap_text(&c), "") &&
	    zfake_local(LAKE "/data/h", "shtetl:trim") == NULL);

	/*
	 * RS13: V1 on the run gone back from its saves a and b to s1, no
	 * mark: the lake's copy left as it is (Q-B1). RS12: marked, by
	 * shtetl:lakeback: a refusal said, the mark kept; then the copy
	 * trimmed to s1 on every dataset and the mark let go, and the save
	 * the run took since goes onto it
	 */
	chain(1);
	take(RC "/V1", "a", "save");
	take(RC "/V1", "b", "save");
	send(RC "/V1", 1);
	{
		static const char *const ds[] = { RC "/V1", RC "/V1/var" };
		char s[2][64];
		size_t i;

		for (i = 0; i < 2; i++) {
			(void) snprintf(s[0], sizeof (s[0]), "%s@b", ds[i]);
			(void) snprintf(s[1], sizeof (s[1]), "%s@a", ds[i]);
			CHECK(sh_zfs_destroy(z, s[0], &c.c_err) == 0 &&
			    sh_zfs_destroy(z, s[1], &c.c_err) == 0 &&
			    sh_zfs_rollback(z, ds[i], "s1", &c.c_err) == 0);
		}
	}
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") &&
	    is(snaps(LC "/V1"), "u1 s1 a b "));
	take(RC "/V1", "since", "save");
	CHECK(sh_zfs_set(z, RC "/V1", "shtetl:lakeback", "s1",
	    &c.c_err) == 0);
	zfake_fail_nth("destroy", 2);
	CHECK(prune(3, 5) == -1 &&
	    is(cap_text(&c), "zfake: destroy failed as asked\n") &&
	    zfake_local(RC "/V1", "shtetl:lakeback") != NULL);
	cap_reset(&c);
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") &&
	    is(snaps(LC "/V1"), "u1 s1 ") &&
	    is(snaps(LC "/V1/var"), "u1 s1 ") &&
	    zfake_local(RC "/V1", "shtetl:lakeback") == NULL &&
	    zfake_local(LC "/V1", "shtetl:trim") == NULL);
	send(RC "/V1", 1);
	CHECK(is(snaps(LC "/V1/var"), "u1 s1 since "));
	/* RS14: nothing after it on the copy; then no copy at all */
	CHECK(sh_zfs_set(z, RC "/V1", "shtetl:lakeback", "s1",
	    &c.c_err) == 0);
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") &&
	    is(snaps(LC "/V1"), "u1 s1 since ") &&
	    zfake_local(RC "/V1", "shtetl:lakeback") == NULL);
	gone(LC "/V1");
	CHECK(sh_zfs_set(z, RC "/V1", "shtetl:lakeback", "s1",
	    &c.c_err) == 0);
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") &&
	    zfake_local(RC "/V1", "shtetl:lakeback") == NULL);
	/* RS15: V2 marked, then V1 restored: V2 gone from both, nothing said */
	chain(2);
	CHECK(sh_zfs_destroy(z, RC "/V2@s2", &c.c_err) == 0 &&
	    sh_zfs_destroy(z, RC "/V2/var@s2", &c.c_err) == 0 &&
	    sh_zfs_set(z, RC "/V2", "shtetl:lakeback", "u2", &c.c_err) == 0);
	take(RC "/V1", "r", "update");
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") && !there(RC "/V2") &&
	    !there(LC "/V2") && there(LC "/V1"));

	/*
	 * O23: the lake's createtxgs are not the run's: g's v1, v2 and v3
	 * made on the lake before the run's copy holds any, so that every
	 * one of the lake's is older than the run's v1. V1 restored: V3's
	 * copy, placed by the run's copy's createtxg of its origin's guid,
	 * past the end, pruned with V3
	 */
	fresh();
	foundation();
	take(LF "/g", "v2", "update");
	take(LF "/g", "v3", "update");
	send(LF "/g", 0);
	version(RC, "V1", "v1", "h", 1);
	send(RC "/V1", 1);
	version(RC, "V3", "v3", "h", 3);
	send(RC "/V3", 1);
	take(RC "/V1", "r", "update");
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") && !there(RC "/V3") &&
	    !there(LC "/V3") && there(LC "/V1"));

	/*
	 * O24: a destroy refused on the run: said; nothing of the lake's
	 * pruned while the run holds its name. The next prune takes it up
	 */
	chain(3);
	take(RC "/V1", "r", "update");
	zfake_fail("destroy");
	CHECK(prune(3, 5) == -1 && strstr(cap_text(&c), "destroy") != NULL);
	CHECK(there(RC "/V3") && there(RC "/V2") && there(LC "/V3") &&
	    there(LC "/V2"));
	cap_reset(&c);
	CHECK(prune(3, 5) == 0 && !there(RC "/V3") && !there(RC "/V2") &&
	    !there(LC "/V3") && !there(LC "/V2") && there(LC "/V1"));

	/*
	 * O24, O25: the run's part done, as a crash between the spaces
	 * leaves it, and a destroy refused on the lake: said, the copies
	 * kept; the next prune finishes from what ZFS shows
	 */
	chain(3);
	take(RC "/V1", "r", "update");
	gone(RC "/V3");
	gone(RC "/V2");
	zfake_fail("destroy");
	CHECK(prune(3, 5) == -1 && strstr(cap_text(&c), "destroy") != NULL);
	CHECK(there(LC "/V3") && there(LC "/V2"));
	cap_reset(&c);
	CHECK(prune(3, 5) == 0 && is(cap_text(&c), "") && !there(LC "/V3") &&
	    !there(LC "/V2") && there(LC "/V1") && there(RC "/V1"));

	/*
	 * O29: h's newest version Z a clone of nothing the run holds, as
	 * O17's: no line; A, on v2, kept as the keeps count it
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	take(LF "/g", "v2", "update");
	send(LF "/g", 0);
	version(RC, "A", "v2", "h", 2);
	send(RC "/A", 1);
	{
		static const struct sh_zprop h = { "shtetl:house", "h" };

		CHECK(sh_zfs_create(z, RC "/Z", &h, 1, &c.c_err) == 0);
	}
	take(RC "/Z", "u", "update");
	CHECK(prune(2, 5) == 0 && is(cap_text(&c), "") && there(RC "/Z") &&
	    there(RC "/A") && there(LC "/A"));

	/*
	 * O8: the run's copy kept, not destroyed whole, while a copy on
	 * the lake is a clone of it, though nothing on the run is
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	version(RC, "V1", "v1", "h", 1);
	send(RC "/V1", 1);
	gone(RC "/V1");
	CHECK(prune(2, 5) == 0);
	CHECK(there(RF "/g@v1") && there(LC "/V1"));

	/* P18: a system's versions, as a container's */
	fresh();
	foundation();
	send(LF "/g", 0);
	take(LF "/g", "v2", "update");
	send(LF "/g", 0);
	version(RS, "S1", "v1", "box", 1);
	send(RS "/S1", 1);
	version(RS, "S2", "v2", "box", 2);
	send(RS "/S2", 1);
	CHECK(prune(1, 5) == 0);
	CHECK(!there(RS "/S1") && there(RS "/S2") &&
	    there(LAKE "/systems/S1"));

	/*
	 * OS19: S1 holding an outerspace snapshot, o, after its save s1:
	 * kept while it is the newest, and while the save after it, s2,
	 * has not arrived; then destroyed on every dataset, the lake's
	 * copy's first, each said; a refusal on the lake keeps the run's
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	version(RS, "S1", "v1", "box", 1);
	take(RS "/S1", "o", "outerspace");
	send(RS "/S1", 1);
	CHECK(prune(2, 5) == 0 && there(RS "/S1@o") &&
	    there(LAKE "/systems/S1@o"));
	take(RS "/S1", "s2", "save");
	send(RS "/S1", 0);
	CHECK(prune(2, 5) == 0 && there(RS "/S1@o") &&
	    there(LAKE "/systems/S1@o") && !logged(RS "/S1@o"));
	send(RS "/S1", 1);
	zfake_fail("destroy");
	CHECK(prune(2, 5) == -1 && strstr(cap_text(&c), "destroy") != NULL &&
	    there(LAKE "/systems/S1@o") && there(RS "/S1@o") &&
	    there(RS "/S1/var@o"));
	cap_reset(&c);
	CHECK(prune(2, 5) == 0 && is(cap_text(&c), ""));
	CHECK(!there(RS "/S1@o") && !there(RS "/S1/var@o") &&
	    !there(LAKE "/systems/S1@o") &&
	    !there(LAKE "/systems/S1/var@o") && there(RS "/S1@s2") &&
	    there(LAKE "/systems/S1@s2") && there(RS "/S1@s1"));
	CHECK(before(LAKE "/systems/S1@o", RS "/S1@o"));

	/*
	 * P20: a destroy refused part way: said, -1, what is left left;
	 * the next prune takes it up
	 */
	fresh();
	foundation();
	send(LF "/g", 0);
	take(LF "/g", "v2", "update");
	send(LF "/g", 0);
	zfake_fail("destroy");
	CHECK(prune(2, 5) == -1 && strstr(cap_text(&c), "destroy") != NULL);
	CHECK(there(RF "/g"));
	cap_reset(&c);
	CHECK(prune(2, 5) == 0 && !there(RF "/g") && !there(LF "/g@v1"));

	sh_zfs_close(z);
	(void) fclose(logf);
	free(logbuf);
	cap_close(&c);
	return (0);
}
