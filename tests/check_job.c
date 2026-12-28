/*
 * Jobs and the builder, src/core/job.c and builder.c: families J and
 * T of tests/MATRIX.md. The children are sh -c scripts, and calls
 * forked.
 */

#include <sys/types.h>
#include <sys/event.h>
#include <sys/time.h>

#include <errno.h>
#include <signal.h>

#include "check.h"
#include "core/builder.h"
#include "core/job.h"

static char *logbuf;
static size_t loglen;
static FILE *logf;
static struct sh_job job;
static int ended;
static char why[1024];

static void
end(struct sh_job *j, const char *w, void *arg)
{
	(void) j;
	(void) arg;
	ended++;
	(void) snprintf(why, sizeof (why), "%s", w != NULL ? w : "(well)");
}

/* A fresh job, its log empty. */
static void
fresh(void)
{
	if (logf != NULL)
		(void) fclose(logf);
	free(logbuf);
	logbuf = NULL;
	CHECK((logf = open_memstream(&logbuf, &loglen)) != NULL);
	sh_job_init(&job, logf, end, NULL);
	ended = 0;
}

static void
child(const char *step, const char *script)
{
	const char *argv[] = { "sh", "-c", script, NULL };

	sh_job_child(&job, step, argv);
}

/* KQ's events handed to the job until it ends: no more than 20 s. */
static void
wait_end(int kq)
{
	struct timespec ts = { 20, 0 };
	struct kevent ev[8];
	int i, n;

	while (!ended) {
		CHECK((n = kevent(kq, NULL, 0, ev, 8, &ts)) > 0);
		for (i = 0; i < n; i++)
			sh_job_event(ev[i].udata, kq, &ev[i]);
	}
}

/* The job run to its end: its why, the log in logbuf. */
static const char *
run(void)
{
	int kq;

	CHECK((kq = kqueue()) >= 0);
	sh_job_run(&job, kq);
	wait_end(kq);
	(void) close(kq);
	(void) fflush(logf);
	CHECK(ended == 1);
	return (why);
}

static int
logged(const char *s)
{
	(void) fflush(logf);
	return (logbuf != NULL && strstr(logbuf, s) != NULL);
}

/* Calls: one that adds a child, one that fails, one that notes it ran. */
static int called;

static int
call_adds(struct sh_job *j, void *arg, struct sh_err *e)
{
	(void) j;
	(void) arg;
	(void) e;
	child("added", "echo added");
	return (0);
}

static int
call_fails(struct sh_job *j, void *arg, struct sh_err *e)
{
	(void) j;
	(void) arg;
	sh_errf(e, "var/db: a link");
	return (-1);
}

static int
call_notes(struct sh_job *j, void *arg, struct sh_err *e)
{
	(void) j;
	(void) arg;
	(void) e;
	called++;
	return (0);
}

/*
 * Forked calls: one that writes, a while later, what it set; one that
 * fails; one that sends itself SIGTERM; one that leaves a child of its
 * own, its pid written, and waits.
 */
static int forked;

static int
fork_writes(struct sh_job *j, void *arg, struct sh_err *e)
{
	(void) j;
	(void) arg;
	(void) e;
	forked = 1;
	(void) usleep(300000);
	(void) dprintf(1, "forked %d\n", forked);
	return (0);
}

static int
fork_fails(struct sh_job *j, void *arg, struct sh_err *e)
{
	(void) j;
	(void) arg;
	sh_errf(e, "zrun/foundations/f: no such filesystem");
	return (-1);
}

static int
fork_term(struct sh_job *j, void *arg, struct sh_err *e)
{
	(void) j;
	(void) arg;
	(void) e;
	(void) kill(getpid(), SIGTERM);
	(void) sleep(5);
	return (0);
}

static int
fork_leaves(struct sh_job *j, void *arg, struct sh_err *e)
{
	pid_t pid;

	(void) j;
	(void) arg;
	(void) e;
	if ((pid = fork()) == 0) {
		(void) sleep(30);
		_exit(0);
	}
	(void) dprintf(1, "%ld\n", (long)pid);
	(void) sleep(30);
	return (0);
}

/*
 * A forked call that says a line, then closes every descriptor it has,
 * its output's every copy among them, and lives on a second.
 */
static int
fork_quiet(struct sh_job *j, void *arg, struct sh_err *e)
{
	int fd;

	(void) j;
	(void) arg;
	(void) e;
	(void) dprintf(1, "said\n");
	for (fd = 0; fd < 256; fd++)
		(void) close(fd);
	(void) sleep(1);
	return (0);
}

