/*
 * The daemon and the command, src/core/daemon.c and command.c: family
 * D of tests/MATRIX.md. A daemon is forked over the fake as it stands,
 * on a socket listened on here first, so a command never races its
 * start; and it is sent SIGTERM only after it has answered one, so its
 * signals are set by then.
 */

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

#include "check.h"
#include "factread.h"
#include "core/daemon.h"
#include "core/mem.h"
#include "core/spaces.h"
#include "core/wire.h"
#include "core/zfs.h"
#include "rbfake.h"
#include "zfake.h"

static const char usage[] =
	"usage: shtetl daemon\n"
	"       shtetl activate SYSTEM\n"
	"       shtetl create HOUSE --on FOUNDATION [QUESTION=ANSWER ...]\n"
	"       shtetl facts\n"
	"       shtetl freeze HOUSE\n"
	"       shtetl pkg HOUSE\n"
	"       shtetl repo NAME REMOTE\n"
	"       shtetl restore HOUSE VERSION|SAVE [--stop-nested]\n"
	"       shtetl roll HOUSE|FOUNDATION\n"
	"       shtetl roll FOUNDATION --scheduled\n"
	"       shtetl save HOUSE\n"
	"       shtetl show [RECIPE]\n"
	"       shtetl status [NAME]\n";

#define	BIG	(256 * 1024)	/* more than any socket takes at once */

static struct sh_zfs *z;
static struct cap c;
static char lockp[1024], sockp[1024], logp[1024], jailp[1024];
static char cronp[1024];
static char loadp[1024];		/* the running system's loader */
static const char *errto;	/* the daemon's words, a file's, or stderr */
static char kindbuf[256];
static pid_t pid;

/* What the last command wrote. */
static char *obuf, *ebuf;
static size_t olen, elen;

/*
 * What the last command from a terminal heard: its roll's steps, a line
 * each, "s STEP", or "h STEP" for one on the terminal; and the signal
 * that half-closed it.
 */
static char steps[1024];
static int sig;
static int deaf;		/* no listener, as the shtetl command has */

/*
 * A failed CHECK exits: the daemon goes with it, or it would hold the
 * test's output open and make check would wait on it for ever.
 */
static void
reap(void)
{
	if (pid > 0)
		(void) kill(pid, SIGKILL);
}

/*
 * The daemon, its own process taking the lock, as main's does (D29),
 * and a byte on FDS once it listens: no request is sent before.
 */
static void
up(void)
{
	struct sh_err e;
	int lk, sk, fds[2];
	char ok;

	CHECK(pipe(fds) == 0);
	CHECK((pid = fork()) >= 0);
	if (pid == 0) {
		/* unbuffered as stderr is, the child ending by _exit */
		if (errto != NULL && freopen(errto, "w", stderr) != NULL)
			(void) setvbuf(stderr, NULL, _IONBF, 0);
		sh_err_init(&e, stderr, "daemon: ");
		(void) close(fds[0]);
		if (sh_daemon_listen(lockp, sockp, &lk, &sk, &e) != 0)
			_exit(1);
		(void) write(fds[1], "", 1);
		(void) close(fds[1]);
		_exit(sh_daemon_run(sk, sockp, z, logp, jailp, cronp,
		    loadp, &e) != 0);
	}
	(void) close(fds[1]);
	CHECK(read(fds[0], &ok, 1) == 1);
	(void) close(fds[0]);
}

/* How the daemon ended, its exit status, or -1 for a signal. */
static int
ended(void)
{
	int st;

	CHECK(waitpid(pid, &st, 0) == pid);
	pid = 0;
	return (WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}

/* SIGTERM, and how the daemon ended. */
static int
down(void)
{
	CHECK(kill(pid, SIGTERM) == 0);
	return (ended());
}

/* shtetl ARGV: its exit status, what it wrote in obuf and ebuf. */
static int
sht(int argc, char **argv)
{
	FILE *o, *e;
	int r;

	free(obuf);
	free(ebuf);
	obuf = ebuf = NULL;
	CHECK((o = open_memstream(&obuf, &olen)) != NULL);
	CHECK((e = open_memstream(&ebuf, &elen)) != NULL);
	r = sh_command(sockp, argc, argv, NULL, o, e);
	(void) fclose(o);
	(void) fclose(e);
	return (r);
}

/* A step of the roll heard, a line of steps. */
static void
heard(void *arg, const char *step, int term)
{
	size_t n = strlen(steps);

	(void) arg;
	(void) snprintf(steps + n, sizeof (steps) - n, "%c %s\n",
	    term ? 'h' : 's', step);
}

/* shtetl ARGV sent with FDS, two descriptors, as from a terminal. */
static int
shtfd(int argc, char **argv, const int *fds)
{
	struct sh_person pe = { { fds[0], fds[1] }, NULL, NULL, 0, NULL };
	FILE *o, *e;
	int r;

	free(obuf);
	free(ebuf);
	obuf = ebuf = NULL;
	steps[0] = '\0';
	pe.pe_step = deaf ? NULL : heard;
	CHECK((o = open_memstream(&obuf, &olen)) != NULL);
	CHECK((e = open_memstream(&ebuf, &elen)) != NULL);
	r = sh_command(sockp, argc, argv, &pe, o, e);
	(void) fclose(o);
	(void) fclose(e);
	sig = pe.pe_sig;
	return (r);
}

/* The questions heard, and an answer to each, but pw's where REFUSE. */
static char quizzed[256];
static int refuse;

static char *
answered(void *arg, const char *q, const char *words, int nostore)
{
	size_t n = strlen(quizzed);

	(void) arg;
	(void) snprintf(quizzed + n, sizeof (quizzed) - n, "%s%s %s\n", q,
	    nostore ? "!" : "", words);
	return (refuse && strcmp(q, "pw") == 0 ? NULL :
	    strdup(strcmp(q, "pw") == 0 ? "a=b" : "8 0"));
}

/* shtetl ARGV as a person at no terminal sends it, answering. */
static int
shtask(int argc, char **argv)
{
	struct sh_person pe = { { -1, -1 }, NULL, NULL, 0, answered };
	FILE *o, *e;
	int r;

	free(obuf);
	free(ebuf);
	obuf = ebuf = NULL;
	quizzed[0] = '\0';
	CHECK((o = open_memstream(&obuf, &olen)) != NULL);
	CHECK((e = open_memstream(&ebuf, &elen)) != NULL);
	r = sh_command(sockp, argc, argv, &pe, o, e);
	(void) fclose(o);
	(void) fclose(e);
	return (r);
}

/*
 * A terminal's stand-in: a pipe, its read end the two descriptors
 * sent, into FDS; its write end, the test's, returned.
 */
static int
term(int *fds)
{
	int p[2];

	CHECK(pipe(p) == 0);
	fds[0] = fds[1] = p[0];
	return (p[1]);
}

/*
 * Whether the daemon let go of the descriptors sent, FDS: the pipe's
 * other end W closed here, its read end FDS[0] at its end, or not.
 */
static int
let_go(int w, const int *fds)
{
	char b;
	int r;

	(void) close(w);
	(void) fcntl(fds[0], F_SETFL, O_NONBLOCK);
	r = read(fds[0], &b, 1) == 0;
	(void) close(fds[0]);
	return (r);
}

static int
status(void)
{
	char *argv[] = { "status" };

	return (sht(1, argv));
}

/* One snapshot's kind, the snapshot of the filesystem ARG. */
static int
kind_add(void *arg, const char *snap)
{
	char name[512], v[64];

	(void) snprintf(name, sizeof (name), "%s@%s", (const char *)arg, snap);
	if (sh_zfs_user(z, name, "shtetl:kind", v, sizeof (v), &c.c_err) != 0)
		(void) snprintf(v, sizeof (v), "-");
	(void) strlcat(kindbuf, v, sizeof (kindbuf));
	(void) strlcat(kindbuf, " ", sizeof (kindbuf));
	return (0);
}

/* The kinds of DS's snapshots, oldest first, a space after each. */
static const char *
kinds(const char *ds)
{
	kindbuf[0] = '\0';
	CHECK(sh_zfs_snapshots(z, ds, kind_add, (void *)(uintptr_t)ds,
	    &c.c_err) == 0);
	return (kindbuf);
}

/* The file PATH whole, until the next call; NULL if none. */
static const char *
slurp(const char *path)
{
	static char *text;
	size_t n = 0;
	FILE *in;

	free(text);
	text = NULL;
	if ((in = fopen(path, "r")) == NULL)
		return (NULL);
	if (getdelim(&text, &n, '\0', in) < 0) {
		free(text);
		text = NULL;
	}
	(void) fclose(in);
	return (text);
}

/*
 * Status, once the beam's convergence and the houses' starts under way
 * are over: in 10 s.
 */
static int
settled(void)
{
	int i, r = -1;

	for (i = 0; i < 100; i++) {
		if ((r = status()) != 0 ||
		    (strstr(obuf, "beam converging") == NULL &&
		    strstr(obuf, " starting ") == NULL &&
		    strstr(obuf, " upgrading ") == NULL))
			break;
		(void) usleep(100000);
	}
	return (r);
}

/* Until status holds TEXT: in 10 s. */
static int
until_status(const char *text)
{
	int i;

	for (i = 0; i < 100; i++) {
		if (status() == 0 && strstr(obuf, text) != NULL)
			return (1);
		(void) usleep(100000);
	}
	return (0);
}

/* A client of our own, connected. */
static int
raw(void)
{
	struct sockaddr_un sun;
	int fd;

	(void) memset(&sun, 0, sizeof (sun));
	sun.sun_family = AF_UNIX;
	(void) strlcpy(sun.sun_path, sockp, sizeof (sun.sun_path));
	CHECK((fd = socket(AF_UNIX, SOCK_STREAM, 0)) >= 0);
	CHECK(connect(fd, (struct sockaddr *)&sun, sizeof (sun)) == 0);
	return (fd);
}

/* Everything FD is sent until the daemon hangs up, into B. */
static void
drain(int fd, struct sh_buf *b)
{
	char buf[4096];
	ssize_t n;

	while ((n = read(fd, buf, sizeof (buf))) > 0)
		sh_buf_add(b, buf, (size_t)n);
	(void) close(fd);
}

/*
 * shtetl ARGV sent by hand with FDS, two descriptors, as from a
 * terminal, and what the daemon sends read until it hangs up, into B,
 * in 10 s: 0; -1 where it holds the connection on.
 */
static int
rawfd(int argc, char **argv, const int *fds, struct sh_buf *b)
{
	char cbuf[CMSG_SPACE(2 * sizeof (int))], buf[4096];
	struct sh_buf args = { NULL, 0, 0 }, io = { NULL, 0, 0 };
	struct timeval tv = { 10, 0 };
	struct cmsghdr *cm;
	struct msghdr m;
	struct iovec iov;
	ssize_t n;
	int fd = raw(), i;

	for (i = 0; i < argc; i++)
		sh_buf_add(&args, argv[i], strlen(argv[i]) + 1);
	sh_wire_put(&io, SH_WIRE_ARGS, args.b_data, args.b_len);
	(void) memset(&m, 0, sizeof (m));
	(void) memset(cbuf, 0, sizeof (cbuf));
	iov.iov_base = io.b_data;
	iov.iov_len = io.b_len;
	m.msg_iov = &iov;
	m.msg_iovlen = 1;
	m.msg_control = cbuf;
	m.msg_controllen = sizeof (cbuf);
	cm = CMSG_FIRSTHDR(&m);
	cm->cmsg_level = SOL_SOCKET;
	cm->cmsg_type = SCM_RIGHTS;
	cm->cmsg_len = CMSG_LEN(2 * sizeof (int));
	(void) memcpy(CMSG_DATA(cm), fds, 2 * sizeof (int));
	CHECK(sendmsg(fd, &m, 0) == (ssize_t)io.b_len);
	CHECK(setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof (tv)) == 0);
	while ((n = read(fd, buf, sizeof (buf))) > 0)
		sh_buf_add(b, buf, (size_t)n);
	(void) close(fd);
	free(args.b_data);
	free(io.b_data);
	return (n == 0 ? 0 : -1);
}

