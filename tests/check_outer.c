/*
 * Outer space's entry and record, src/core/outer.c: family OS of
 * tests/MATRIX.md, over the fake ZFS and the fake host, whose acts are
 * lines of the scratch fake.log. The root at / is a system's version,
 * S1, with a placeholder, usr, canmount=off, and usr/local and var
 * below it: 1 GiB, 512 MiB and the fake's 96 KiB twice, so the memory
 * disk is 3 GiB and 384 KiB doubled, 4 GiB rounded up.
 */

#include "check.h"
#include "core/outer.h"
#include "core/zfs.h"
#include "zfake.h"

#define	S1	"tank/run/systems/s1"
#define	COPY	"shtetl-outer/root"
#define	MD	"host md 4294967296\n"

static struct sh_zfs *z;
static struct cap c;

/* The scratch file fake.log whole, until the next call. */
static const char *
logged(void)
{
	static char buf[4096];
	size_t n = 0;
	FILE *f;

	if ((f = fopen(scratch_path("fake.log"), "r")) != NULL) {
		n = fread(buf, 1, sizeof (buf) - 1, f);
		(void) fclose(f);
	}
	buf[n] = '\0';
	return (buf);
}

static int
is(const char *a, const char *b)
{
	return (a != NULL && b != NULL && strcmp(a, b) == 0);
}

static int
snap_one(void *arg, const char *snap)
{
	char *buf = arg;
	size_t n = strlen(buf);

	(void) snprintf(buf + n, 512 - n, "%s%s", n > 0 ? " " : "", snap);
	return (0);
}

/* DS's snapshots' names after the @, oldest first, until the next call. */
static const char *
snaps(const char *ds)
{
	static char buf[512];

	buf[0] = '\0';
	CHECK(sh_zfs_snapshots(z, ds, snap_one, buf, &c.c_err) == 0);
	return (buf);
}

/* Whether DS holds one snapshot, <date>-outerspace, of that kind. */
static int
outerspace(const char *ds)
{
	char name[600], v[64];
	const char *s = snaps(ds);
	size_t n = strlen(s);

	(void) snprintf(name, sizeof (name), "%s@%s", ds, s);
	return (strchr(s, ' ') == NULL && n > 11 &&
	    strcmp(s + n - 11, "-outerspace") == 0 &&
	    sh_zfs_user(z, name, "shtetl:kind", v, sizeof (v),
	    &c.c_err) == 0 && is(v, "outerspace"));
}

/* Whether the filesystem DS is there. */
static int
there(const char *ds)
{
	char at[1024];

	return (sh_zfs_mounted(z, ds, at, sizeof (at), &c.c_err) >= 0);
}

/* S1's tree, a house's where OWNED, the root at /, nothing logged. */
static void
fixture(int owned)
{
	static const struct sh_zprop house = { "shtetl:house", "s" };
	static const struct sh_zprop off = { "canmount", "off" };

	zfake_reset();
	zfake_pool("tank");
	CHECK(sh_zfs_create(z, "tank/run", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, "tank/run/systems", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, S1, &house, owned, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, S1 "/usr", &off, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, S1 "/usr/local", NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, S1 "/var", NULL, 0, &c.c_err) == 0);
	zfake_refer(S1, (uint64_t)1 << 30);
	zfake_refer(S1 "/usr/local", (uint64_t)512 << 20);
	(void) unlink(scratch_path("fake.log"));
	CHECK(setenv("FAKE_ROOT", S1, 1) == 0);
	CHECK(unsetenv("FAKE_FAIL") == 0);
	cap_reset(&c);
}

