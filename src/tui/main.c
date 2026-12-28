/*
 * shtetl-tui (sprint 2): the TUI. Like the shtetl command it decides
 * nothing: it asks the daemon for its facts, as shtetl facts does,
 * every two seconds and right after each act, and draws them; an act
 * is the request the shtetl command sends, with the same words, from
 * the person's terminal, as the command sends it from one. An update,
 * an attended roll, is drawn step by step as the daemon tells them,
 * and a step on the person's terminal, the picker, has it alone until
 * the next record (t-handoff).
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

static int ascii;		/* the grid drawn in ASCII */
static int handed;		/* the terminal a step's, the picker's */

/*
 * V drawn, as the window is now: 0; -1 where it is below the floor,
 * said to ERR, and nothing drawn.
 */
static int
frame(struct tv *v, char *err, size_t len)
{
	struct tv_grid g;
	int w, h;

	tv_screen_size(&w, &h);
	if (tv_small(w, h, err, len) != 0)
		return (-1);
	tv_grid_init(&g, w, h, ascii);
	v->v_now = time(NULL);
	tv_draw(v, &g);
	tv_screen_show(&g);
	tv_grid_free(&g);
	return (0);
}

/*
 * A step of V's roll begun: one on the person's terminal has it alone,
 * nothing drawn until the next record, which takes it back; another is
 * said in the key bar.
 */
static void
stepped(void *arg, const char *step, int term)
{
	struct tv *v = arg;
	char err[256];

	if (term) {
		handed = 1;
		return;
	}
	if (handed)
		tv_screen_back();
	handed = 0;
	tv_step(v, step);
	(void) frame(v, err, sizeof (err));
}

/*
 * A question of the quiz of V's create, asked in its box: the answer,
 * allocated; or NULL, the box closed with none, or no room to draw it.
 */
static char *
quiz(void *arg, const char *q, const char *words, int nostore)
{
	struct tv *v = arg;
	char err[256], *a;

	(void) q;
	tv_quiz(v, words, nostore);
	while (v->v_box == TV_B_QUIZ) {
		if (frame(v, err, sizeof (err)) != 0)
			(void) tv_key(v, TV_K_ESC);
		else
			(void) tv_key(v, tv_screen_key(ASK_MS));
	}
	a = v->v_nreq > 0 ? sh_strdup(v->v_ans) : NULL;
	(void) memset(v->v_ans, 0, sizeof (v->v_ans));
	return (a);
}

/*
 * The request of ARGC words ARGV sent to the daemon from the person's
 * terminal, as the shtetl command sends it, V's roll drawn as it goes,
 * and its reply in *OUT and *ERR, the caller's to free: its exit
 * status. A signal that half-closed it is raised again, to end the TUI
 * as it would have, once the reply is in and the terminal taken back.
 */
static int
request(struct tv *v, int argc, char *const *argv, char **out, char **err)
{
	struct sh_person pe = { { 0, 1 }, stepped, v, 0, quiz };
	size_t olen = 0, elen = 0;
	FILE *o, *e;
	int rc;

	*out = NULL;
	*err = NULL;
	o = sh_memstream(out, &olen);
	e = sh_memstream(err, &elen);
	rc = sh_command(SH_SOCKET, argc, argv, &pe, o, e);
	(void) fclose(o);
	(void) fclose(e);
	if (handed)
		tv_screen_back();
	handed = 0;
	if (pe.pe_sig != 0)
		(void) raise(pe.pe_sig);
	return (rc);
}

/* The facts asked for, as shtetl facts asks, and taken into V, at AT. */
static void
ask(struct tv *v, struct timespec *at)
{
	char *argv[] = { "facts", NULL }, *out, *err;

	(void) request(v, 1, argv, &out, &err);
	tv_reply(v, out, err);
	free(out);
	free(err);
	(void) clock_gettime(CLOCK_MONOTONIC, at);
}

/* V's request sent, and its reply taken. */
static void
act(struct tv *v)
{
	char *argv[] = { v->v_req[0], v->v_req[1], v->v_req[2], v->v_req[3],
	    NULL };
	char *out, *err;
	int rc;

	rc = request(v, v->v_nreq, argv, &out, &err);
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
	struct tv v;
	int k;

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
		if (frame(&v, err, sizeof (err)) != 0)
			break;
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
	free(v.v_text);
	if (err[0] != '\0') {
		/* the window went below the floor: said as at the start */
		(void) fprintf(stderr, "shtetl-tui: %s\n", err);
		return (1);
	}
	return (0);
}