static int
is(const char *a, const char *b)
{
	return (a != NULL && strcmp(a, b) == 0);
}

/* Until the file PATH holds TEXT: in 10 s. */
static int
until_file(const char *path, const char *text)
{
	const char *p;
	int i;

	for (i = 0; i < 100; i++) {
		if ((p = slurp(path)) != NULL && strstr(p, text) != NULL)
			return (1);
		(void) usleep(100000);
	}
	return (0);
}

#define	BOX	"fast/run/systems/v1-box"
#define	SYS2	"fast/run/systems/v1-sys2"
#define	COPY	"shtetl-outer/root"

/*
 * Family OS (m6-outer-space): shtetl activate; the daemon started in
 * outer space, the dataset at / the hostfake's FAKE_ROOT, holding the
 * record; and its start refused there. The houses are main's first
 * ones, web, db and box, and a second system, sys2.
 */
static void
test_outer(void)
{
	static const struct sh_zprop sys2[] = {
		{ "shtetl:house", "sys2" }, { "canmount", "noauto" }
	};
	static const struct sh_zprop dsys2[] = {
		{ "shtetl:house", "sys2" }, { "canmount", "off" }
	};
	static const struct sh_zprop created = { "shtetl:kind", "create" };
	static const char *const made[] = { SYS2 "@c" };
	char *activate[] = { "activate" };
	char *activateweb[] = { "activate", "web" };
	char *activatenope[] = { "activate", "nope" };
	char *activatebox[] = { "activate", "box" };
	char *activatesys2[] = { "activate", "sys2" };
	char *facts[] = { "facts" };
	char *statusbox[] = { "status", "box" };
	char *activatetwo[] = { "activate", "sys2", "x" };
	char fake[1024], errs[1024], logs[1024], block[1100], efi[1024];
	char at[1024], cmd[2200];
	const char *p, *k;
	struct stat st;
	time_t t;

	(void) snprintf(fake, sizeof (fake), "%s", scratch_path("fake.log"));
	(void) snprintf(errs, sizeof (errs), "%s", scratch_path("daemon.err"));
	CHECK(sh_zfs_create(z, SYS2, sys2, 2, &c.c_err) == 0 &&
	    sh_zfs_snapshot(z, made, 1, &created, 1, &c.c_err) == 0 &&
	    sh_zfs_create(z, "fast/run/data/sys2", dsys2, 2, &c.c_err) == 0);
	zfake_boot(BOX);
	CHECK(setenv("FAKE_ROOT", BOX, 1) == 0);
	(void) unlink(fake);
	up();
	CHECK(settled() == 0);

	/* OS5: activate refused, nothing made */
	CHECK(sht(1, activate) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(3, activatetwo) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(2, activateweb) == 1 &&
	    strcmp(ebuf, "shtetl: web: not a system\n") == 0);
	CHECK(sht(2, activatenope) == 1 &&
	    strcmp(ebuf, "shtetl: nope: no such house\n") == 0);
	CHECK((p = slurp(fake)) == NULL || strstr(p, "host ") == NULL);
	/* FA19: box booted, the host's root its version; sys2 not */
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "houses.0.name"), "box") &&
	    is(fact(obuf, "houses.0.booted"), "v1-box") &&
	    is(fact(obuf, "houses.2.name"), "sys2") &&
	    fact(obuf, "houses.2.booted") == NULL &&
	    fact(obuf, "outer") == NULL);

	/*
	 * LD9: the system the host runs activated: bootfs its version, its
	 * loader staged, at once and without outer space; status silent of
	 * a loader the machine, not started by UEFI, does not say
	 */
	CHECK(sh_zpool_bootfs(z, SYS2, &c.c_err) == 0);
	CHECK(down() == 0);
	(void) scratch_write("efi/esp/EFI/BOOT/BOOTX64.EFI", "old");
	(void) scratch_write("efi/LoaderPath", "/EFI/BOOT/BOOTX64.EFI");
	(void) scratch_write("loader", "new");
	(void) snprintf(efi, sizeof (efi), "%s", scratch_path("efi"));
	up();
	CHECK(status() == 0 && strstr(obuf, "loader ") == NULL);
	CHECK(down() == 0);
	CHECK(setenv("FAKE_EFI", efi, 1) == 0);
	up();
	CHECK(sht(2, activatebox) == 0 && strcmp(ebuf, "") == 0);
	CHECK(is(zfake_bootfs(), BOX) &&
	    is(slurp(scratch_path("efi/esp/EFI/shtetl/a.efi")), "new"));
	CHECK((p = slurp(fake)) != NULL && strstr(p, "host md") == NULL &&
	    strstr(p, "host BootNext\n") != NULL);
	/* LD11: the loader started not box's: status alone, not with a name */
	CHECK(status() == 0 && strstr(obuf,
	    "loader not the running system's\n") != NULL);
	CHECK(sht(2, statusbox) == 0 && strstr(obuf, "loader ") == NULL);
	CHECK(down() == 0);
	CHECK(unsetenv("FAKE_EFI") == 0);
	(void) unlink(fake);
	up();
	CHECK(settled() == 0);

	/*
	 * OS4: sys2 activated from box's version: exit 0 at once; the
	 * entry, its record activate sys2 from that root; sys2 as it was
	 */
	CHECK(sht(2, activatesys2) == 0 && strcmp(ebuf, "") == 0);
	CHECK(until_file(fake, "host md 1073741824\nhost reroot " COPY "\n"));
	CHECK(until_status("house sys2 active v1-sys2\n"));
	CHECK(is(zfake_local(COPY, "shtetl:act"), "activate") &&
	    is(zfake_local(COPY, "shtetl:act-house"), "sys2") &&
	    is(zfake_local(COPY, "shtetl:act-from"), BOX) &&
	    strstr(kinds(BOX), "outerspace") != NULL);
	CHECK(down() == 0);

	/*
	 * OS7, OS8, OS10: the daemon in outer space, the copy at /: no
	 * jail started, no block written; box, the system the host ran,
	 * saved there at rest; sys2's version made bootfs and init asked
	 * to reboot; a command answered meanwhile as ever
	 */
	/* box's version left at / in the fake, which no act here reads */
	CHECK(setenv("FAKE_ROOT", COPY, 1) == 0);
	(void) snprintf(block, sizeof (block), "%s/web.conf", jailp);
	(void) unlink(block);
	(void) unlink(fake);
	/*
	 * LD10: sys2's own loader staged there, its version mounted for it
	 * and unmounted; the loader of the root at / not looked at
	 */
	CHECK(sh_zfs_mount(z, SYS2, &c.c_err) == 0 &&
	    sh_zfs_mounted(z, SYS2, at, sizeof (at), &c.c_err) == 1);
	(void) snprintf(cmd, sizeof (cmd), "mkdir -p '%s/boot' && "
	    "printf sys2 > '%s/boot/loader.efi'", at, at);
	CHECK(system(cmd) == 0);
	CHECK(sh_zfs_unmount(z, SYS2, &c.c_err) == 0);
	CHECK(setenv("FAKE_EFI", efi, 1) == 0);
	errto = errs;
	up();
	CHECK(until_file(fake, "host reboot\n"));
	CHECK(is(slurp(scratch_path("efi/esp/EFI/shtetl/a.efi")), "sys2") &&
	    sh_zfs_mounted(z, SYS2, at, sizeof (at), &c.c_err) == 0);
	CHECK(is(zfake_bootfs(), SYS2) &&
	    (k = kinds(BOX)) != NULL && strlen(k) > 5 &&
	    strcmp(k + strlen(k) - 5, "save ") == 0);
	CHECK((p = slurp(fake)) != NULL && strstr(p, "jail") == NULL &&
	    stat(block, &st) != 0);
	CHECK(status() == 0 && strstr(obuf, "house web active v1-web\n") !=
	    NULL);
	/* FA18: outer space, outer; FA19: the copy at / no system's */
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "outer"), "true") &&
	    fact(obuf, "houses.0.booted") == NULL);
	CHECK(down() == 0);

	/*
	 * OS8: a roll refused when asked there, "box: up to date": said;
	 * box's version bootfs, the one it was; the reboot asked
	 */
	CHECK(sh_zfs_set(z, COPY, "shtetl:act", "roll", &c.c_err) == 0 &&
	    sh_zfs_set(z, COPY, "shtetl:act-house", "box", &c.c_err) == 0);
	/* LD10: a loader refused, said; the reboot asked all the same */
	CHECK(setenv("FAKE_FAIL", "esp", 1) == 0);
	(void) unlink(fake);
	up();
	CHECK(until_file(fake, "host reboot\n") && is(zfake_bootfs(), BOX));
	CHECK(down() == 0);
	CHECK((p = slurp(errs)) != NULL && strstr(p, "daemon: outer space: "
	    "hostfake: esp failed as asked\n") != NULL);
	CHECK(unsetenv("FAKE_FAIL") == 0 && unsetenv("FAKE_EFI") == 0);
	CHECK((p = slurp(errs)) != NULL &&
	    strstr(p, "daemon: outer space: box: up to date\n") != NULL);

	/*
	 * OS7, OS8: a restore asked there once the start is over, the beam
	 * started, though every house's start ended inside it: refused by
	 * the house, its version not the lake's; sys2's version bootfs
	 */
	CHECK(sh_zfs_set(z, COPY, "shtetl:act", "restore", &c.c_err) == 0 &&
	    sh_zfs_set(z, COPY, "shtetl:act-house", "sys2", &c.c_err) == 0 &&
	    sh_zfs_set(z, COPY, "shtetl:act-version", "nope", &c.c_err) == 0);
	(void) unlink(fake);
	up();
	CHECK(until_file(fake, "host reboot\n") && is(zfake_bootfs(), SYS2));
	CHECK(down() == 0);
	CHECK((p = slurp(errs)) != NULL && strstr(p, "daemon: outer space: "
	    "zfake: tank/lake/systems/nope: no such filesystem\n") != NULL);

	/*
	 * OS9: the start refused in outer space, its log directory a
	 * file: outer.wait waited, then the reboot asked, bootfs as it
	 * was; 0 at once; -1 never; a stop while it waits, none
	 */
	(void) snprintf(logs, sizeof (logs), "%s", logp);
	(void) snprintf(logp, sizeof (logp), "%s", scratch_path("logfile"));
	(void) scratch_write("logfile", "");
	CHECK(sh_zpool_bootfs(z, BOX, &c.c_err) == 0);
	(void) scratch_write("zconfig/shtetl.conf", "outer {\nwait: 0\n}\n");
	(void) unlink(fake);
	up();
	CHECK(ended() == 1 && (p = slurp(fake)) != NULL &&
	    strcmp(p, "host reboot\n") == 0 && is(zfake_bootfs(), BOX));
	CHECK((p = slurp(errs)) != NULL && strstr(p, "beam.log") != NULL);
	(void) scratch_write("zconfig/shtetl.conf", "outer {\nwait: -1\n}\n");
	(void) unlink(fake);
	up();
	CHECK(ended() == 1 && slurp(fake) == NULL);
	(void) scratch_write("zconfig/shtetl.conf", "outer {\nwait: 1\n}\n");
	t = time(NULL);
	up();
	CHECK(ended() == 1 && time(NULL) - t >= 1 &&
	    (p = slurp(fake)) != NULL && strcmp(p, "host reboot\n") == 0);
	(void) scratch_write("zconfig/shtetl.conf", "outer {\nwait: 30\n}\n");
	(void) unlink(fake);
	up();
	(void) usleep(500000);
	CHECK(down() == -1 && slurp(fake) == NULL);

	/*
	 * OS21: the daemon refused before its start, its lock its own: in
	 * outer space, outer.wait waited, then the reboot asked, bootfs as
	 * it was; elsewhere, nothing
	 */
	(void) scratch_write("zconfig/shtetl.conf", "outer {\nwait: 0\n}\n");
	(void) unlink(fake);
	sh_daemon_refused(z, &c.c_err);
	CHECK((p = slurp(fake)) != NULL && strcmp(p, "host reboot\n") == 0 &&
	    is(zfake_bootfs(), BOX));
	CHECK(unsetenv("FAKE_ROOT") == 0);
	(void) unlink(fake);
	sh_daemon_refused(z, &c.c_err);
	CHECK(slurp(fake) == NULL);

	(void) snprintf(logp, sizeof (logp), "%s", logs);
	(void) scratch_write("zconfig/shtetl.conf", "run {\nkeep: 3\n}\n");
	errto = NULL;
	CHECK(unsetenv("FAKE_ROOT") == 0);
	CHECK(sh_zpool_destroy(z, "shtetl-outer", &c.c_err) == 0);
}