/* OS1, OS3, OS4: the entry, its copy and its record. */
static void
entered(void)
{
	struct sh_outer o;

	fixture(1);
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == 0);
	CHECK(is(logged(), MD "host reroot " COPY "\n"));
	/* the tree snapshotted at once, kept for the beam: a house's */
	CHECK(outerspace(S1) && outerspace(S1 "/usr") &&
	    outerspace(S1 "/usr/local") && outerspace(S1 "/var"));
	CHECK(strcmp(snaps(S1), snaps(S1 "/var")) == 0);
	/* the pool's top not mounted; each copy as zfsbe mounts it */
	CHECK(is(zfake_local("shtetl-outer", "canmount"), "off"));
	CHECK(is(zfake_local(COPY, "canmount"), "noauto"));
	CHECK(is(zfake_local(COPY "/usr", "canmount"), "off"));
	CHECK(is(zfake_local(COPY "/usr/local", "canmount"), "noauto"));
	CHECK(is(zfake_local(COPY "/var", "canmount"), "noauto"));
	CHECK(strcmp(snaps(COPY "/usr/local"), snaps(S1)) == 0);
	/* the record, on the copy's root */
	CHECK(is(zfake_local(COPY, "shtetl:act"), "roll"));
	CHECK(is(zfake_local(COPY, "shtetl:act-house"), "s"));
	CHECK(is(zfake_local(COPY, "shtetl:act-from"), S1));
	CHECK(zfake_local(COPY, "shtetl:act-version") == NULL);
	CHECK(zfake_local(COPY "/var", "shtetl:act") == NULL);
	CHECK(!there(S1 "@nope"));

	/* read back where the copy is at / */
	CHECK(sh_outer_find(z, &o, &c.c_err) == 1);
	CHECK(setenv("FAKE_ROOT", COPY, 1) == 0);
	CHECK(sh_outer_find(z, &o, &c.c_err) == 0);
	CHECK(is(o.so_act, "roll") && is(o.so_house, "s") &&
	    is(o.so_version, "") && is(o.so_from, S1));
	sh_outer_free(&o);
	CHECK(unsetenv("FAKE_ROOT") == 0);
	CHECK(sh_outer_find(z, &o, &c.c_err) == 1);

	/* OS3: a restore's version in the record */
	fixture(1);
	CHECK(sh_outer_enter(z, "restore", "s", "s0", &c.c_err) == 0);
	CHECK(is(zfake_local(COPY, "shtetl:act"), "restore"));
	CHECK(is(zfake_local(COPY, "shtetl:act-version"), "s0"));
	CHECK(setenv("FAKE_ROOT", COPY, 1) == 0);
	CHECK(sh_outer_find(z, &o, &c.c_err) == 0);
	CHECK(is(o.so_act, "restore") && is(o.so_version, "s0"));
	sh_outer_free(&o);

	/* OS4, OS20: an activation from a root no house owns */
	fixture(0);
	CHECK(sh_outer_enter(z, "activate", "t", NULL, &c.c_err) == 0);
	CHECK(is(logged(), MD "host reroot " COPY "\n"));
	CHECK(is(zfake_local(COPY, "shtetl:act"), "activate"));
	CHECK(is(zfake_local(COPY, "shtetl:act-house"), "t"));
	CHECK(is(zfake_local(COPY, "shtetl:act-from"), S1));
	CHECK(is(snaps(S1), "") && is(snaps(S1 "/var"), ""));
	CHECK(there(COPY "/usr/local"));
	CHECK(is(cap_text(&c), ""));
}

/* OS6, OS20: each step refused, and what it made taken away. */
static void
refused(void)
{
	fixture(1);
	CHECK(unsetenv("FAKE_ROOT") == 0);
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(is(cap_text(&c), "/: not ZFS's\n") && is(logged(), ""));
	CHECK(is(snaps(S1), ""));

	fixture(1);
	zfake_fail("snapshot");
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(cap_has(&c, "snapshot failed as asked") && is(logged(), ""));
	CHECK(is(snaps(S1), "") && !there("shtetl-outer"));

	fixture(1);
	CHECK(setenv("FAKE_FAIL", "md", 1) == 0);
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(cap_has(&c, "hostfake: md failed as asked"));
	CHECK(is(logged(), MD) && !there("shtetl-outer"));
	CHECK(outerspace(S1));

	fixture(1);
	zfake_fail("zpool_create");
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(cap_has(&c, "zpool_create failed as asked"));
	CHECK(is(logged(), MD "host unmd 0\n") && !there("shtetl-outer"));

	/* a child's send: the pool goes with the root's copy in it */
	fixture(1);
	zfake_fail_nth("send", 2);
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(cap_has(&c, "send failed as asked"));
	CHECK(is(logged(), MD "host unmd 0\n") && !there("shtetl-outer") &&
	    !there(COPY));
	CHECK(outerspace(S1 "/usr"));

	fixture(1);
	CHECK(setenv("FAKE_FAIL", "reroot", 1) == 0);
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(cap_has(&c, "hostfake: reroot failed as asked"));
	CHECK(is(logged(), MD "host reroot " COPY "\nhost unmd 0\n"));
	CHECK(!there("shtetl-outer") && outerspace(S1));

	/* a pool of the name there: refused, and nothing of it touched */
	fixture(1);
	zfake_pool("shtetl-outer");
	CHECK(sh_outer_enter(z, "roll", "s", NULL, &c.c_err) == -1);
	CHECK(cap_has(&c, "shtetl-outer: exists"));
	CHECK(is(logged(), MD "host unmd 0\n") && there("shtetl-outer"));

	/* OS20: a root no house owns loses its snapshot on a refusal too */
	fixture(0);
	CHECK(setenv("FAKE_FAIL", "reroot", 1) == 0);
	CHECK(sh_outer_enter(z, "activate", "t", NULL, &c.c_err) == -1);
	CHECK(is(snaps(S1), "") && is(snaps(S1 "/usr/local"), ""));
	fixture(0);
	zfake_fail("zpool_create");
	CHECK(sh_outer_enter(z, "activate", "t", NULL, &c.c_err) == -1);
	CHECK(is(snaps(S1), "") && is(snaps(S1 "/var"), ""));
}

int
main(void)
{
	zfake_reset();
	cap_open(&c);
	CHECK(sh_zfs_open(&z, &c.c_err) == 0);
	CHECK(setenv("FAKE_LOG", scratch_path("fake.log"), 1) == 0);
	entered();
	refused();
	sh_zfs_close(z);
	cap_close(&c);
	scratch_clean();
	return (0);
}