/* Whether the process PID is gone, waited for up to 5 s. */
static int
gone(pid_t pid)
{
	int i;

	for (i = 0; i < 50; i++) {
		if (kill(pid, 0) != 0 && errno == ESRCH)
			return (1);
		(void) usleep(100000);
	}
	return (0);
}

/* The lines of the log so far. */
static int
lines(void)
{
	const char *p;
	int n = 0;

	(void) fflush(logf);
	for (p = logbuf; p != NULL && (p = strchr(p, '\n')) != NULL; p++)
		n++;
	return (n);
}

/* The number the line after the step's own, "# STEP", holds. */
static pid_t
logged_pid(void)
{
	(void) fflush(logf);
	return ((pid_t)strtol(strchr(logbuf, '\n') + 1, NULL, 10));
}

static int order[4], norder;

static void
turn(void *arg)
{
	order[norder++] = (int)(intptr_t)arg;
}

int
main(void)
{
	struct sh_builder b;
	char big[5000];
	int kq;

	/* J1: children in order, each line logged after its step's own */
	fresh();
	child("a", "echo one; echo two");
	child("b", "echo three");
	CHECK(strcmp(run(), "(well)") == 0);
	CHECK(strcmp(logbuf, "# a\none\ntwo\n# b\nthree\n") == 0);
	CHECK(sh_job_step(&job) == NULL);

	/* J2: a child that fails ends it, its lines logged, no step after */
	fresh();
	child("a", "echo a");
	child("b", "echo b1; echo b2 >&2; exit 3");
	child("c", "echo c");
	CHECK(strcmp(run(), "b: exited 3") == 0);
	CHECK(logged("b1\n") && logged("b2\n") && !logged("# c"));

	/* J4: calls, one adding a step, one failing with its words */
	fresh();
	called = 0;
	sh_job_call(&job, "adds", call_adds, NULL);
	sh_job_call(&job, "notes", call_notes, NULL);
	CHECK(strcmp(run(), "(well)") == 0);
	CHECK(called == 1 && logged("# added\nadded\n"));
	fresh();
	sh_job_call(&job, "inject", call_fails, NULL);
	child("after", "echo after");
	CHECK(strcmp(run(), "inject: var/db: a link") == 0);
	CHECK(!logged("after"));

	/* J5: killed by a signal */
	fresh();
	child("k", "kill -9 $$");
	CHECK(strcmp(run(), "k: killed by signal 9") == 0);

	/* J6: a program not there */
	fresh();
	{
		const char *argv[] = { "/nonexistent/shtetl-x", NULL };

		sh_job_child(&job, "x", argv);
	}
	CHECK(strcmp(run(), "x: exited 127") == 0);
	CHECK(logged("/nonexistent/shtetl-x: No such file or directory"));

	/* J7: a last line with no newline told all the same */
	fresh();
	child("n", "printf 'no newline'");
	CHECK(strcmp(run(), "(well)") == 0);
	CHECK(strcmp(logbuf, "# n\nno newline\n") == 0);

	/* J8: a line longer than 4096 told in pieces */
	fresh();
	child("long", "i=0; while [ $i -lt 5000 ]; do printf x; i=$((i+1)); "
	    "done; echo");
	CHECK(strcmp(run(), "(well)") == 0);
	(void) memset(big, 'x', 4096);
	big[4096] = '\n';
	big[4097] = '\0';
	CHECK(strncmp(logbuf, "# long\n", 7) == 0 &&
	    strncmp(logbuf + 7, big, 4097) == 0 &&
	    strlen(logbuf) == 7 + 4097 + 904 + 1);

	/* J9: stopped: the child and its group killed, reaped, no end */
	fresh();
	child("sleep", "sleep 30 & echo $!; wait");
	CHECK((kq = kqueue()) >= 0);
	sh_job_run(&job, kq);
	while (lines() < 2) {
		struct timespec ts = { 20, 0 };
		struct kevent ev;

		CHECK(kevent(kq, NULL, 0, &ev, 1, &ts) == 1);
		sh_job_event(ev.udata, kq, &ev);
	}
	CHECK(strcmp(sh_job_step(&job), "sleep") == 0);
	{
		pid_t g = logged_pid();

		sh_job_stop(&job, kq);
		CHECK(ended == 0 && gone(g));
	}
	(void) close(kq);

	/* J10: what a step leaves behind sent SIGTERM at its end */
	fresh();
	child("leaves", "sleep 30 & echo $!");
	CHECK(strcmp(run(), "(well)") == 0);
	CHECK(gone(logged_pid()));

	/* J11: the daemon's ignored signals are the child's own again */
	(void) signal(SIGTERM, SIG_IGN);
	fresh();
	child("term", "kill -TERM $$; exit 0");
	CHECK(strcmp(run(), "term: killed by signal 15") == 0);
	(void) signal(SIGTERM, SIG_DFL);

	/* J12: standard input is /dev/null: a reader ends */
	fresh();
	child("cat", "cat");
	CHECK(strcmp(run(), "(well)") == 0);

	/*
	 * J13: a forked call: logged as a child is, the daemon not held
	 * while it runs, what it sets its copy's; then the next step
	 */
	fresh();
	sh_job_fork(&job, "f", fork_writes, NULL);
	child("after", "echo after");
	CHECK((kq = kqueue()) >= 0);
	sh_job_run(&job, kq);
	CHECK(ended == 0 && strcmp(sh_job_step(&job), "f") == 0);
	wait_end(kq);
	(void) close(kq);
	CHECK(strcmp(why, "(well)") == 0 && forked == 0);
	CHECK(logged("# f\nforked 1\n# after\nafter\n"));

	/* J14: a forked call failing: its words the why, and logged */
	fresh();
	sh_job_fork(&job, "send", fork_fails, NULL);
	child("after", "echo after");
	CHECK(strcmp(run(), "send: zrun/foundations/f: no such filesystem") ==
	    0);
	CHECK(logged("# send\nzrun/foundations/f: no such filesystem\n") &&
	    !logged("after"));

	/* J15: the daemon's ignored SIGTERM the forked call's own again */
	(void) signal(SIGTERM, SIG_IGN);
	fresh();
	sh_job_fork(&job, "term", fork_term, NULL);
	CHECK(strcmp(run(), "term: killed by signal 15") == 0);
	(void) signal(SIGTERM, SIG_DFL);

	/* J16: stopped: the forked call and the child it made killed */
	fresh();
	sh_job_fork(&job, "hold", fork_leaves, NULL);
	CHECK((kq = kqueue()) >= 0);
	sh_job_run(&job, kq);
	while (lines() < 2) {
		struct timespec ts = { 20, 0 };
		struct kevent ev;

		CHECK(kevent(kq, NULL, 0, &ev, 1, &ts) == 1);
		sh_job_event(ev.udata, kq, &ev);
	}
	{
		pid_t f = job.j_pid, g = logged_pid();
		struct timespec ts = { 0, 200000000L };
		struct kevent ev;

		sh_job_stop(&job, kq);
		CHECK(ended == 0 && gone(f) && gone(g));
		/*
		 * J17: and nothing of the forked call left on the kqueue,
		 * whose exit would come to the job after, reused
		 */
		CHECK(kevent(kq, NULL, 0, &ev, 1, &ts) == 0);
	}
	(void) close(kq);

	/*
	 * J18: a child that closes its output and lives on a second: the
	 * output's end handed once, not at every kevent until the exit
	 */
	fresh();
	sh_job_fork(&job, "quiet", fork_quiet, NULL);
	CHECK((kq = kqueue()) >= 0);
	sh_job_run(&job, kq);
	{
		struct timespec ts = { 20, 0 };
		struct kevent ev;
		int n = 0;

		while (!ended) {
			CHECK(kevent(kq, NULL, 0, &ev, 1, &ts) == 1);
			sh_job_event(ev.udata, kq, &ev);
			n++;
		}
		CHECK(n < 10 && strcmp(why, "(well)") == 0 && logged("said\n"));
	}
	(void) close(kq);

	/*
	 * J19: a child on descriptors of its own, a terminal's stand-in:
	 * what it reads and writes on its output there, none of it the
	 * log's, and what it writes on its error the log's, none of it
	 * the terminal's (t-said); a forked call or a program failing
	 * there said by the last line it wrote (HO8)
	 */
	{
		int in[2], out[2], fds[2];
		char got[64];
		ssize_t n;

		CHECK(pipe(in) == 0 && pipe(out) == 0);
		fds[0] = in[0];
		fds[1] = out[1];
		fresh();
		child("talk", "echo hi; echo said >&2; read x; echo got $x");
		sh_job_term(&job, fds, NULL);
		CHECK(write(in[1], "yes\n", 4) == 4);
		CHECK(strcmp(run(), "(well)") == 0);
		CHECK(logged("# talk\nsaid\n") && !logged("hi"));
		fresh();
		sh_job_fork(&job, "quietly", fork_fails, NULL);
		sh_job_term(&job, fds, NULL);
		CHECK(strcmp(run(), "quietly: zrun/foundations/f: no such "
		    "filesystem") == 0);
		fresh();
		child("stops", "echo stopped >&2; echo where >&2; exit 1");
		sh_job_term(&job, fds, NULL);
		CHECK(strcmp(run(), "stops: where") == 0);
		CHECK(logged("# stops\nstopped\nwhere\n"));
		(void) close(out[1]);
		CHECK((n = read(out[0], got, sizeof (got) - 1)) > 0);
		got[n] = '\0';
		CHECK(strcmp(got, "hi\ngot yes\n") == 0);
		(void) close(in[0]);
		(void) close(in[1]);
		(void) close(out[0]);
	}
	/*
	 * J20: a child on a terminal given its type: TERM that type; given
	 * none, no TERM, the daemon's not handed on
	 */
	{
		int out[2], fds[2];
		char got[64];
		ssize_t n;

		CHECK(pipe(out) == 0 && setenv("TERM", "daemon", 1) == 0);
		fds[0] = out[0];
		fds[1] = out[1];
		fresh();
		child("typed", "printenv TERM || echo none");
		sh_job_term(&job, fds, "vt100");
		child("untyped", "printenv TERM || echo none");
		sh_job_term(&job, fds, NULL);
		CHECK(strcmp(run(), "(well)") == 0);
		(void) close(out[1]);
		CHECK((n = read(out[0], got, sizeof (got) - 1)) > 0);
		got[n] = '\0';
		CHECK(strcmp(got, "vt100\nnone\n") == 0);
		(void) close(out[0]);
		(void) unsetenv("TERM");
	}
	/*
	 * J19: a then: the child's exit 3 answered by a call whose steps run
	 * next, before the step after it; a then refusing ends the job with
	 * its words; another exit fails as ever
	 */
	fresh();
	child("three", "exit 3");
	sh_job_then(&job, 3, call_adds, NULL);
	child("after", "echo after");
	CHECK(strcmp(run(), "(well)") == 0);
	CHECK(logged("# three\n# added\nadded\n# after\nafter\n"));
	fresh();
	child("three", "exit 3");
	sh_job_then(&job, 3, call_fails, NULL);
	CHECK(strcmp(run(), "three: var/db: a link") == 0);
	fresh();
	child("four", "exit 4");
	sh_job_then(&job, 3, call_adds, NULL);
	CHECK(strcmp(run(), "four: exited 4") == 0 && !logged("added"));
	/* J19: sh_job_kill: the child under way ended as a signal ends it */
	fresh();
	child("sleep", "sleep 30");
	CHECK((kq = kqueue()) >= 0);
	sh_job_run(&job, kq);
	sh_job_kill(&job);
	wait_end(kq);
	(void) close(kq);
	CHECK(strcmp(why, "sleep: killed by signal 15") == 0);

	/* QZ7: an environment, the step's alone and not among its words */
	fresh();
	child("one", "echo \"$k and $other\"");
	sh_job_env(&job, "k", "a b");
	sh_job_env(&job, "other", "c");
	child("two", "echo \"none:$k$other\"");
	CHECK(strcmp(run(), "(well)") == 0 && strcmp(logbuf,
	    "# one\na b and c\n# two\nnone:\n") == 0);

	/* T1, T2, T3: one turn at a time, in the order asked */
	sh_builder_init(&b);
	sh_builder_ask(&b, turn, (void *)1);
	CHECK(norder == 1 && order[0] == 1);
	sh_builder_ask(&b, turn, (void *)2);
	sh_builder_ask(&b, turn, (void *)3);
	CHECK(norder == 1);
	sh_builder_give(&b);
	CHECK(norder == 2 && order[1] == 2);
	sh_builder_give(&b);
	CHECK(norder == 3 && order[2] == 3);
	sh_builder_give(&b);
	CHECK(b.b_busy == 0);
	sh_builder_ask(&b, turn, (void *)4);
	CHECK(norder == 4 && order[3] == 4);
	sh_builder_give(&b);

	(void) fclose(logf);
	free(logbuf);
	return (0);
}