/* Whether the scratch file NAME is there. */
static int
there(const char *name)
{
	struct stat st;

	return (stat(scratch_path(name), &st) == 0);
}

/*
 * Family RP (t-repo): shtetl repo NAME REMOTE, over the daemon main has
 * up, zconfig the scratch's: the setting written, nothing cloned.
 */
static void
test_repo(void)
{
	static const char conf[] =
	    "# the site's own settings\n"
	    "run {\n"
	    "    keep: 3\n"
	    "}\n"
	    "roll {\ndepth: 5\n}\n"
	    "\n"
	    "properties {\ndefault {\natime: off\n}\n}\n";
	static const char wrote[] =
	    "run {\n"
	    "    keep: 3\n"
	    "}\n"
	    "roll {\n"
	    "    depth: 5\n"
	    "}\n"
	    "properties {\n"
	    "    default {\n"
	    "        atime: off\n"
	    "    }\n"
	    "}\n"
	    "remotes {\n"
	    "    recipes {\n"
	    "        rw: https://example.org/rw.git\n"
	    "    }\n"
	    "}\n";
	static const char cf[] = "zconfig/shtetl.conf";
	static const char nf[] = "zconfig/shtetl.conf.new";
	char *repo0[] = { "repo" };
	char *repo1[] = { "repo", "rw" };
	char *repo3[] = { "repo", "rw", "x", "y" };
	char *badname[] = { "repo", "r.w", "https://example.org/x.git" };
	char *kind[] = { "repo", "systems", "https://example.org/x.git" };
	char *baddir[] = { "repo", "rw", "/x" };
	char *addrw[] = { "repo", "rw", "https://example.org/rw.git" };
	char *addrn[] = { "repo", "rn", "github.com/x/rn" };
	char *facts[] = { "facts" };

	(void) scratch_write(cf, conf);
	/* RP1: the words: none, one, three */
	CHECK(sht(1, repo0) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(2, repo1) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(4, repo3) == 2 && strcmp(ebuf, usage) == 0 &&
	    strcmp(obuf, "") == 0);
	/*
	 * RP3: a name, a kind's directory, a remote, shtetl.conf's check
	 * refuses: said as it says it; the file as it was, no new one
	 */
	CHECK(sht(3, badname) == 1 && strcmp(ebuf, "shtetl: shtetl.conf: "
	    "remotes.recipes.\"r.w\": invalid name: only letters, digits, - "
	    "and _ allowed\n") == 0);
	CHECK(sht(3, kind) == 1 && strcmp(ebuf, "shtetl: shtetl.conf: "
	    "remotes.recipes.systems: invalid name: reserved\n") == 0);
	CHECK(sht(3, baddir) == 1 && strcmp(ebuf, "shtetl: shtetl.conf: "
	    "remotes.recipes.rw: invalid value \"/x\": must be a URL, "
	    "or a host and a path\n") == 0);
	CHECK(is(slurp(scratch_path(cf)), conf) && !there(nf));
	/*
	 * RP4: shtetl.conf refused as it is: its refusal; a remotes not a
	 * block refused, not written over
	 */
	(void) scratch_write(cf, "run {\nkeep: x\n}\n");
	CHECK(sht(3, addrw) == 1 && strcmp(ebuf, "shtetl: shtetl.conf: "
	    "run.keep: invalid value \"x\": must be a number, 1 or "
	    "more\n") == 0 && !there(nf));
	(void) scratch_write(cf, "remotes: x\n");
	CHECK(sht(3, addrw) == 1 && strcmp(ebuf, "shtetl: shtetl.conf: "
	    "remotes: must be a block\n") == 0 && !there(nf) &&
	    is(slurp(scratch_path(cf)), "remotes: x\n"));
	/* RP12: the new file not written: said, the file as it was */
	(void) scratch_write(cf, conf);
	CHECK(mkdir(scratch_path(nf), 0755) == 0);
	CHECK(sht(3, addrw) == 1 && strcmp(ebuf, "shtetl: shtetl.conf.new: "
	    "Is a directory\n") == 0 && is(slurp(scratch_path(cf)), conf));
	CHECK(rmdir(scratch_path(nf)) == 0);
	/*
	 * RP11: the rename refused, shtetl.conf immutable: said, the new
	 * file dropped, the file as it was. ZFS on FreeBSD takes the flag
	 * from root alone: from anyone else, the cell is passed over
	 */
	if (chflags(scratch_path(cf), UF_IMMUTABLE) == 0) {
		CHECK(sht(3, addrw) == 1 && strcmp(ebuf, "shtetl: shtetl.conf: "
		    "Operation not permitted\n") == 0 && !there(nf) &&
		    is(slurp(scratch_path(cf)), conf));
		CHECK(chflags(scratch_path(cf), 0) == 0);
	} else
		CHECK(errno == EOPNOTSUPP);
	/*
	 * RP5: added: the reply at once, 0 and empty; shtetl.conf whole
	 * again, its own settings in their order, no comment, the
	 * repository under a new remotes, last; no new file; nothing
	 * cloned, the facts saying it named and not cloned
	 */
	CHECK(sht(3, addrw) == 0 && strcmp(obuf, "") == 0 &&
	    strcmp(ebuf, "") == 0);
	CHECK(is(slurp(scratch_path(cf)), wrote) && !there(nf) &&
	    !there("zconfig/rw"));
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "repositories.0.name"), "rw") &&
	    is(fact(obuf, "repositories.0.remote"),
	    "https://example.org/rw.git") &&
	    fact(obuf, "repositories.0.cloned") == NULL);
	/*
	 * RP6: rn named before rw, its remote another: its remote the new
	 * one, in its place, rw's as it was; RP15: a host and a path,
	 * written as given
	 */
	(void) scratch_write(cf, "remotes {\nrecipes {\n"
	    "rn: https://example.org/old.git\n"
	    "rw: https://example.org/rw.git\n}\n}\n");
	CHECK(sht(3, addrn) == 0 && strcmp(ebuf, "") == 0 &&
	    is(slurp(scratch_path(cf)), "remotes {\n    recipes {\n"
	    "        rn: github.com/x/rn\n"
	    "        rw: https://example.org/rw.git\n    }\n}\n"));
	(void) scratch_write(cf, "run {\nkeep: 3\n}\n");
}

