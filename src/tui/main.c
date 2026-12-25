/*
 * shtetl-tui (sprint 2): the TUI. Like the shtetl command it decides
 * nothing: it asks the daemon for its facts, as shtetl facts does,
 * every two seconds, and draws them.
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

/* The facts asked for, as shtetl facts asks, and taken into V, at AT. */
static void
ask(struct tv *v, struct timespec *at)
{
	char *argv[] = { "facts", NULL }, *out = NULL, *err = NULL;
	size_t olen = 0, elen = 0;
	FILE *o, *e;

	o = sh_memstream(&out, &olen);
	e = sh_memstream(&err, &elen);
	(void) sh_command(SH_SOCKET, 1, argv, NULL, o, e);
	(void) fclose(o);
	(void) fclose(e);
	tv_reply(v, out, err);
	free(out);
	free(err);
	(void) clock_gettime(CLOCK_MONOTONIC, at);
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
	int w, h, k;

	/* a daemon gone mid-request is a write that fails, said */
	(void) signal(SIGPIPE, SIG_IGN);
	if (tv_screen_start(err, sizeof (err)) != 0) {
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
		tv_grid_init(&g, w, h);
		tv_draw(&v, &g);
		tv_screen_show(&g);
		tv_grid_free(&g);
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
