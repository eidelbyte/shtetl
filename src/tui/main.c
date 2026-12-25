/*
 * shtetl-tui (sprint 2): the TUI. Like the shtetl command it decides
 * nothing: it asks the daemon for its facts, as shtetl facts does,
 * every two seconds and right after each act, and draws them; an act
 * is the request the shtetl command sends, with the same words.
 */

#include <sys/param.h>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "core/daemon.h"
#include "core/mem.h"
#include "tui/screen.h"
#include "tui/tui.h"

#define	ASK_MS	2000		/* between two asks of the facts */

/*
 * The request of ARGC words ARGV sent to the daemon, as the shtetl
 * command sends it, and its reply in *OUT and *ERR, the caller's to
 * free: its exit status.
 */
static int
request(int argc, char *const *argv, char **out, char **err)
{
	size_t olen = 0, elen = 0;
	FILE *o, *e;
	int rc;

	*out = NULL;
	*err = NULL;
	o = sh_memstream(out, &olen);
	e = sh_memstream(err, &elen);
	rc = sh_command(SH_SOCKET, argc, argv, NULL, o, e);
	(void) fclose(o);
	(void) fclose(e);
	return (rc);
}

/* The facts asked for, as shtetl facts asks, and taken into V, at AT. */
static void
ask(struct tv *v, struct timespec *at)
{
	char *argv[] = { "facts", NULL }, *out, *err;

	(void) request(1, argv, &out, &err);
	tv_reply(v, out, err);
	free(out);
	free(err);
	(void) clock_gettime(CLOCK_MONOTONIC, at);
}

/* V's request sent, and its reply taken. */
static void
act(struct tv *v)
{
	char *argv[] = { v->v_req[0], v->v_req[1], v->v_req[2], NULL };
	char *out, *err;
	int rc;

	rc = request(v->v_nreq, argv, &out, &err);
	tv_done(v, rc, out, err);
	free(out);
	free(err);
}

/* The milliseconds left until the next ask, from the last at AT. */
static int
left(const struct timespec *at)
{
	struct timespec now;
	long ms;

	(void) clock_gettime(CLOCK_MONOTONIC, &now);
	ms = ASK_MS - (now.tv_sec - at->tv_sec) * 1000 -
	    (now.tv_nsec - at->tv_nsec) / 1000000;
	return (ms > 0 ? (int)ms : 0);
}

int
main(void)
{
	char err[256] = "", host[MAXHOSTNAMELEN];
	struct timespec at;
	struct tv_grid g;
	struct tv v;
	int w, h, k, ascii;

	/* a daemon gone mid-request is a write that fails, said */
	(void) signal(SIGPIPE, SIG_IGN);
	if (tv_screen_start(&ascii, err, sizeof (err)) != 0) {
		(void) fprintf(stderr, "shtetl-tui: %s\n", err);
		return (1);
	}
	(void) memset(&v, 0, sizeof (v));
	(void) gethostname(host, sizeof (host));
	v.v_host = host;
	ask(&v, &at);
	for (;;) {
		tv_screen_size(&w, &h);
		if (tv_small(w, h, err, sizeof (err)) != 0)
			break;
		tv_grid_init(&g, w, h, ascii);
		v.v_now = time(NULL);
		tv_draw(&v, &g);
		tv_screen_show(&g);
		tv_grid_free(&g);
		/* the bar says what is sent before it goes */
		if (v.v_go) {
			act(&v);
			ask(&v, &at);
			continue;
		}
		if ((k = tv_screen_key(left(&at))) != TV_K_NONE &&
		    tv_key(&v, k))
			break;
		if (left(&at) == 0)
			ask(&v, &at);
	}
	tv_screen_end();
	tv_facts_free(&v.v_f);
	if (err[0] != '\0') {
		/* the window went below the floor: said as at the start */
		(void) fprintf(stderr, "shtetl-tui: %s\n", err);
		return (1);
	}
	return (0);
}