int
main(void)
{
	static const char want[] =
	    "space lake tank/lake\n"
	    "space config tank/config\n"
	    "space run fast/run\n"
	    "foundation generic idle v1\n"
	    "house box active v1-box\n"
	    "house db active v2-db\n"
	    "house web active v1-web\n"
	    "beam converged\n";
	static const char *const v0[] = { "tank/lake/foundations/generic@v0" };
	static const char *const v1[] = { "tank/lake/foundations/generic@v1" };
	static const struct sh_zprop lake = { "shtetl:space", "lake" };
	static const struct sh_zprop run = { "shtetl:space", "run" };
	struct sh_zprop config[] = {
		{ "shtetl:space", "config" }, { "mountpoint", NULL }
	};
	struct sh_buf b = { NULL, 0, 0 };
	struct stat st;
	const char *p;
	char *noargs[] = { NULL };
	char *frob[] = { "frob" };
	char *extra[] = { "status", "web", "x" };
	char *statweb[] = { "status", "web" };
	char *facts[] = { "facts" };
	char *factsx[] = { "facts", "x" };
	char *repox[] = { "repo", "rx", "https://example.org/rx.git" };
	char *statgen[] = { "status", "generic" };
	char *statnope[] = { "status", "nope" };
	char *statbad[] = { "status", "bad/name" };
	char *rollsweb[] = { "roll", "web", "--scheduled" };
	char *rollsx[] = { "roll", "generic", "--x" };
	char *rollsmore[] = { "roll", "generic", "--scheduled", "x" };
	char *site[] = { "show" };
	char *web[] = { "show", "containers/web" };
	char *broken[] = { "show", "containers/broken" };
	char *two[] = { "show", "containers/web", "x" };
	char *roll[] = { "roll" };
	char *rollbad[] = { "roll", "bad/name" };
	char *rollgen[] = { "roll", "generic" };
	char *pkg[] = { "pkg" };
	char *pkgnope[] = { "pkg", "nope" };
	char *pkggen[] = { "pkg", "generic" };
	char *create[] = { "create", "web" };
	char *createbad[] = { "create", "bad/name", "--on", "generic" };
	char *create123[] = { "create", "123", "--on", "generic" };
	char *createnope[] = { "create", "web2", "--on", "nope" };
	char *createq[] = { "create", "q", "--on", "generic", "port=9" };
	char *createword[] = { "create", "q", "--on", "generic", "port" };
	char *createweb[] = { "create", "web", "--on", "generic" };
	char *creategen[] = { "create", "generic", "--on", "generic" };
	char *rollweb[] = { "roll", "web" };
	char *save[] = { "save" };
	char *savenope[] = { "save", "nope" };
	char *saveweb[] = { "save", "web" };
	char *pkgweb[] = { "pkg", "web" };
	char *freeze[] = { "freeze" };
	char *freezegen[] = { "freeze", "generic" };
	char *freezeweb[] = { "freeze", "web" };
	char *restoreweb[] = { "restore", "web" };
	char *restoregen[] = { "restore", "generic", "v" };
	char *restorenope[] = { "restore", "web", "nope" };
	char *restorechild[] = { "restore", "web", "15.1-releng-T-web/var" };
	char *restoreat[] = { "restore", "web", "v@x" };
	char *restorestop[] = { "restore", "web", "nope", "--stop-nested" };
	char *restoreword[] = { "restore", "web", "nope", "--stop" };
	char *restorebox[] = { "restore", "box", "nope" };
	static const struct sh_zprop house[] = {
		{ "shtetl:house", "web" }, { "canmount", "noauto" }
	};
	static const struct sh_zprop dbhouse[] = {
		{ "shtetl:house", "db" }, { "canmount", "noauto" }
	};
	static const struct sh_zprop dweb[] = {
		{ "shtetl:house", "web" }, { "canmount", "off" }
	};
	static const struct sh_zprop boxhouse[] = {
		{ "shtetl:house", "box" }, { "canmount", "noauto" }
	};
	static const struct sh_zprop dbox[] = {
		{ "shtetl:house", "box" }, { "canmount", "off" }
	};
	static const struct sh_zprop ddb[] = {
		{ "shtetl:house", "db" }, { "canmount", "off" }
	};
	struct sh_zprop data[2] = {
		{ "mountpoint", NULL }, { "canmount", "off" }
	};
	static const struct sh_zprop created = { "shtetl:kind", "create" };
	static const struct sh_zprop updated = { "shtetl:kind", "update" };
	static const char *const made[] = { "fast/run/containers/v1-web@c" };
	static const char *const rolled[] = { "fast/run/containers/v2-db@u" };
	static const char *const booted[] = { "fast/run/systems/v1-box@c" };
	struct sh_zprop conts = { "mountpoint", NULL };
	struct sh_zprop syss[2] = {
		{ "mountpoint", NULL }, { "canmount", "off" }
	};
	char *big;
	char buf[64], wantpid[32], zconfig[1024], path[2048], cwd[1024];
	char other[1024], born[32];
	int64_t when;
	size_t len;
	int fd, lk, sk, kind, got;

	(void) atexit(reap);
	cap_open(&c);
	(void) snprintf(lockp, sizeof (lockp), "%s", scratch_path("pid"));
	(void) snprintf(sockp, sizeof (sockp), "%s", scratch_path("sock"));
	(void) snprintf(logp, sizeof (logp), "%s", scratch_path("logs"));
	(void) snprintf(jailp, sizeof (jailp), "%s", scratch_path("jails"));
	CHECK(mkdir(jailp, 0755) == 0);
	/* the host's crontab, the schedules' (t-facts-houses): none yet */
	(void) snprintf(loadp, sizeof (loadp), "%s", scratch_path("loader"));
	(void) snprintf(cronp, sizeof (cronp), "%s",
	    scratch_write("crontab", ""));
	/* jail(8) the fake's, which logs its words, never the host's */
	(void) snprintf(path, sizeof (path), "%s/tests/bin:%s",
	    getcwd(cwd, sizeof (cwd)), getenv("PATH"));
	CHECK(setenv("PATH", path, 1) == 0);
	CHECK(setenv("FAKE_LOG", scratch_path("fake.log"), 1) == 0);
	rbfake_runs(scratch_path("zfs_rebase"));
	/* zconfig, the files show reads, where the fake mounts it */
	(void) scratch_write("zconfig/shtetl.conf", "run {\nkeep: 3\n}\n");
	(void) scratch_write("zconfig/containers/web/recipe", "pkg: nginx\n");
	(void) scratch_write("zconfig/containers/broken/recipe", "pkgs: 1\n");
	(void) snprintf(zconfig, sizeof (zconfig), "%s",
	    scratch_path("zconfig"));
	config[1].zp_value = zconfig;
	zfake_reset();
	zfake_pool("tank");
	zfake_pool("fast");
	CHECK(sh_zfs_open(&z, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, "tank/lake", &lake, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, "fast/run", &run, 1, &c.c_err) == 0);
	CHECK(sh_zfs_create(z, "tank/config", config, 2, &c.c_err) == 0);
	CHECK(sh_zfs_mount(z, "tank/config", &c.c_err) == 0);
	/* a foundation with a version: D1 shows its actor started */
	CHECK(sh_zfs_create(z, "tank/lake/foundations", NULL, 0,
	    &c.c_err) == 0);
	CHECK(sh_zfs_create(z, "tank/lake/foundations/generic", NULL, 0,
	    &c.c_err) == 0);
	CHECK(sh_zfs_snapshot(z, v0, 1, NULL, 0, &c.c_err) == 0);
	CHECK(sh_zfs_snapshot(z, v1, 1, NULL, 0, &c.c_err) == 0);
	/*
	 * H16, N15: a house with a complete version, the run's containers
	 * below the scratch directory: started with the daemon, active,
	 * placed, its jail started; its create snapshot's recipe laid
	 * where the fake keeps none, var/db/shtetl in its root
	 */
	conts.zp_value = scratch_path("containers");
	CHECK(sh_zfs_create(z, "fast/run/containers", &conts, 1,
	    &c.c_err) == 0);
	CHECK(sh_zfs_create(z, "fast/run/containers/v1-web", house, 2,
	    &c.c_err) == 0);
	CHECK(sh_zfs_snapshot(z, made, 1, &created, 1, &c.c_err) == 0);
	(void) scratch_write("containers/web/.zfs/snapshot/c/var/db/shtetl/"
	    "house/recipe", "pkg: nginx tree\n");
	(void) scratch_write("containers/web/.zfs/snapshot/c/var/db/shtetl/"
	    "foundation/recipe", "branch: releng/15.1\nkernel: GENERIC\n");
	/*
	 * N7: a house whose version holds an update snapshot: the block
	 * from it, not from the live tree's recipe
	 */
	CHECK(sh_zfs_create(z, "fast/run/containers/v2-db", dbhouse, 2,
	    &c.c_err) == 0);
	CHECK(sh_zfs_snapshot(z, rolled, 1, &updated, 1, &c.c_err) == 0);
	(void) scratch_write("containers/db/.zfs/snapshot/u/var/db/shtetl/"
	    "house/recipe", "");
	(void) scratch_write("containers/db/.zfs/snapshot/u/var/db/shtetl/"
	    "house/jail.options", "allow.sysvipc;\n");
	(void) scratch_write("containers/db/var/db/shtetl/house/recipe", "");
	(void) scratch_write("containers/db/var/db/shtetl/house/jail.options",
	    "allow.mount;\n");

	/*
	 * SY13: a system with a complete version, the run's systems below
	 * the scratch directory: started with the daemon, active, nothing
	 * of a jail; SY18: its start ends at once, box being first, and
	 * the houses not yet given a version are not asked to roll
	 */
	syss[0].zp_value = scratch_path("systems");
	CHECK(sh_zfs_create(z, "fast/run/systems", syss, 2, &c.c_err) == 0 &&
	    sh_zfs_create(z, "fast/run/systems/v1-box", boxhouse, 2,
	    &c.c_err) == 0 &&
	    sh_zfs_snapshot(z, booted, 1, &created, 1, &c.c_err) == 0);

	/* each house's place for its own data (m5-own-line): none in it */
	data[0].zp_value = scratch_path("data");
	CHECK(sh_zfs_create(z, "fast/run/data", data, 2, &c.c_err) == 0 &&
	    sh_zfs_create(z, "fast/run/data/web", dweb, 2, &c.c_err) == 0 &&
	    sh_zfs_create(z, "fast/run/data/db", ddb, 2, &c.c_err) == 0 &&
	    sh_zfs_create(z, "fast/run/data/box", dbox, 2, &c.c_err) == 0);

	/* D12: a socket's path holding what a dead daemon left */
	scratch_write("sock", "left\n");
	up();

	/* D1, D25: status, the beam's line last, nothing on standard error */
	CHECK(settled() == 0);
	CHECK(strcmp(obuf, want) == 0 && strcmp(ebuf, "") == 0);
	/*
	 * FA2 - FA4: the facts of the same: each space by name, and the
	 * foundations, the houses and the beam saying what status says, box
	 * a system and the others containers; with a word, the usage
	 */
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "spaces.lake"), "tank/lake") &&
	    is(fact(obuf, "spaces.config"), "tank/config") &&
	    is(fact(obuf, "spaces.run"), "fast/run") &&
	    fact(obuf, "spaces.build") == NULL &&
	    is(fact_lines(obuf), strstr(want, "foundation ")) &&
	    is(fact(obuf, "houses.0.kind"), "system") &&
	    is(fact(obuf, "houses.1.kind"), "container") &&
	    fact(obuf, "houses.1.queued") == NULL);
	/*
	 * FA35: the pools of the spaces, each once, in the order of its
	 * first space: tank, of the lake and config, no disk, as
	 * zfake_pool makes it; fast, of the run, DEGRADED, 80 of 100 MiB
	 * allocated, a mirror of two disks and a disk. FA37: the datasets
	 * of each space, in the spaces' order, each before its children:
	 * the lake's root, using what it and the nine below it refer to,
	 * its pool's free left to it, no house; web's version in the lake,
	 * its house web; config's root, then the run's; db's data, its
	 * house db; the run's foundations last
	 */
	zfake_pool_space("fast", "DEGRADED", 100 << 20, 80 << 20);
	zfake_pool_disk("fast", 0, "mirror", "/dev/ada0p3");
	zfake_pool_disk("fast", 0, "mirror", "/dev/ada1p3");
	zfake_pool_disk("fast", 1, "disk", "/dev/da0");
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "pools"), "[2]") &&
	    is(fact(obuf, "pools.0.name"), "tank") &&
	    is(fact(obuf, "pools.0.health"), "ONLINE") &&
	    is(fact(obuf, "pools.0.size"), "1073741824") &&
	    is(fact(obuf, "pools.0.allocated"), "0") &&
	    is(fact(obuf, "pools.0.free"), "1073741824") &&
	    is(fact(obuf, "pools.0.spaces"), "[2]") &&
	    is(fact(obuf, "pools.0.spaces.0"), "lake") &&
	    is(fact(obuf, "pools.0.spaces.1"), "config") &&
	    fact(obuf, "pools.0.vdevs") == NULL &&
	    is(fact(obuf, "pools.1.name"), "fast") &&
	    is(fact(obuf, "pools.1.health"), "DEGRADED") &&
	    is(fact(obuf, "pools.1.size"), "104857600") &&
	    is(fact(obuf, "pools.1.allocated"), "83886080") &&
	    is(fact(obuf, "pools.1.free"), "20971520") &&
	    is(fact(obuf, "pools.1.spaces"), "[1]") &&
	    is(fact(obuf, "pools.1.spaces.0"), "run") &&
	    is(fact(obuf, "pools.1.vdevs"), "[2]") &&
	    is(fact(obuf, "pools.1.vdevs.0.type"), "mirror") &&
	    is(fact(obuf, "pools.1.vdevs.0.disks"), "[2]") &&
	    is(fact(obuf, "pools.1.vdevs.0.disks.0"), "/dev/ada0p3") &&
	    is(fact(obuf, "pools.1.vdevs.0.disks.1"), "/dev/ada1p3") &&
	    is(fact(obuf, "pools.1.vdevs.1.type"), "disk") &&
	    is(fact(obuf, "pools.1.vdevs.1.disks"), "[1]") &&
	    is(fact(obuf, "pools.1.vdevs.1.disks.0"), "/dev/da0"));
	CHECK(is(fact(obuf, "datasets"), "[22]") &&
	    is(fact(obuf, "datasets.0.name"), "tank/lake") &&
	    is(fact(obuf, "datasets.0.space"), "lake") &&
	    is(fact(obuf, "datasets.0.used"), "983040") &&
	    is(fact(obuf, "datasets.0.available"), "1073741824") &&
	    is(fact(obuf, "datasets.0.referenced"), "98304") &&
	    fact(obuf, "datasets.0.house") == NULL &&
	    is(fact(obuf, "datasets.1.name"), "tank/lake/foundations") &&
	    is(fact(obuf, "datasets.2.name"),
	    "tank/lake/foundations/generic") &&
	    is(fact(obuf, "datasets.5.name"), "tank/lake/containers/v1-web") &&
	    is(fact(obuf, "datasets.5.house"), "web") &&
	    is(fact(obuf, "datasets.10.name"), "tank/config") &&
	    is(fact(obuf, "datasets.10.space"), "config") &&
	    is(fact(obuf, "datasets.11.name"), "fast/run") &&
	    is(fact(obuf, "datasets.11.space"), "run") &&
	    is(fact(obuf, "datasets.11.available"), "20971520") &&
	    is(fact(obuf, "datasets.19.name"), "fast/run/data/db") &&
	    is(fact(obuf, "datasets.19.used"), "98304") &&
	    is(fact(obuf, "datasets.19.house"), "db") &&
	    is(fact(obuf, "datasets.21.name"), "fast/run/foundations"));
	/*
	 * FA36: the run's pool that cannot be read: said, the other
	 * written, and the datasets; FA38: a dataset of the lake that
	 * cannot be read: said, its space's walk ended there, the other
	 * spaces' written, and the pools
	 */
	zfake_fail_nth("pool_of", 3);
	CHECK(sht(1, facts) == 1 && strcmp(ebuf, "shtetl: zfake: pool_of "
	    "failed as asked\n") == 0 &&
	    is(fact(obuf, "pools"), "[1]") &&
	    is(fact(obuf, "pools.0.spaces"), "[2]") &&
	    is(fact(obuf, "datasets"), "[22]"));
	zfake_fail_nth("sizes", 2);
	CHECK(sht(1, facts) == 1 && strcmp(ebuf, "shtetl: zfake: sizes "
	    "failed as asked\n") == 0 &&
	    is(fact(obuf, "pools"), "[2]") &&
	    is(fact(obuf, "datasets"), "[13]") &&
	    is(fact(obuf, "datasets.0.name"), "tank/lake") &&
	    is(fact(obuf, "datasets.1.name"), "tank/config") &&
	    is(fact(obuf, "datasets.2.name"), "fast/run"));
	zfake_pool_space("fast", "ONLINE", (uint64_t)1 << 30, 0);
	/*
	 * FA15: generic's schedules, from the daemon's crontab as written,
	 * in its order, none for a line of no foundation; FA17: made, its
	 * newest version's creation; FA18: no outer; FA20: the containers'
	 * jails running, the system none; FA19: box not booted, the host's
	 * root not said; FA21: none frozen; FA22: web's version no clone,
	 * no foundation; FA23: each house's one version on the run and the
	 * lake, none left; FA26: web's layers, the site's then its own;
	 * db's recipe not there: none
	 */
	CHECK(sh_zfs_created(z, v1[0], &when, &c.c_err) == 0);
	(void) snprintf(born, sizeof (born), "%lld", (long long)when);
	(void) scratch_write("crontab", "0   3 * * 0 root /usr/local/sbin/"
	    "shtetl roll generic --scheduled\n"
	    "@hourly root shtetl roll other --scheduled\n"
	    "@daily root shtetl roll generic --scheduled\n");
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "foundations.0.schedule"), "[2]") &&
	    is(fact(obuf, "foundations.0.schedule.0"), "0 3 * * 0") &&
	    is(fact(obuf, "foundations.0.schedule.1"), "@daily") &&
	    is(fact(obuf, "foundations.0.made"), born) &&
	    fact(obuf, "outer") == NULL &&
	    fact(obuf, "houses.0.jail") == NULL &&
	    fact(obuf, "houses.0.booted") == NULL &&
	    fact(obuf, "houses.0.sees") == NULL &&
	    is(fact(obuf, "houses.1.jail"), "true") &&
	    is(fact(obuf, "houses.2.jail"), "true") &&
	    fact(obuf, "houses.2.frozen") == NULL &&
	    fact(obuf, "houses.2.foundation") == NULL &&
	    is(fact(obuf, "houses.2.versions"), "[1]") &&
	    is(fact(obuf, "houses.2.versions.0.run"), "true") &&
	    is(fact(obuf, "houses.2.versions.0.lake"), "true") &&
	    fact(obuf, "houses.2.left") == NULL &&
	    is(fact(obuf, "houses.2.layers"), "[1]") &&
	    is(fact(obuf, "houses.2.layers.0"), "containers/web") &&
	    fact(obuf, "houses.1.layers") == NULL);
	/* FA16: the crontab not there: said, the rest written, 1 */
	CHECK(unlink(cronp) == 0);
	(void) snprintf(other, sizeof (other), "shtetl: %s: No such file or "
	    "directory\n", cronp);
	CHECK(sht(1, facts) == 1 && strcmp(ebuf, other) == 0 &&
	    is(fact(obuf, "foundations.0.name"), "generic") &&
	    fact(obuf, "foundations.0.schedule") == NULL &&
	    is(fact(obuf, "houses.2.layers"), "[1]"));
	(void) scratch_write("crontab", "");
	/*
	 * FA27: web's recipe gone from its version, for one read:
	 * what its jail sees said, its other facts and the others' written
	 */
	(void) snprintf(path, sizeof (path), "%s", scratch_path(
	    "containers/web/.zfs/snapshot/c/var/db/shtetl/house/recipe"));
	(void) snprintf(other, sizeof (other), "%s", scratch_path("aside"));
	CHECK(rename(path, other) == 0);
	CHECK(sht(1, facts) == 1 && strcmp(ebuf, "shtetl: house web: "
	    "var/db/shtetl/house/recipe: No such file or directory\n") == 0 &&
	    is(fact(obuf, "houses.2.versions.0.name"), "v1-web") &&
	    is(fact(obuf, "houses.2.jail"), "true") &&
	    is(fact(obuf, "houses.1.jail"), "true"));
	CHECK(rename(other, path) == 0);
	/*
	 * FA31, FA32: the recipes of zconfig's top, by name: broken, made
	 * into nothing, and web, made; FA30: no repository named, none;
	 * FA39: web's layers, its own, broken's refused, none
	 */
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    fact(obuf, "repositories") == NULL &&
	    is(fact(obuf, "recipes"), "[2]") &&
	    is(fact(obuf, "recipes.0.name"), "broken") &&
	    is(fact(obuf, "recipes.0.kind"), "container") &&
	    is(fact(obuf, "recipes.0.recipe"), "containers/broken") &&
	    fact(obuf, "recipes.0.in") == NULL &&
	    fact(obuf, "recipes.0.made") == NULL &&
	    fact(obuf, "recipes.0.layers") == NULL &&
	    is(fact(obuf, "recipes.1.name"), "web") &&
	    is(fact(obuf, "recipes.1.made"), "true") &&
	    is(fact(obuf, "recipes.1.layers"), "[1]") &&
	    is(fact(obuf, "recipes.1.layers.0"), "containers/web"));
	/*
	 * FA30: two repositories, rw cloned and rn not; FA31: by kind,
	 * the top's then rw's, each by name, a file and a directory with
	 * no recipe left out, rn having none; FA32: made into generic, a
	 * foundation, web and box, a system, rw's; gone and x into nothing,
	 * and db, a system's recipe, into nothing: the house db a container
	 */
	(void) scratch_write("zconfig/shtetl.conf", "run {\nkeep: 3\n}\n"
	    "remotes {\nrecipes {\nrw: https://example.org/rw.git\n"
	    "rn: https://example.org/rn.git\n}\n}\n");
	(void) scratch_write("zconfig/foundations/gone/recipe", "");
	(void) scratch_write("zconfig/foundations/generic/recipe", "");
	(void) scratch_write("zconfig/rw/containers/x/recipe", "");
	(void) scratch_write("zconfig/rw/containers/README", "");
	CHECK(mkdir(scratch_path("zconfig/rw/containers/d"), 0755) == 0);
	(void) scratch_write("zconfig/rw/systems/box/recipe", "");
	(void) scratch_write("zconfig/systems/db/recipe", "");
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "repositories"), "[2]") &&
	    is(fact(obuf, "repositories.0.name"), "rw") &&
	    is(fact(obuf, "repositories.0.remote"),
	    "https://example.org/rw.git") &&
	    is(fact(obuf, "repositories.0.cloned"), "true") &&
	    is(fact(obuf, "repositories.1.name"), "rn") &&
	    fact(obuf, "repositories.1.cloned") == NULL &&
	    is(fact(obuf, "recipes"), "[7]") &&
	    is(fact(obuf, "recipes.0.name"), "generic") &&
	    is(fact(obuf, "recipes.0.kind"), "foundation") &&
	    is(fact(obuf, "recipes.0.recipe"), "foundations/generic") &&
	    is(fact(obuf, "recipes.0.made"), "true") &&
	    is(fact(obuf, "recipes.1.name"), "gone") &&
	    fact(obuf, "recipes.1.made") == NULL &&
	    is(fact(obuf, "recipes.2.name"), "broken") &&
	    is(fact(obuf, "recipes.3.name"), "web") &&
	    is(fact(obuf, "recipes.4.name"), "x") &&
	    is(fact(obuf, "recipes.4.in"), "rw") &&
	    is(fact(obuf, "recipes.4.recipe"), "containers/x") &&
	    fact(obuf, "recipes.4.made") == NULL &&
	    is(fact(obuf, "recipes.5.name"), "db") &&
	    is(fact(obuf, "recipes.5.kind"), "system") &&
	    fact(obuf, "recipes.5.in") == NULL &&
	    fact(obuf, "recipes.5.made") == NULL &&
	    is(fact(obuf, "recipes.6.name"), "box") &&
	    is(fact(obuf, "recipes.6.kind"), "system") &&
	    is(fact(obuf, "recipes.6.in"), "rw") &&
	    is(fact(obuf, "recipes.6.made"), "true") &&
	    is(fact(obuf, "recipes.4.layers.0"), "rw/containers/x"));
	/*
	 * FA39: x at zconfig's top as well as in rw: both listed, neither
	 * resolved, so no layers for either, nothing said
	 */
	(void) scratch_write("zconfig/containers/x/recipe", "");
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    is(fact(obuf, "recipes"), "[8]") &&
	    is(fact(obuf, "recipes.4.name"), "x") &&
	    fact(obuf, "recipes.4.layers") == NULL &&
	    is(fact(obuf, "recipes.5.name"), "x") &&
	    fact(obuf, "recipes.5.layers") == NULL &&
	    is(fact(obuf, "recipes.3.layers"), "[1]"));
	CHECK(unlink(scratch_path("zconfig/containers/x/recipe")) == 0 &&
	    rmdir(scratch_path("zconfig/containers/x")) == 0);
	/* FA33: a kind's directory that cannot be read: said, the rest */
	(void) scratch_write("zconfig/rw/foundations", "");
	CHECK(sht(1, facts) == 1 && strcmp(ebuf, "shtetl: rw/foundations: "
	    "Not a directory\n") == 0 &&
	    is(fact(obuf, "recipes"), "[7]") &&
	    is(fact(obuf, "recipes.6.name"), "box"));
	/*
	 * FA34: shtetl.conf refused, no house with a queue to say it: said
	 * once, no repositories, no recipes, the houses written
	 */
	(void) scratch_write("zconfig/shtetl.conf", "run {\nkeep: x\n}\n");
	CHECK(sht(1, facts) == 1 && strcmp(ebuf, "shtetl: recipes: "
	    "shtetl.conf: run.keep: invalid value \"x\": must be a number, "
	    "1 or more\n") == 0 &&
	    fact(obuf, "repositories") == NULL &&
	    fact(obuf, "recipes") == NULL &&
	    is(fact(obuf, "houses.2.name"), "web"));
	(void) scratch_write("zconfig/shtetl.conf", "run {\nkeep: 3\n}\n");
	(void) snprintf(other, sizeof (other), "cd '%s' && rm -r foundations "
	    "rw systems", zconfig);
	CHECK(system(other) == 0);
	CHECK(sht(2, factsx) == 2 && strcmp(obuf, "") == 0 &&
	    strcmp(ebuf, usage) == 0);
	/*
	 * N15, N7: both jails started, their blocks in the daemon's place;
	 * the two children run at once, so in either order
	 */
	(void) snprintf(path, sizeof (path), "jail -f %s/db.conf -c db\n",
	    jailp);
	(void) snprintf(other, sizeof (other), "jail -f %s/web.conf -c web\n",
	    jailp);
	CHECK((p = slurp(scratch_path("fake.log"))) != NULL &&
	    strstr(p, path) != NULL && strstr(p, other) != NULL &&
	    strlen(p) == strlen(path) + strlen(other) +
	    strlen("jls -j db\njls -j web\n"));
	(void) snprintf(path, sizeof (path), "\tpath = \"%s\";\n",
	    scratch_path("containers/web"));
	CHECK((p = slurp(scratch_path("jails/web.conf"))) != NULL &&
	    strstr(p, path) != NULL);
	CHECK((p = slurp(scratch_path("jails/db.conf"))) != NULL &&
	    strstr(p, "\tallow.sysvipc;\n}\n") != NULL &&
	    strstr(p, "allow.mount") == NULL);
	/* L6, D25: the log directory made at the start, beam.log in it */
	CHECK(stat(logp, &st) == 0 && S_ISDIR(st.st_mode));
	CHECK(stat(scratch_path("logs/beam.log"), &st) == 0 &&
	    S_ISREG(st.st_mode));
	/*
	 * P21: the convergence over, the prune: v0, nothing's and older
	 * than the newest, gone, and said in beam.log
	 */
	{
		char text[4096];
		uint64_t g, t;
		size_t n;
		FILE *f;

		CHECK(sh_zfs_snapinfo(z, v0[0], &g, &t, &c.c_err) == -1);
		cap_reset(&c);
		CHECK((f = fopen(scratch_path("logs/beam.log"), "r")) != NULL);
		n = fread(text, 1, sizeof (text) - 1, f);
		text[n] = '\0';
		(void) fclose(f);
		CHECK(strstr(text, "# prune tank/lake/foundations/"
		    "generic@v0\n") != NULL);
	}

	/* D14, D15: the pidfile holds the daemon's pid; the socket root's */
	(void) snprintf(wantpid, sizeof (wantpid), "%ld\n", (long)pid);
	CHECK((fd = open(lockp, O_RDONLY)) >= 0);
	CHECK((got = (int)read(fd, buf, sizeof (buf) - 1)) > 0);
	buf[got] = '\0';
	(void) close(fd);
	CHECK(strcmp(buf, wantpid) == 0);
	CHECK(stat(sockp, &st) == 0 && (st.st_mode & 0777) == 0600);

	/* D2, D3, ST5: no verb, an unknown one, too many words */
	CHECK(sht(0, noargs) == 2);
	CHECK(strcmp(obuf, "") == 0 && strcmp(ebuf, usage) == 0);
	CHECK(sht(1, frob) == 2);
	CHECK(strncmp(ebuf, "shtetl: frob: unknown command\n", 30) == 0 &&
	    strcmp(ebuf + 30, usage) == 0);
	CHECK(sht(3, extra) == 2);
	CHECK(strcmp(ebuf, usage) == 0);
	/*
	 * ST1 - ST4: a house's lines alone, web's a hand's version with no
	 * queue; a foundation's; a name of neither; an invalid name
	 */
	CHECK(sht(2, statweb) == 0 && strcmp(obuf, "house web active "
	    "v1-web\n") == 0 && strcmp(ebuf, "") == 0);
	CHECK(sht(2, statgen) == 0 && strcmp(obuf, "foundation generic "
	    "idle v1\n") == 0 && strcmp(ebuf, "") == 0);
	CHECK(sht(2, statnope) == 1 && strcmp(obuf, "") == 0 &&
	    strcmp(ebuf, "shtetl: nope: no such house or foundation\n") == 0);
	CHECK(sht(2, statbad) == 1 && strncmp(ebuf, "shtetl: bad/name: "
	    "invalid name: ", sizeof ("shtetl: bad/name: invalid name: ") -
	    1) == 0);

	/* D5: a second daemon while this one runs */
	cap_reset(&c);
	CHECK(sh_daemon_listen(lockp, scratch_path("sock2"), &lk, &sk,
	    &c.c_err) == 1);
	CHECK(cap_has(&c, "already running"));

	/* D6: a request in two writes, the header cut: answered whole */
	sh_wire_put(&b, SH_WIRE_ARGS, "status", 7);
	fd = raw();
	CHECK(write(fd, b.b_data, 3) == 3);
	(void) usleep(20000);
	CHECK(write(fd, b.b_data + 3, b.b_len - 3) == (ssize_t)b.b_len - 3);
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));
	drain(fd, &b);
	CHECK(sh_wire_get(&b, &kind, &p, &len) && kind == SH_WIRE_OUT &&
	    len == strlen(want) && memcmp(p, want, len) == 0);
	CHECK(sh_wire_get(&b, &kind, &p, &len) && kind == SH_WIRE_ERR &&
	    len == 0);
	CHECK(sh_wire_get(&b, &kind, &p, &len) && kind == SH_WIRE_EXIT &&
	    len == 1 && p[0] == 0);
	CHECK(!sh_wire_get(&b, &kind, &p, &len));
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));

	/* D7: a client that asks and leaves before the reply */
	sh_wire_put(&b, SH_WIRE_ARGS, "status", 7);
	fd = raw();
	CHECK(write(fd, b.b_data, b.b_len) == (ssize_t)b.b_len);
	(void) close(fd);
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));
	CHECK(status() == 0 && strcmp(obuf, want) == 0);

	/* D8: a client that says nothing and leaves */
	(void) close(raw());
	CHECK(status() == 0 && strcmp(obuf, want) == 0);

	/* D9: a record that is no request: hung up on, nothing sent */
	sh_wire_put(&b, SH_WIRE_OUT, "hello", 5);
	fd = raw();
	CHECK(write(fd, b.b_data, b.b_len) == (ssize_t)b.b_len);
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));
	drain(fd, &b);
	CHECK(b.b_len == 0);
	CHECK(status() == 0 && strcmp(obuf, want) == 0);

	/* D28: a terminal's type sent twice: hung up on, nothing sent */
	sh_wire_put(&b, SH_WIRE_TERM, "xterm", 5);
	sh_wire_put(&b, SH_WIRE_TERM, "xterm", 5);
	sh_wire_put(&b, SH_WIRE_ARGS, "status", 7);
	fd = raw();
	CHECK(write(fd, b.b_data, b.b_len) == (ssize_t)b.b_len);
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));
	drain(fd, &b);
	CHECK(b.b_len == 0);
	CHECK(status() == 0 && strcmp(obuf, want) == 0);

	/*
	 * D16:a request and a reply far larger than the socket takes in
	 * one write: an unknown verb of 256 KiB, said back in its refusal
	 */
	big = sh_calloc(1, BIG + 1);
	(void) memset(big, 'x', BIG);
	CHECK(sht(1, &big) == 2);
	CHECK(elen == 8 + BIG + 18 + strlen(usage) &&
	    strncmp(ebuf + 8 + BIG, ": unknown command\n", 18) == 0);

	/* D17: a reader that does not read holds up nobody */
	sh_wire_put(&b, SH_WIRE_ARGS, big, BIG + 1);
	fd = raw();
	for (len = 0; len < b.b_len; len += (size_t)got)
		CHECK((got = (int)write(fd, b.b_data + len, b.b_len - len)) >
		    0);
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));
	CHECK(status() == 0 && strcmp(obuf, want) == 0);
	drain(fd, &b);
	CHECK(sh_wire_get(&b, &kind, &p, &len) && kind == SH_WIRE_OUT &&
	    len == 0);
	CHECK(sh_wire_get(&b, &kind, &p, &len) && kind == SH_WIRE_ERR &&
	    len == 8 + BIG + 18 + strlen(usage));
	CHECK(sh_wire_get(&b, &kind, &p, &len) && kind == SH_WIRE_EXIT &&
	    p[0] == 2);
	free(b.b_data);
	(void) memset(&b, 0, sizeof (b));
	free(big);

	/* D19: show: the site's settings, from zconfig where it is mounted */
	CHECK(sht(1, site) == 0 && strcmp(ebuf, "") == 0);
	CHECK(strstr(obuf, "properties {\n    default {\n"
	    "        # (built-in)\n        atime: off\n") == obuf);
	CHECK(strstr(obuf, "run {\n    # shtetl.conf\n    keep: 3\n}\n") !=
	    NULL);

	/* D20: show RECIPE: it merged */
	CHECK(sht(2, web) == 0 && strcmp(ebuf, "") == 0);
	CHECK(strstr(obuf, "# web: a container's recipe, its imports "
	    "merged\n") == obuf);
	CHECK(strstr(obuf, "    # containers/web/recipe\n    nginx\n") != NULL);

	/* D21: a refused recipe: its words, nothing shown, 1 */
	CHECK(sht(2, broken) == 1 && strcmp(obuf, "") == 0);
	CHECK(strcmp(ebuf, "shtetl: containers/broken/recipe: pkgs: "
	    "invalid key\n") == 0);

	/* D22: two recipes: the usage, 2 */
	CHECK(sht(3, two) == 2 && strcmp(ebuf, usage) == 0);

	/* F16: roll with no foundation, a bad name, no build space */
	CHECK(sht(1, roll) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(2, rollbad) == 1 && strncmp(ebuf, "shtetl: bad/name: "
	    "invalid name: ", sizeof ("shtetl: bad/name: invalid name: ") -
	    1) == 0);
	CHECK(sht(2, rollgen) == 1 &&
	    strcmp(ebuf, "shtetl: no build space\n") == 0);
	/* SC5, SC6: a scheduled roll of a house; another word, one more */
	CHECK(sht(3, rollsweb) == 1 &&
	    strcmp(ebuf, "shtetl: web: no such foundation\n") == 0);
	CHECK(sht(3, rollsx) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(4, rollsmore) == 2 && strcmp(ebuf, usage) == 0);
	/* U6: pkg with no name; one no house has, a foundation's among them */
	CHECK(sht(1, pkg) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(2, pkgnope) == 1 &&
	    strcmp(ebuf, "shtetl: nope: no such house\n") == 0);
	CHECK(sht(2, pkggen) == 1 &&
	    strcmp(ebuf, "shtetl: generic: no such house\n") == 0);
	CHECK(status() == 0 && strcmp(obuf, want) == 0);
	/* H16: create's words; a name, a foundation, a house there */
	CHECK(sht(2, create) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(4, createbad) == 1 && strncmp(ebuf, "shtetl: bad/name: "
	    "invalid name: ", sizeof ("shtetl: bad/name: invalid name: ") -
	    1) == 0);
	/* N16: a name jail(8) would take for a jail's id */
	CHECK(sht(4, create123) == 1 &&
	    strcmp(ebuf, "shtetl: 123: invalid name: digits only\n") == 0);
	CHECK(sht(4, createnope) == 1 &&
	    strcmp(ebuf, "shtetl: nope: no such foundation\n") == 0);
	CHECK(sht(4, createweb) == 1 &&
	    strcmp(ebuf, "shtetl: web: exists\n") == 0);
	/*
	 * QZ11 - QZ13: asked of the person, and answered, their answers
	 * held to the recipe, which has a value neither may be; one given
	 * with the command not asked; one they give up; nobody to ask
	 */
	(void) scratch_write("zconfig/containers/q/recipe", "datasets {\n"
	    "d: @port@\n}\nquiz {\nport {\nask: Which port\n}\npw {\n"
	    "ask: Pass\nnostore\n}\n}\n");
	CHECK(shtask(4, createq) == 1 &&
	    strcmp(quizzed, "port Which port\npw! Pass\n") == 0 &&
	    strcmp(ebuf, "shtetl: containers/q/recipe: datasets.d: invalid "
	    "mount point \"8 0\": not an absolute path\n") == 0);
	CHECK(shtask(5, createq) == 1 && strcmp(quizzed, "pw! Pass\n") == 0 &&
	    strstr(ebuf, "\"9\"") != NULL);
	refuse = 1;
	CHECK(shtask(4, createq) == 1 && strcmp(ebuf, "") == 0);
	CHECK(sht(4, createq) == 1 &&
	    strcmp(ebuf, "shtetl: q: quiz not answered\n") == 0);
	CHECK(sht(5, createword) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(unlink(scratch_path("zconfig/containers/q/recipe")) == 0);
	CHECK(rmdir(scratch_path("zconfig/containers/q")) == 0);
	CHECK(status() == 0 && strcmp(obuf, want) == 0);
	/*
	 * V7, W14: one namespace: a foundation's name created refused; a
	 * house's name rolled the house's roll, refused at once, v1-web,
	 * made by hand, being a clone of no foundation version, which
	 * nothing waits for (and so the queue never stalled it, Q9)
	 */
	CHECK(sht(4, creategen) == 1 &&
	    strcmp(ebuf, "shtetl: generic: a foundation\n") == 0);
	CHECK(sht(2, rollweb) == 1 &&
	    strcmp(ebuf, "shtetl: web: up to date\n") == 0);
	/*
	 * V8, V2, V1, V4: save's words; web saved and upgraded, the reply
	 * at once and empty, its recipe's packages named; the snapshots
	 * after its create snapshot
	 */
	CHECK(sht(1, save) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(2, savenope) == 1 &&
	    strcmp(ebuf, "shtetl: nope: no such house\n") == 0);
	CHECK(sht(2, saveweb) == 0 && strcmp(obuf, "") == 0 &&
	    strcmp(ebuf, "") == 0);
	CHECK(sht(2, pkgweb) == 0 && strcmp(obuf, "") == 0 &&
	    strcmp(ebuf, "") == 0);
	CHECK(settled() == 0 && strcmp(obuf, want) == 0);
	CHECK(strcmp(kinds("fast/run/containers/v1-web"), "create save pkg ") ==
	    0);
	CHECK((p = slurp(scratch_path("fake.log"))) != NULL &&
	    strstr(p, "pkg -j web upgrade -y -- nginx tree\n") != NULL);

	/*
	 * Q12, Q11: freeze's words, a foundation's name no house's; web
	 * frozen, the reply at once and empty, stalled in status; shtetl
	 * roll web lifts it though nothing waits for web, "up to date"
	 */
	CHECK(sht(1, freeze) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(2, freezegen) == 1 &&
	    strcmp(ebuf, "shtetl: generic: no such house\n") == 0);
	CHECK(sht(2, freezeweb) == 0 && strcmp(obuf, "") == 0 &&
	    strcmp(ebuf, "") == 0);
	CHECK(status() == 0 &&
	    strstr(obuf, "house web stalled frozen\n") != NULL);
	CHECK(sht(2, rollweb) == 1 &&
	    strcmp(ebuf, "shtetl: web: up to date\n") == 0);
	CHECK(status() == 0 && strcmp(obuf, want) == 0);

	/*
	 * O15, O10: restore's words; a name no house's; a version the lake
	 * does not hold, ZFS's words, the house as it was; a VERSION not
	 * one name, a child's, whose parent's shtetl:house would pass for
	 * web's, or one with a character ZFS takes in no name
	 */
	CHECK(sht(2, restoreweb) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(sht(3, restoregen) == 1 &&
	    strcmp(ebuf, "shtetl: generic: no such house\n") == 0);
	CHECK(sht(3, restorenope) == 1 &&
	    strstr(ebuf, "tank/lake/containers/nope") != NULL);
	/* SY13: a system's version, of the lake's systems */
	CHECK(sht(3, restorebox) == 1 &&
	    strstr(ebuf, "tank/lake/systems/nope") != NULL);
	CHECK(sht(3, restorechild) == 1 && strcmp(ebuf, "shtetl: "
	    "15.1-releng-T-web/var: invalid name: not one name\n") == 0);
	CHECK(sht(3, restoreat) == 1 && strcmp(ebuf, "shtetl: v@x: invalid "
	    "name: invalid character\n") == 0);
	/* NS33: --stop-nested taken, any other third word the usage */
	CHECK(sht(4, restorestop) == 1 && strstr(ebuf, "nope") != NULL);
	CHECK(sht(4, restoreword) == 2 && strcmp(ebuf, usage) == 0);
	CHECK(status() == 0 && strcmp(obuf, want) == 0);

	test_repo();
	/* D10: SIGTERM: exit 0, the socket gone */
	CHECK(down() == 0);
	CHECK(stat(sockp, &st) != 0);
	/* N15: and no jail stopped (Q-J1) */
	CHECK((p = slurp(scratch_path("fake.log"))) != NULL &&
	    strstr(p, " -r ") == NULL);
	/* D25: the lake's foundation not beamed: no house on the run */
	{
		uint64_t g, t;

		CHECK(sh_zfs_snapinfo(z, "fast/run/foundations/generic@v1",
		    &g, &t, &c.c_err) == -1);
		cap_reset(&c);
	}
	test_outer();

	/* D23: zconfig not mounted: said, 1 */
	CHECK(sh_zfs_unmount(z, "tank/config", &c.c_err) == 0);
	up();
	CHECK(sht(1, site) == 1 &&
	    strcmp(ebuf, "shtetl: tank/config: not mounted\n") == 0);
	/* RP2: and the repository's: said, 1 */
	CHECK(sht(3, repox) == 1 &&
	    strcmp(ebuf, "shtetl: tank/config: not mounted\n") == 0);
	CHECK(down() == 0);

	/* D24: no config space at all: said, 1 */
	zfake_reset();
	zfake_pool("tank");
	zfake_pool("fast");
	CHECK(sh_zfs_create(z, "tank/lake", &lake, 1, &c.c_err) == 0);
	up();
	CHECK(sht(1, site) == 1 &&
	    strcmp(ebuf, "shtetl: no config space\n") == 0);
	CHECK(sht(3, repox) == 1 &&
	    strcmp(ebuf, "shtetl: no config space\n") == 0);
	/* D25: no run: no beam, and no line of it */
	CHECK(status() == 0 && strcmp(obuf, "space lake tank/lake\n") == 0);
	/*
	 * FA1: its facts, as libucl writes JSON: no beam; the lake's pool;
	 * the lake's root, using what it and the five it keeps below it
	 * refer to, those five after it; FA16: no foundation, so the
	 * crontab, not there, not read
	 */
	CHECK(unlink(cronp) == 0);
	(void) snprintf(other, sizeof (other), "{\n    \"spaces\": {\n"
	    "        \"lake\": \"tank/lake\"\n    },\n"
	    "    \"foundations\": [\n\n    ],\n    \"houses\": [\n\n    ],\n"
	    "    \"pools\": [\n        {\n"
	    "            \"name\": \"tank\",\n"
	    "            \"health\": \"ONLINE\",\n"
	    "            \"size\": 1073741824,\n"
	    "            \"allocated\": 0,\n"
	    "            \"free\": 1073741824,\n"
	    "            \"spaces\": [\n                \"lake\"\n"
	    "            ]\n        }\n    ],\n    \"datasets\": [\n"
	    "        {\n            \"name\": \"tank/lake\",\n"
	    "            \"space\": \"lake\",\n"
	    "            \"used\": 589824,\n");
	CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
	    strncmp(obuf, other, strlen(other)) == 0 &&
	    is(fact(obuf, "datasets"), "[6]") &&
	    is(fact(obuf, "datasets.5.name"), "tank/lake/data") &&
	    fact(obuf, "beam") == NULL);
	(void) scratch_write("crontab", "");
	CHECK(down() == 0);

	/*
	 * Q13, Q15 - Q17, D26, D27: attended rolls through the daemon. A
	 * house, app, a clone of the run's copy of a foundation af at s1,
	 * s2 waiting there, arrived, its branch releng/15.1; ZFS refusing
	 * each roll's final save, so that it stalls at it: what the person
	 * is told is its reply at the roll's end
	 */
	{
		static const struct sh_zprop app[] = {
			{ "shtetl:house", "app" }, { "canmount", "noauto" }
		};
		static const struct sh_zprop arrived[] = {
			{ "shtetl:kind", "create" },
			{ "shtetl:branch", "releng/15.1" }
		};
		static const struct sh_zprop created = {
			"shtetl:kind", "create"
		};
		static const struct sh_zprop dapp[] = {
			{ "shtetl:house", "app" }, { "canmount", "off" }
		};
		const char *const s1[] = { "fast/run/foundations/af@s1" };
		const char *const s2[] = { "fast/run/foundations/af@s2" };
		static const struct sh_zprop sa[] = {
			{ "shtetl:house", "sa" }, { "canmount", "noauto" }
		};
		static const struct sh_zprop dsa[] = {
			{ "shtetl:house", "sa" }, { "canmount", "off" }
		};
		const char *const c1[] = { "fast/run/containers/v1-app@c" };
		const char *const c2[] = { "fast/run/systems/v1-sa@c" };
		char *rollapp[] = { "roll", "app" };
		char *rollsa[] = { "roll", "sa" };
		struct sh_buf b = { NULL, 0, 0 };
		size_t n;
		char *stat1[] = { "status" };
		char *statapp[] = { "status", "app" };
		char said[1200];
		struct sh_spaces sp;
		int fds[2], w;
		pid_t kid;
		FILE *f;

		zfake_reset();
		zfake_pool("tank");
		zfake_pool("fast");
		CHECK(sh_zfs_create(z, "tank/lake", &lake, 1, &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "tank/config", config, 2,
		    &c.c_err) == 0 && sh_zfs_mount(z, "tank/config",
		    &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "fast/run", &run, 1, &c.c_err) == 0);
		CHECK(sh_spaces_find(z, &sp, &c.c_err) == 0 &&
		    sh_spaces_skeleton(z, &sp, &c.c_err) == 0);
		sh_spaces_free(&sp);
		conts.zp_value = scratch_path("conts2");
		CHECK(sh_zfs_set(z, "fast/run/containers", "mountpoint",
		    conts.zp_value, &c.c_err) == 0);
		CHECK(sh_zfs_set(z, "fast/run/foundations", "mountpoint",
		    scratch_path("copies2"), &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "fast/run/foundations/af", NULL, 0,
		    &c.c_err) == 0);
		(void) scratch_write("copies2/af/.zfs/snapshot/s2/var/db/"
		    "shtetl/foundation/recipe",
		    "branch: releng/15.1\nkernel: GENERIC\n");
		CHECK(sh_zfs_snapshot(z, s1, 1, arrived, 2, &c.c_err) == 0);
		CHECK(sh_zfs_snapshot(z, s2, 1, arrived, 2, &c.c_err) == 0);
		CHECK(sh_zfs_clone(z, s1[0], "fast/run/containers/v1-app",
		    app, 2, &c.c_err) == 0);
		CHECK(sh_zfs_snapshot(z, c1, 1, &created, 1, &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "fast/run/data/app", dapp, 2,
		    &c.c_err) == 0);
		(void) scratch_write("conts2/app/.zfs/snapshot/c/var/db/shtetl/"
		    "house/recipe", "pkg: x\n");
		(void) scratch_write("zconfig/containers/app/recipe",
		    "pkg: x\n");
		/* frozen, or the queue would roll it as the daemon starts */
		CHECK(sh_zfs_set(z, "fast/run/containers/v1-app",
		    "shtetl:stall", "frozen", &c.c_err) == 0);
		up();
		CHECK(until_status("house app stalled frozen\n"));
		/* ST1: app's lines alone: its state, s2 queued after s1 */
		CHECK(sht(2, statapp) == 0 && strcmp(obuf, "house app stalled "
		    "frozen\nhouse app queued s2\n") == 0 &&
		    strcmp(ebuf, "") == 0);
		/* FA5: its facts: frozen on v1-app, s2 queued */
		CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
		    is(fact(obuf, "houses.0.name"), "app") &&
		    is(fact(obuf, "houses.0.state"), "stalled") &&
		    is(fact(obuf, "houses.0.stall"), "frozen") &&
		    is(fact(obuf, "houses.0.version"), "v1-app") &&
		    is(fact(obuf, "houses.0.queued"), "[1]") &&
		    is(fact(obuf, "houses.0.queued.0"), "s2"));
		/*
		 * FA21: frozen; FA22: on af at s1, the clone's origin;
		 * FA26: its layers, its own nearest
		 */
		CHECK(is(fact(obuf, "houses.0.frozen"), "true") &&
		    is(fact(obuf, "houses.0.foundation"), "af") &&
		    is(fact(obuf, "houses.0.on"), "s1") &&
		    is(fact(obuf, "houses.0.layers.0"),
		    "containers/app"));
		/*
		 * ST10, FA6, FA26: its recipe in zconfig refused now: its
		 * queue its version's all the same, no layers, nothing said
		 */
		(void) scratch_write("zconfig/containers/app/recipe",
		    "pkgs: 1\n");
		CHECK(status() == 0 && strstr(obuf, "house app stalled "
		    "frozen\nhouse app queued s2\n") != NULL);
		CHECK(sht(1, facts) == 0 && strcmp(ebuf, "") == 0 &&
		    is(fact(obuf, "houses.0.queued"), "[1]") &&
		    fact(obuf, "houses.0.layers") == NULL &&
		    is(fact(obuf, "houses.0.frozen"), "true"));

		/* D26: descriptors with a request no act takes: let go */
		w = term(fds);
		CHECK(shtfd(1, stat1, fds) == 0);
		CHECK(let_go(w, fds));

		/*
		 * Q13, D27, D26: shtetl roll app from a terminal: the reply
		 * held to the roll's end, its stall, 1; the descriptors the
		 * roll's, let go at its end
		 */
		w = term(fds);
		zfake_fail("snapshot");
		CHECK(shtfd(2, rollapp, fds) == 1 && strcmp(obuf, "") == 0 &&
		    strcmp(ebuf, "shtetl: app: stalled save: zfake: snapshot "
		    "failed as asked\n") == 0);
		/*
		 * HO1: its steps heard as each began, the roll's and then its
		 * undoing's, the reply after them
		 */
		CHECK(strcmp(steps, "s jail\ns save\ns stall\ns trim\n"
		    "s block\ns jail\ns undo\n") == 0);
		CHECK(let_go(w, fds));
		CHECK(status() == 0 && strstr(obuf, "house app stalled save: "
		    "zfake: snapshot failed as asked\n") != NULL);

		/*
		 * Q15: the command's SIGINT while its roll goes, the jail's
		 * stop held: it half-closes and waits on, and is told the
		 * roll's end, the stall lifted and set again; HO3: with no
		 * listener, as the shtetl command sends, the steps dropped
		 * and the reply alone; HO4: the signal that half-closed it
		 * said to its caller
		 */
		(void) scratch_write("fake.log.hold", "");
		zfake_fail("snapshot");
		w = term(fds);
		deaf = 1;
		CHECK((kid = fork()) >= 0);
		if (kid == 0) {
			int r = shtfd(2, rollapp, fds);

			if ((f = fopen(scratch_path("q15"), "w")) != NULL) {
				(void) fprintf(f, "%d %d %s", r, sig, ebuf);
				(void) fclose(f);
			}
			_exit(0);
		}
		deaf = 0;
		CHECK(until_status("house app rolling "));
		CHECK(kill(kid, SIGINT) == 0);
		CHECK(waitpid(kid, NULL, 0) == kid);
		(void) unlink(scratch_path("fake.log.hold"));
		CHECK((f = fopen(scratch_path("q15"), "r")) != NULL &&
		    fgets(buf, sizeof (buf), f) != NULL);
		(void) fclose(f);
		(void) snprintf(said, sizeof (said), "1 %d shtetl: app: "
		    "stalled save: zfake: snapshot failed as asked\n", SIGINT);
		CHECK(strcmp(buf, said) == 0);
		CHECK(let_go(w, fds));

		/*
		 * Q16, HO6: the command killed while its roll goes, its steps
		 * told to a closed socket: the reply dropped, the roll ended
		 * and stalled, the daemon answering
		 */
		(void) scratch_write("fake.log.hold", "");
		zfake_fail("snapshot");
		w = term(fds);
		CHECK((kid = fork()) >= 0);
		if (kid == 0) {
			(void) shtfd(2, rollapp, fds);
			_exit(0);
		}
		CHECK(until_status("house app rolling "));
		CHECK(kill(kid, SIGKILL) == 0);
		CHECK(waitpid(kid, NULL, 0) == kid);
		(void) unlink(scratch_path("fake.log.hold"));
		CHECK(until_status("house app stalled save: "));
		(void) close(w);
		(void) close(fds[0]);

		/* Q17, HO7: from no terminal: the reply at once, no steps */
		zfake_fail("snapshot");
		CHECK(sht(2, rollapp) == 0 && strcmp(ebuf, "") == 0);
		CHECK(until_status("house app stalled save: "));
		CHECK(down() == 0);

		/*
		 * D28: the terminal's type sent with its descriptors, the
		 * picker's TERM, a daemon with a TERM of its own, app's replay
		 * onto s2 stopping at its conflicts: no type sent, the picker
		 * has no TERM and refuses, exit 1, the answer unread, the roll
		 * stalled, its refusal the stall's why (HO8); sent, the picker
		 * reads the answer and ends 0, and the roll goes on past it to
		 * its packages, where it stalls lending resolv.conf: the
		 * fixture lays no tree in s2. The roll reads the lake's af, the
		 * owner of the run's copy, made after the start so that the
		 * beam leaves the fixture be
		 */
		rbfake_end("fast/run/containers/s2-app", 1);
		CHECK(setenv("TERM", "xterm", 1) == 0);
		up();
		CHECK(until_status("house app stalled save: "));
		CHECK(sh_zfs_create(z, "tank/lake/foundations/af", NULL, 0,
		    &c.c_err) == 0);
		CHECK(unsetenv("TERM") == 0);
		w = term(fds);
		CHECK(write(w, "keep\n", 5) == 5);
		CHECK(shtfd(2, rollapp, fds) == 1 && strcmp(ebuf, "shtetl: "
		    "app: stalled picker: zfs_rebase-picker: the picker needs "
		    "TERM set to the terminal's type\n") == 0);
		/* HO2: the picker heard as on the terminal, then the undoing */
		CHECK(strstr(steps, "s replay\nh picker\ns stall\n") != NULL);
		CHECK(!let_go(w, fds));
		/* its save a second on: same-second names collide (ruled) */
		(void) sleep(1);
		CHECK(setenv("TERM", "xterm", 1) == 0);
		w = term(fds);
		CHECK(write(w, "keep\n", 5) == 5);
		(void) snprintf(said, sizeof (said), "shtetl: app: stalled "
		    "resolv.conf: %s: No such file or directory\n",
		    scratch_path("conts2/s2-app/etc/resolv.conf"));
		CHECK(shtfd(2, rollapp, fds) == 1 && strcmp(ebuf, said) == 0);
		/* HO2: and the step after the picker heard as any other */
		CHECK(strstr(steps, "s replay\nh picker\ns place\n") != NULL);
		CHECK(let_go(w, fds));
		CHECK(down() == 0);
		CHECK(unsetenv("TERM") == 0);
		rbfake_reset();

		/*
		 * HO5: an attended roll that ends before its request is
		 * answered: a system's, sa, a clone of af at s1, its save
		 * refused, and its undoing all calls: its steps, its reply
		 * once, and the connection closed
		 */
		CHECK(sh_zfs_set(z, "fast/run/systems", "mountpoint",
		    scratch_path("syss2"), &c.c_err) == 0);
		CHECK(sh_zfs_clone(z, s1[0], "fast/run/systems/v1-sa", sa, 2,
		    &c.c_err) == 0);
		CHECK(sh_zfs_snapshot(z, c2, 1, &created, 1, &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "fast/run/data/sa", dsa, 2,
		    &c.c_err) == 0);
		(void) scratch_write("syss2/sa/.zfs/snapshot/c/var/db/shtetl/"
		    "house/recipe", "pkg: x\n");
		CHECK(sh_zfs_set(z, "fast/run/systems/v1-sa", "shtetl:stall",
		    "frozen", &c.c_err) == 0);
		up();
		CHECK(until_status("house sa stalled frozen\n"));
		w = term(fds);
		zfake_fail("snapshot");
		CHECK(rawfd(2, rollsa, fds, &b) == 0);
		(void) close(w);
		(void) close(fds[0]);
		for (n = 0; sh_wire_get(&b, &kind, &p, &len); n++) {
			said[n] = (char)kind;
			if (kind == SH_WIRE_ERR)
				(void) snprintf(buf, sizeof (buf), "%.*s",
				    (int)len, p);
		}
		said[n] = '\0';
		CHECK(strcmp(said, "sssssoex") == 0 && strcmp(buf, "shtetl: "
		    "sa: stalled save: zfake: snapshot failed as asked\n") ==
		    0);
		free(b.b_data);
		CHECK(down() == 0);
	}

	/*
	 * SC1, SC2, SC4: scheduled rolls with a build space: g, idle,
	 * rolled, its roll stalling at once for want of a recipe; s,
	 * stalled, refused, its stall kept; n, no foundation, a first roll
	 */
	{
		static const struct sh_zprop build[] = {
			{ "shtetl:space", "build" }, { "mountpoint", NULL }
		};
		static const char *const g1[] = {
			"tank/lake/foundations/g@v1"
		};
		static const char *const s1[] = {
			"tank/lake/foundations/s@v1"
		};
		char *rollsg[] = { "roll", "g", "--scheduled" };
		char *rollss[] = { "roll", "s", "--scheduled" };
		char *rollsn[] = { "roll", "n", "--scheduled" };
		struct sh_zprop bd[2];
		char v[64];

		bd[0] = build[0];
		bd[1] = build[1];
		bd[1].zp_value = scratch_path("zbuild");
		zfake_reset();
		zfake_pool("tank");
		zfake_pool("fast");
		CHECK(sh_zfs_create(z, "tank/lake", &lake, 1, &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "tank/config", config, 2,
		    &c.c_err) == 0 && sh_zfs_mount(z, "tank/config",
		    &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "tank/build", bd, 2, &c.c_err) == 0 &&
		    sh_zfs_mount(z, "tank/build", &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "tank/lake/foundations", NULL, 0,
		    &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "tank/lake/foundations/g", NULL, 0,
		    &c.c_err) == 0 && sh_zfs_snapshot(z, g1, 1, NULL, 0,
		    &c.c_err) == 0);
		CHECK(sh_zfs_create(z, "tank/lake/foundations/s", NULL, 0,
		    &c.c_err) == 0 && sh_zfs_snapshot(z, s1, 1, NULL, 0,
		    &c.c_err) == 0);
		CHECK(sh_zfs_set(z, "tank/lake/foundations/s", "shtetl:stall",
		    "make: why", &c.c_err) == 0);
		up();
		CHECK(until_status("foundation s stalled make: why\n"));
		CHECK(sht(3, rollss) == 1 &&
		    strcmp(ebuf, "shtetl: s: stalled\n") == 0);
		CHECK(sh_zfs_user(z, "tank/lake/foundations/s", "shtetl:stall",
		    v, sizeof (v), &c.c_err) == 0 && strcmp(v, "make: why") ==
		    0);
		CHECK(sht(3, rollsg) == 0 && strcmp(obuf, "") == 0 &&
		    strcmp(ebuf, "") == 0);
		CHECK(until_status("foundation g stalled head: "));
		CHECK(sht(3, rollsn) == 0 && strcmp(obuf, "") == 0 &&
		    strcmp(ebuf, "") == 0);
		CHECK(down() == 0);
		CHECK((p = slurp(scratch_path("logs/n.log"))) != NULL &&
		    strstr(p, "# failed: ") != NULL);
	}

	/* D11: no daemon: the command says what connect said, exit 1 */
	CHECK(status() == 1);
	CHECK(strncmp(ebuf, "shtetl: ", 8) == 0 && strstr(ebuf, sockp) != NULL);
	CHECK(strcmp(obuf, "") == 0);

	/*
	 * D29: a child the daemon forked that outlives it, as a send's
	 * does (O19), holds no lock: the next daemon starts while it runs
	 */
	{
		int fds[2], ws;
		pid_t kid;
		char ok;

		CHECK(pipe(fds) == 0);
		CHECK((kid = fork()) >= 0);
		if (kid == 0) {
			if (sh_daemon_listen(lockp, sockp, &lk, &sk,
			    &c.c_err) != 0 || fork() != 0)
				_exit(0);
			/* the grandchild: until the test closes its end */
			(void) close(fds[1]);
			(void) read(fds[0], &ok, 1);
			_exit(0);
		}
		(void) close(fds[0]);
		CHECK(waitpid(kid, &ws, 0) == kid);
		cap_reset(&c);
		CHECK(sh_daemon_listen(lockp, sockp, &lk, &sk, &c.c_err) == 0);
		(void) close(sk);
		(void) close(lk);
		(void) close(fds[1]);
	}

	/* D13: spaces refused: the daemon never starts, the socket gone */
	CHECK(sh_zfs_create(z, "fast/lake", &lake, 1, &c.c_err) == 0);
	cap_reset(&c);
	CHECK(sh_daemon_listen(lockp, sockp, &lk, &sk, &c.c_err) == 0);
	CHECK(sh_daemon_run(sk, sockp, z, logp, jailp, cronp, loadp,
	    &c.c_err) == -1);
	CHECK(cap_has(&c, "two lake roots: fast/lake and tank/lake"));
	CHECK(stat(sockp, &st) != 0);
	(void) close(sk);
	(void) close(lk);

	free(obuf);
	free(ebuf);
	sh_zfs_close(z);
	cap_close(&c);
	scratch_clean();
	return (0);
}
