/*
 * The notifier, src/core/notify.c: family NO of tests/MATRIX.md. The
 * program is a script of the test's, in the scratch zconfig or at an
 * absolute path, which writes the number of its arguments and what it
 * read to the file NOTIFY_HEARD names, says a line of its own, and
 * exits with NOTIFY_EXIT, 0 where it is not set.
 */

#include <sys/types.h>
#include <sys/event.h>
#include <sys/stat.h>

#include <time.h>
#include <unistd.h>

#include "check.h"
#include "core/job.h"
#include "core/notify.h"

#define	SCRIPT								\
	"#!/bin/sh\n"							\
	"{ echo \"args $#\"; cat; } >> \"$NOTIFY_HEARD\"\n"		\
	"echo said\n"							\
	"exit ${NOTIFY_EXIT:-0}\n"

static struct cap c;
static int kq;
static char config[1024], logdir[1024];

/* The scratch file NAME whole, until the next call; NULL if none. */
static const char *
slurp(const char *name)
{
	static char buf[4096];
	size_t n;
	FILE *f;

	if ((f = fopen(scratch_path(name), "r")) == NULL)
		return (NULL);
	n = fread(buf, 1, sizeof (buf) - 1, f);
	buf[n] = '\0';
	(void) fclose(f);
	return (buf);
}

static int
is(const char *a, const char *b)
{
	return (a != NULL && strcmp(a, b) == 0);
}

/* The script laid at the scratch path REL, executable. */
static void
prog(const char *rel)
{
	(void) unlink(scratch_path(rel));
	(void) scratch_write(rel, SCRIPT);
	CHECK(chmod(scratch_path(rel), 0755) == 0);
}

/* shtetl.conf TEXT, or none; what the last notice left taken away. */
static void
fresh(const char *text)
{
	(void) unlink(scratch_path("config/shtetl.conf"));
	if (text != NULL)
		(void) scratch_write("config/shtetl.conf", text);
	(void) unlink(scratch_path("heard"));
	(void) unlink(scratch_path("logs/notify.log"));
	cap_reset(&c);
}

/* One event of the kqueue handed on, within MS: 1, or 0 for none. */
static int
one(int ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
	struct kevent ev;

	if (kevent(kq, NULL, 0, &ev, 1, &ts) != 1)
		return (0);
	sh_job_event(ev.udata, kq, &ev);
	return (1);
}

/*
 * Until the file NAME holds TEXT, or the sink does where NAME is NULL,
 * the kqueue handed on: no more than 20 s; then every event left, the
 * notice's end among them, until none comes for half a second.
 */
static void
until(const char *name, const char *text)
{
	time_t end = time(NULL) + 20;
	const char *got;

	while (((got = name != NULL ? slurp(name) : cap_text(&c)) == NULL ||
	    strstr(got, text) == NULL) && time(NULL) < end)
		(void) one(50);
	CHECK((got = name != NULL ? slurp(name) : cap_text(&c)) != NULL &&
	    strstr(got, text) != NULL);
	while (one(500))
		;
}

static void
notice(void)
{
	sh_notify(kq, logdir, config, "house", "web", "replay: exited 1",
	    &c.c_err);
}

int
main(void)
{
	char text[2048];

	cap_open(&c);
	CHECK((kq = kqueue()) >= 0);
	(void) snprintf(config, sizeof (config), "%s", scratch_path("config"));
	(void) snprintf(logdir, sizeof (logdir), "%s", scratch_path("logs"));
	CHECK(mkdir(scratch_path("logs"), 0755) == 0);
	CHECK(setenv("NOTIFY_HEARD", scratch_path("heard"), 1) == 0);
	prog("config/bin/notify");

	/* NO2: no notify: nothing run, nothing said */
	fresh("roll { depth = 0; }\n");
	notice();
	CHECK(!one(300) && slurp("heard") == NULL &&
	    slurp("logs/notify.log") == NULL && is(cap_text(&c), ""));

	/*
	 * NO3: a program of zconfig: run once, with no arguments, the line
	 * on its standard input; what it says in notify.log after
	 * "# notify"; nothing said to the sink
	 */
	fresh("notify { program = \"bin/notify\"; }\n");
	notice();
	until("logs/notify.log", "said\n");
	CHECK(is(slurp("heard"),
	    "args 0\nhouse web stalled replay: exited 1\n"));
	CHECK(is(slurp("logs/notify.log"), "# notify\nsaid\n") &&
	    is(cap_text(&c), ""));
	/* and a foundation's, the log appended to */
	cap_reset(&c);
	(void) unlink(scratch_path("heard"));
	sh_notify(kq, logdir, config, "foundation", "g", "build: exited 2",
	    &c.c_err);
	until("heard", "\n");
	CHECK(is(slurp("heard"), "args 0\nfoundation g stalled build: "
	    "exited 2\n") && is(slurp("logs/notify.log"),
	    "# notify\nsaid\n# notify\nsaid\n") && is(cap_text(&c), ""));

	/* NO7: an absolute path */
	prog("abs/notify");
	(void) snprintf(text, sizeof (text), "notify { program = \"%s\"; }\n",
	    scratch_path("abs/notify"));
	fresh(text);
	notice();
	until("heard", "\n");
	CHECK(is(slurp("heard"),
	    "args 0\nhouse web stalled replay: exited 1\n"));

	/*
	 * NO8: the program exiting 3: said once; one that cannot be run:
	 * 127, its reason in notify.log
	 */
	fresh("notify { program = \"bin/notify\"; }\n");
	CHECK(setenv("NOTIFY_EXIT", "3", 1) == 0);
	notice();
	until(NULL, "notify: exited 3\n");
	CHECK(is(cap_text(&c), "notify: exited 3\n"));
	CHECK(unsetenv("NOTIFY_EXIT") == 0);
	fresh("notify { program = \"bin/none\"; }\n");
	notice();
	until(NULL, "notify: exited 127\n");
	CHECK(is(cap_text(&c), "notify: exited 127\n") &&
	    slurp("heard") == NULL);
	(void) snprintf(text, sizeof (text), "%s: ",
	    scratch_path("config/bin/none"));
	CHECK(strstr(slurp("logs/notify.log"), text) != NULL);

	/* NO9: shtetl.conf refused: its words after "notify: "; nothing run */
	fresh("notify { program = 1; }\n");
	notice();
	CHECK(!one(300) && strncmp(cap_text(&c), "notify: ", 8) == 0 &&
	    strstr(cap_text(&c), "notify.program") != NULL &&
	    slurp("heard") == NULL && slurp("logs/notify.log") == NULL);

	(void) close(kq);
	cap_close(&c);
	scratch_clean();
	return (0);
}
