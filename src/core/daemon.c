/*
 * The daemon's lock, its socket and its loop.
 *
 * A connection is read until its request is whole, the act runs, and
 * its reply goes out as the person's command reads it: the loop never
 * waits on one person, so every reply is written only when kqueue says
 * the socket takes more, and a slow reader holds up nobody.
 */

#include <sys/types.h>
#include <sys/event.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/beam.h"
#include "core/builder.h"
#include "core/daemon.h"
#include "core/err.h"
#include "core/facts.h"
#include "core/foundation.h"
#include "core/host.h"
#include "core/house.h"
#include "core/job.h"
#include "core/mem.h"
#include "core/outer.h"
#include "core/prune.h"
#include "core/roll.h"
#include "core/root.h"
#include "core/show.h"
#include "core/site.h"
#include "core/spaces.h"
#include "core/src.h"
#include "core/syntax.h"
#include "core/wire.h"
#include "core/zfs.h"

struct daemon;

/*
 * One person's command, from its request to the last of its reply: the
 * descriptors that came with it and their terminal's type, and, where
 * an act holds its reply until it ends, an attended roll (m5-queue) or
 * a repository's (t-repo), its steps sent meanwhile (t-handoff), what
 * tells the act, with c_harg, that the person has gone.
 */
struct conn {
	enum sh_ev	c_ev;		/* SH_EV_CONN, first, for the udata */
	int		c_fd;
	struct sh_buf	c_in;
	struct sh_buf	c_out;
	int		c_fds[3];
	int		c_nfds;
	char		*c_term;	/* their TERM, or NULL */
	void		(*c_held)(void *);
	void		*c_harg;
	struct daemon	*c_d;
	struct conn	*c_next;
};

/*
 * shtetl repo's act under way (t-repo): its job and log, shtetl.conf
 * and the new one switched in over it at the end, the repository's
 * name, and whose reply waits on it. rp_new NULL: none under way.
 */
struct repo {
	struct sh_job	rp_job;
	FILE		*rp_log;
	char		*rp_new;
	char		*rp_conf;
	char		*rp_name;
	struct conn	*rp_conn;
};

/*
 * Outer space's act (m6-outer-space): no outer space; its act to ask,
 * once no house is busy; asked; over, the reboot asked.
 */
enum outer { OUT_NONE, OUT_READY, OUT_ASKED, OUT_OVER };

struct daemon {
	int			d_kq;
	struct sh_zfs		*d_zfs;
	struct sh_err		*d_err;		/* syslog's */
	enum outer		d_outer;
	struct sh_outer		d_rec;		/* outer space's record */
	struct sh_spaces	d_sp;
	const char		*d_crontab;	/* the schedules */
	char			*d_froot;	/* <lake>/foundations */
	char			*d_oroot;	/* <lake>/foundation-builds */
	struct sh_foundation	**d_found;
	size_t			d_nfound;
	struct sh_builder	d_builder;
	struct sh_rollenv	d_env;
	struct sh_beamenv	d_benv;
	struct sh_beam		*d_beam;	/* with the lake and the run */
	struct sh_house		**d_houses;
	size_t			d_nhouses;
	struct sh_houseenv	d_henv;
	struct conn		*d_conns;
	struct conn		*d_conn;	/* whose request is acted on */
	struct repo		d_repo;
};

static const char usage[] =
	"usage: shtetl daemon\n"
	"       shtetl activate SYSTEM\n"
	"       shtetl create HOUSE --on FOUNDATION\n"
	"       shtetl facts\n"
	"       shtetl freeze HOUSE\n"
	"       shtetl pkg HOUSE|FOUNDATION\n"
	"       shtetl repo NAME REMOTE\n"
	"       shtetl restore HOUSE VERSION [--stop-nested]\n"
	"       shtetl roll HOUSE|FOUNDATION\n"
	"       shtetl roll FOUNDATION --scheduled\n"
	"       shtetl save HOUSE\n"
	"       shtetl show [RECIPE]\n"
	"       shtetl status [NAME]\n";

/* The house NAME, or NULL. */
static struct sh_house *
house_named(struct daemon *d, const char *name)
{
	size_t i;

	for (i = 0; i < d->d_nhouses; i++) {
		if (strcmp(d->d_houses[i]->h_name, name) == 0)
			return (d->d_houses[i]);
	}
	return (NULL);
}

/* The foundation NAME, or NULL. */
static struct sh_foundation *
foundation_named(struct daemon *d, const char *name)
{
	size_t i;

	for (i = 0; i < d->d_nfound; i++) {
		if (strcmp(d->d_found[i]->f_name, name) == 0)
			return (d->d_found[i]);
	}
	return (NULL);
}

/* Where the space SP's root is mounted, into PATH: 0, or -1 said to E. */
static int
mounted(struct daemon *d, enum sh_space sp, char *path, size_t len,
    struct sh_err *e)
{
	const char *root = d->d_sp.ss_root[sp];
	int r;

	if (root == NULL) {
		sh_errf(e, "no %s space", sh_space_name(sp));
		return (-1);
	}
	if ((r = sh_zfs_mounted(d->d_zfs, root, path, len, e)) == 0)
		sh_errf(e, "%s: not mounted", root);
	return (r == 1 ? 0 : -1);
}

/*
 * shtetl status [NAME]: the spaces, each foundation, each house and its
 * queue, and the beam; with NAME, the foundation's or the house's lines
 * alone. A queue that cannot be read is said, and the rest shown: 1.
 */
static int
act_status(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	const char *name = argc == 2 ? argv[1] : NULL, *why;
	struct sh_house *h = NULL;
	char config[1024];
	size_t f, n = 0;
	int i, ok, r;

	if (argc > 2) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if (name != NULL && (why = sh_syn_name(name)) != NULL) {
		sh_errf(e, "%s: invalid name: %s", name, why);
		return (1);
	}
	for (i = 0; name == NULL && i < SH_SP_N; i++) {
		if (d->d_sp.ss_root[i] != NULL)
			(void) fprintf(out, "space %s %s\n",
			    sh_space_name((enum sh_space)i),
			    d->d_sp.ss_root[i]);
	}
	for (f = 0; f < d->d_nfound; f++) {
		if (name == NULL || strcmp(d->d_found[f]->f_name, name) == 0) {
			sh_foundation_status(d->d_found[f], out);
			n++;
		}
	}
	if (name != NULL)
		h = house_named(d, name);
	/* the queues read from zconfig, as the queue reads them (plan 7.2) */
	ok = (name == NULL ? d->d_nhouses == 0 : h == NULL) ||
	    mounted(d, SH_SP_CONFIG, config, sizeof (config), e) == 0;
	r = !ok;
	for (f = 0; f < d->d_nhouses; f++) {
		if (name != NULL && d->d_houses[f] != h)
			continue;
		sh_house_status(d->d_houses[f], out);
		if (ok && sh_house_queued(d->d_houses[f], config, out, e) != 0)
			r = 1;
		n++;
	}
	if (name == NULL && d->d_beam != NULL)
		sh_beam_status(d->d_beam, out);
	if (name != NULL && n == 0) {
		sh_errf(e, "%s: no such house or foundation", name);
		r = 1;
	}
	return (r);
}

/*
 * shtetl facts: what status says, and what shtetl-tui shows besides, as
 * one JSON document (sprint 2, t-facts, t-facts-houses); a fact that
 * cannot be read is said, and the rest written: 1.
 */
static int
act_facts(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	char config[1024];
	int ok;

	(void) argv;
	if (argc != 1) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	/* the queues and the layers read from zconfig, as status reads them */
	ok = d->d_nhouses == 0 ||
	    mounted(d, SH_SP_CONFIG, config, sizeof (config), e) == 0;
	return (sh_facts(d->d_zfs, &d->d_sp, d->d_found, d->d_nfound,
	    d->d_houses, d->d_nhouses, d->d_beam, ok && d->d_nhouses > 0 ?
	    config : NULL, d->d_crontab, d->d_outer != OUT_NONE, out, e) !=
	    0 || !ok);
}

static void watch(struct daemon *, struct conn *, int, int);
static void held_step(void *, const char *, int);
static void held_done(void *, int, const char *);

/* The person attending a roll gone (sh_house_hangup). */
static void
roll_gone(void *h)
{
	sh_house_hangup(h);
}

/*
 * H's roll asked, attended where the request brought a terminal, its
 * reply held from before the roll begins, which may end before it
 * returns, as a system's refused its save does.
 */
static int
house_roll(struct daemon *d, struct sh_house *h, const char *config,
    struct sh_err *e)
{
	struct conn *c = d->d_conn;
	struct sh_hattend *a = NULL;

	if (c->c_nfds == 3) {
		a = sh_calloc(1, sizeof (*a));
		(void) memcpy(a->ha_fds, c->c_fds, sizeof (a->ha_fds));
		a->ha_term = c->c_term;
		a->ha_step = held_step;
		a->ha_done = held_done;
		a->ha_arg = c;
		c->c_held = roll_gone;
		c->c_harg = h;
	}
	if (sh_house_roll(&d->d_houses, &d->d_nhouses, h, config, a, e) != 0) {
		free(a);
		c->c_held = NULL;
		return (1);
	}
	if (a == NULL)
		return (0);
	/* the descriptors and their type the roll's now */
	c->c_nfds = 0;
	c->c_term = NULL;
	return (-1);
}

/* A step of an attended roll begun: its record sent on at once. */
static void
held_step(void *arg, const char *step, int term)
{
	struct conn *c = arg;

	sh_wire_put(&c->c_out, term ? SH_WIRE_HAND : SH_WIRE_STEP, step,
	    strlen(step));
	watch(c->c_d, c, EVFILT_WRITE, EV_ADD);
}

/*
 * An attended roll over: its reply, held until now, framed and sent;
 * the connection read no more.
 */
static void
held_done(void *arg, int status, const char *text)
{
	struct conn *c = arg;
	struct sh_err e;
	char *ebuf = NULL, st = (char)status;
	size_t elen = 0;
	FILE *err;

	err = sh_memstream(&ebuf, &elen);
	sh_err_init(&e, err, "shtetl: ");
	if (text[0] != '\0')
		sh_errf(&e, "%s", text);
	(void) fclose(err);
	sh_wire_put(&c->c_out, SH_WIRE_OUT, "", 0);
	sh_wire_put(&c->c_out, SH_WIRE_ERR, ebuf, elen);
	sh_wire_put(&c->c_out, SH_WIRE_EXIT, &st, 1);
	free(ebuf);
	c->c_held = NULL;
	watch(c->c_d, c, EVFILT_READ, EV_DELETE);
	watch(c->c_d, c, EVFILT_WRITE, EV_ADD);
}

/*
 * shtetl roll HOUSE|FOUNDATION: the house's roll onto the next
 * version of its foundation the run holds, or the foundation's roll,
 * asked for, the reply at once; the roll is the daemon's, and status
 * shows it. Houses and foundations share one namespace (ruled
 * 2026-11-05). A house's, asked from a terminal, its descriptors with
 * the request, is attended, and its reply held until it ends: -1.
 * With --scheduled, the person's crontab's (ruled 2026-12-23), a
 * foundation's alone, and refused where it is stalled: only the
 * person's roll lifts a stall (plan 7.4).
 */
static int
act_roll(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct sh_foundation *f;
	struct sh_house *h;
	char config[1024], build[1024];
	const char *why;
	int sched = argc == 3;

	(void) out;
	if (argc < 2 || argc > 3 ||
	    (sched && strcmp(argv[2], "--scheduled") != 0)) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((why = sh_syn_name(argv[1])) != NULL) {
		sh_errf(e, "%s: invalid name: %s", argv[1], why);
		return (1);
	}
	if (d->d_froot == NULL) {
		sh_errf(e, "no lake space");
		return (1);
	}
	if (mounted(d, SH_SP_CONFIG, config, sizeof (config), e) != 0)
		return (1);
	if ((h = house_named(d, argv[1])) != NULL && sched) {
		sh_errf(e, "%s: no such foundation", argv[1]);
		return (1);
	}
	if (h != NULL)
		return (house_roll(d, h, config, e));
	if (mounted(d, SH_SP_BUILD, build, sizeof (build), e) != 0)
		return (1);
	f = sh_foundation_find(&d->d_found, &d->d_nfound, d->d_froot,
	    argv[1]);
	if (sched && f->f_state == SH_F_STALLED) {
		sh_errf(e, "%s: stalled", f->f_name);
		return (1);
	}
	return (sh_roll_ask(f, &d->d_env, config, build, 0, e) != 0);
}

/*
 * shtetl create HOUSE --on FOUNDATION: the house asked for, on the
 * foundation's newest version, the reply at once; the create is the
 * daemon's, and status shows it. The person picks the foundation, and
 * the container's requirements are checked against it, its ver for now
 * (ruled 2026-11-03; sprints/future-work.md).
 */
static int
act_create(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	const struct sh_foundation *f;
	char config[1024];
	const char *why;

	(void) out;
	if (argc != 4 || strcmp(argv[2], "--on") != 0) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((why = sh_syn_name(argv[1])) != NULL) {
		sh_errf(e, "%s: invalid name: %s", argv[1], why);
		return (1);
	}
	/* one namespace for houses and foundations (ruled 2026-11-05) */
	if (foundation_named(d, argv[1]) != NULL) {
		sh_errf(e, "%s: a foundation", argv[1]);
		return (1);
	}
	if (d->d_beam == NULL) {
		sh_errf(e, "no %s space", d->d_froot == NULL ? "lake" : "run");
		return (1);
	}
	if (mounted(d, SH_SP_CONFIG, config, sizeof (config), e) != 0)
		return (1);
	f = foundation_named(d, argv[3]);
	if (f == NULL || f->f_newest == NULL) {
		sh_errf(e, "%s: %s", argv[3], f == NULL ?
		    "no such foundation" : "no version");
		return (1);
	}
	return (sh_house_create(&d->d_houses, &d->d_nhouses, argv[1],
	    f->f_ds, f->f_newest, &d->d_henv, config, e) != 0);
}

/*
 * shtetl pkg HOUSE|FOUNDATION: the house's own packages upgraded,
 * or the foundation's pkg roll, whichever the name is (one namespace,
 * ruled 2026-11-05); the reply at once.
 */
static int
act_pkg(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct sh_foundation *f;
	struct sh_house *h;

	(void) out;
	if (argc != 2) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((h = house_named(d, argv[1])) != NULL)
		return (sh_house_pkg(h, e) != 0);
	if ((f = foundation_named(d, argv[1])) != NULL)
		return (sh_roll_ask(f, &d->d_env, NULL, NULL, 1, e) != 0);
	sh_errf(e, "%s: no such house or foundation", argv[1]);
	return (1);
}

/* shtetl freeze HOUSE: the house pinned where it is (plan 7.2) */
static int
act_freeze(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct sh_house *h;

	(void) out;
	if (argc != 2) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((h = house_named(d, argv[1])) == NULL) {
		sh_errf(e, "%s: no such house", argv[1]);
		return (1);
	}
	return (sh_house_freeze(h, e) != 0);
}

/*
 * shtetl restore HOUSE VERSION [--stop-nested]: a version of the
 * house the lake keeps, <lake>/containers/VERSION or, a system's,
 * <lake>/systems/VERSION, as status and beam.log name it, brought back
 * to the run and made active (m5-restore); with --stop-nested, the
 * jails it would strand a nested view of stopped around it (m5-nest,
 * Q-N2 (c1)); the reply at once, and status shows it. VERSION is one
 * dataset's name, of the characters ZFS takes: a child's would read
 * its parent's shtetl:house, inherited, as its own.
 */
static int
act_restore(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct sh_house *h;
	char top[1024];
	const char *why;

	(void) out;
	if (argc != 3 && (argc != 4 || strcmp(argv[3], "--stop-nested") !=
	    0)) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((why = strchr(argv[2], '/') != NULL ? "not one name" :
	    sh_syn_dataset(argv[2])) != NULL) {
		sh_errf(e, "%s: invalid name: %s", argv[2], why);
		return (1);
	}
	if ((h = house_named(d, argv[1])) == NULL) {
		sh_errf(e, "%s: no such house", argv[1]);
		return (1);
	}
	if (d->d_beam == NULL) {
		sh_errf(e, "no lake space");
		return (1);
	}
	(void) snprintf(top, sizeof (top), "%s/%ss/%s", d->d_benv.be_lake,
	    sh_kind_name(h->h_kind), argv[2]);
	return (sh_house_restore(&d->d_houses, &d->d_nhouses, h, top,
	    argc == 4, e) != 0);
}

/*
 * shtetl activate SYSTEM: the system booted (ruled 2026-12-23, Q-Y2),
 * from outer space, the reply at once; status shows its entry.
 */
static int
act_activate(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct sh_house *h;

	(void) out;
	if (argc != 2) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((h = house_named(d, argv[1])) == NULL) {
		sh_errf(e, "%s: no such house", argv[1]);
		return (1);
	}
	return (sh_house_activate(h, e) != 0);
}

/* shtetl save HOUSE: the house's active version saved */
static int
act_save(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct sh_house *h;

	(void) out;
	if (argc != 2) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if ((h = house_named(d, argv[1])) == NULL) {
		sh_errf(e, "%s: no such house", argv[1]);
		return (1);
	}
	return (sh_house_save(h, e) != 0);
}

/* shtetl show [RECIPE]: read from zconfig, where its root is mounted */
static int
act_show(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	char root[1024];

	if (argc > 2) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if (mounted(d, SH_SP_CONFIG, root, sizeof (root), e) != 0)
		return (1);
	return (sh_show(root, argc == 2 ? argv[1] : NULL, out, e->se_out));
}

/* The act over: the new shtetl.conf dropped where it was not switched. */
static void
repo_over(struct repo *rp, int failed)
{
	if (failed)
		(void) unlink(rp->rp_new);
	(void) fclose(rp->rp_log);
	free(rp->rp_new);
	free(rp->rp_conf);
	free(rp->rp_name);
	rp->rp_new = NULL;
}

/* The switch, the act's last step: the new shtetl.conf over the old. */
static int
repo_switch(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct repo *rp = arg;

	(void) j;
	if (rename(rp->rp_new, rp->rp_conf) == 0)
		return (0);
	sh_errf(e, "%s", strerror(errno));
	return (-1);
}

static void
repo_end(struct sh_job *j, const char *why, void *arg)
{
	struct repo *rp = arg;
	struct conn *c = rp->rp_conn;

	(void) j;
	repo_over(rp, why != NULL);
	held_done(c, why != NULL, why != NULL ? why : "");
}

/* The person gone: the clone stopped, and so the act. */
static void
repo_gone(void *arg)
{
	struct repo *rp = arg;

	sh_job_kill(&rp->rp_job);
}

/*
 * shtetl repo NAME REMOTE (t-repo; Q-T5, Q-T7): the recipe repository
 * NAME, its remote REMOTE, cloned into its directory of zconfig, then
 * named under remotes.recipes of shtetl.conf, written whole as a new
 * file and switched in over it; the reply held until then, the steps
 * sent meanwhile. One at a time; the person going stops it. A failure
 * leaves shtetl.conf as it was, and git takes back its clone.
 */
static int
act_repo(struct daemon *d, int argc, char **argv, FILE *out,
    struct sh_err *e)
{
	struct repo *rp = &d->d_repo;
	struct conn *c = d->d_conn;
	char config[1024], path[1024];

	(void) out;
	if (argc != 3) {
		(void) fputs(usage, e->se_out);
		return (2);
	}
	if (rp->rp_new != NULL) {
		sh_errf(e, "%s: adding", rp->rp_name);
		return (1);
	}
	if (mounted(d, SH_SP_CONFIG, config, sizeof (config), e) != 0)
		return (1);
	(void) snprintf(path, sizeof (path), "%s/repos.log",
	    d->d_env.re_logdir);
	if ((rp->rp_log = fopen(path, "a")) == NULL) {
		sh_errf(e, "%s: %s", path, strerror(errno));
		return (1);
	}
	if (sh_site_add(config, argv[1], argv[2], "shtetl.conf.new",
	    e) != 0) {
		(void) fclose(rp->rp_log);
		return (1);
	}
	(void) setvbuf(rp->rp_log, NULL, _IOLBF, 0);
	rp->rp_new = sh_root_path(config, "shtetl.conf.new");
	rp->rp_conf = sh_root_path(config, sh_site_conf);
	rp->rp_name = sh_strdup(argv[1]);
	rp->rp_conn = c;
	sh_job_init(&rp->rp_job, rp->rp_log, repo_end, rp);
	/* its steps told where it is attended, as a roll's */
	rp->rp_job.j_begun = c->c_nfds == 3 ? held_step : NULL;
	rp->rp_job.j_barg = c;
	sh_src_clone(&rp->rp_job, config, argv[1], argv[2]);
	sh_job_call(&rp->rp_job, sh_site_conf, repo_switch, rp);
	/* held from before it begins, as a roll's */
	c->c_held = repo_gone;
	c->c_harg = rp;
	sh_job_run(&rp->rp_job, d->d_kq);
	return (-1);
}

static const struct {
	const char	*a_verb;
	int		(*a_fn)(struct daemon *, int, char **, FILE *,
			    struct sh_err *);
} acts[] = {
	{ "activate", act_activate },
	{ "create", act_create },
	{ "facts", act_facts },
	{ "freeze", act_freeze },
	{ "pkg", act_pkg },
	{ "repo", act_repo },
	{ "restore", act_restore },
	{ "roll", act_roll },
	{ "save", act_save },
	{ "show", act_show },
	{ "status", act_status }
};

/*
 * The act the request ARGS names, LEN bytes of arguments each ended by
 * a NUL, run; what it wrote and its exit status framed into C's reply.
 */
static void
act(struct daemon *d, struct conn *c, const char *args, size_t len)
{
	struct sh_err e;
	char **argv, *a, *obuf = NULL, *ebuf = NULL;
	size_t olen = 0, elen = 0, i;
	FILE *out, *err;
	int argc = 0, st = 0;
	char status;

	/* ended by a NUL each, and the last by one of our own */
	a = sh_calloc(1, len + 1);
	(void) memcpy(a, args, len);
	argv = sh_calloc(len + 1, sizeof (char *));
	for (i = 0; i < len; i += strlen(a + i) + 1)
		argv[argc++] = a + i;
	out = sh_memstream(&obuf, &olen);
	err = sh_memstream(&ebuf, &elen);
	sh_err_init(&e, err, "shtetl: ");
	for (i = 0; argc > 0 && i < sizeof (acts) / sizeof (acts[0]) &&
	    strcmp(acts[i].a_verb, argv[0]) != 0; i++)
		;
	if (argc == 0) {
		(void) fputs(usage, err);
		status = 2;
	} else if (i == sizeof (acts) / sizeof (acts[0])) {
		sh_errf(&e, "%s: unknown command", argv[0]);
		(void) fputs(usage, err);
		status = 2;
	} else {
		d->d_conn = c;
		st = acts[i].a_fn(d, argc, argv, out, &e);
		d->d_conn = NULL;
		status = (char)st;
	}
	(void) fclose(out);
	(void) fclose(err);
	/* -1: an attended roll's, framed at its end (held_done) */
	if (st < 0) {
		free(obuf);
		free(ebuf);
		free(argv);
		free(a);
		return;
	}
	sh_wire_put(&c->c_out, SH_WIRE_OUT, obuf, olen);
	sh_wire_put(&c->c_out, SH_WIRE_ERR, ebuf, elen);
	sh_wire_put(&c->c_out, SH_WIRE_EXIT, &status, 1);
	free(obuf);
	free(ebuf);
	free(argv);
	free(a);
}

/* Whether a house's act is under way: not active, nor left out. */
static int
houses_busy(const struct daemon *d)
{
	size_t i;

	for (i = 0; i < d->d_nhouses; i++) {
		if (d->d_houses[i]->h_state != SH_H_ACTIVE &&
		    d->d_houses[i]->h_state != SH_H_FAILED)
			return (1);
	}
	return (0);
}

/*
 * The record's act asked of its house as the person's command asks it,
 * unattended (OS7): roll S; restore S V, of the lake's; for activate,
 * a save of the house the host ran, whose active version was copied,
 * at rest here (Q-O3), where one is. A refusal is said, "outer space:
 * why".
 */
static void
outer_ask(struct daemon *d)
{
	const struct sh_outer *o = &d->d_rec;
	struct sh_house *h = house_named(d, o->so_house);
	char pfx[64], path[1024];
	struct sh_err q;
	size_t i;

	(void) snprintf(pfx, sizeof (pfx), "%souter space: ",
	    d->d_err->se_prefix);
	sh_err_init(&q, d->d_err->se_out, pfx);
	if (strcmp(o->so_act, "activate") == 0) {
		for (i = 0; i < d->d_nhouses; i++) {
			h = d->d_houses[i];
			if (h->h_active != NULL &&
			    strcmp(h->h_active, o->so_from) == 0)
				(void) sh_house_save(h, &q);
		}
	} else if (h == NULL) {
		sh_errf(&q, "%s: no such house", o->so_house);
	} else if (strcmp(o->so_act, "roll") == 0) {
		if (mounted(d, SH_SP_CONFIG, path, sizeof (path), &q) == 0)
			(void) sh_house_roll(&d->d_houses, &d->d_nhouses, h,
			    path, NULL, &q);
	} else if (d->d_beam == NULL) {
		sh_errf(&q, "no lake space");
	} else {
		(void) snprintf(path, sizeof (path), "%s/%ss/%s",
		    d->d_benv.be_lake, sh_kind_name(h->h_kind), o->so_version);
		(void) sh_house_restore(&d->d_houses, &d->d_nhouses, h, path,
		    0, &q);
	}
}

/*
 * Outer space's next step, once no house is busy: its act asked; when
 * that is over, done, stalled or refused, bootfs set to the record's
 * system's active version, where it has one, and init asked to reboot
 * (OS8). A refusal is said; the reboot is asked all the same, the
 * machine then up on the version it booted.
 */
static void
outer_next(struct daemon *d)
{
	struct sh_house *h;
	char pfx[64];
	struct sh_err q;

	if (houses_busy(d))
		return;
	if (d->d_outer == OUT_READY) {
		d->d_outer = OUT_ASKED;
		outer_ask(d);
		if (houses_busy(d))
			return;
	}
	if (d->d_outer != OUT_ASKED)
		return;
	d->d_outer = OUT_OVER;
	(void) snprintf(pfx, sizeof (pfx), "%souter space: ",
	    d->d_err->se_prefix);
	sh_err_init(&q, d->d_err->se_out, pfx);
	if ((h = house_named(d, d->d_rec.so_house)) != NULL &&
	    h->h_active != NULL)
		(void) sh_zpool_bootfs(d->d_zfs, h->h_active, &q);
	(void) sh_host_reboot(&q);
}

/*
 * outer.wait, shtetl.conf's where zconfig is mounted and the file is
 * read, else the built-in one, said why (Q-O1).
 */
static int64_t
outer_wait(struct daemon *d)
{
	struct sh_site s;
	char path[1024];
	int64_t w;

	if (mounted(d, SH_SP_CONFIG, path, sizeof (path), d->d_err) != 0 ||
	    sh_site_load(path, &s, d->d_err) != 0)
		s.ss_merged = sh_site_builtins(d->d_err);
	w = sh_site_wait(&s);
	sh_site_free(&s);
	return (w);
}

/*
 * A convergence of the beam over: what neither space needs pruned, by
 * the keeps shtetl.conf gives now (plan 8.2), each version pruned in
 * beam.log; then every house asked to take the next version waiting
 * (plan 7.2: after a roll, the prune, then the next), or in outer
 * space, its next step alone.
 */
static int
pruned(void *arg, struct sh_err *e)
{
	struct daemon *d = arg;
	struct sh_site s;
	char path[1024];
	size_t i;
	int r;

	if (mounted(d, SH_SP_CONFIG, path, sizeof (path), e) != 0 ||
	    sh_site_load(path, &s, e) != 0)
		return (-1);
	r = sh_prune(d->d_zfs, d->d_benv.be_lake, d->d_benv.be_run,
	    sh_site_keep(&s, "run"), sh_site_keep(&s, "lake"),
	    d->d_benv.be_log, e);
	sh_site_free(&s);
	if (d->d_outer != OUT_NONE) {
		outer_next(d);
		return (r);
	}
	for (i = 0; i < d->d_nhouses; i++)
		sh_house_next(&d->d_houses, &d->d_nhouses, d->d_houses[i],
		    path);
	return (r);
}

/*
 * A convergence of the beam begun: the houses' lines (plan 8.2), each
 * version and snapshot pruned in beam.log.
 */
static int
lined(void *arg, struct sh_err *e)
{
	struct daemon *d = arg;

	return (sh_prune_line(d->d_zfs, d->d_benv.be_lake, d->d_benv.be_run,
	    d->d_benv.be_log, e));
}

/*
 * A house's act over: every house asked to take the next version
 * waiting, that one and any that waited its turn on its copy, where
 * zconfig is mounted; where it is not, the convergence's prune says so.
 * In outer space no house takes one, or a container's roll could hold
 * the copy the system's needs: outer space's next step alone.
 */
static void
house_idle(void *arg)
{
	struct daemon *d = arg;
	char path[1024], *buf = NULL;
	struct sh_err q;
	size_t len = 0, i;
	FILE *f;
	int r;

	if (d->d_outer != OUT_NONE) {
		outer_next(d);
		return;
	}
	f = sh_memstream(&buf, &len);
	sh_err_init(&q, f, "");
	r = mounted(d, SH_SP_CONFIG, path, sizeof (path), &q);
	(void) fclose(f);
	free(buf);
	for (i = 0; r == 0 && i < d->d_nhouses; i++)
		sh_house_next(&d->d_houses, &d->d_nhouses, d->d_houses[i],
		    path);
}

/* A house's pull: the beam's (m5-create). */
static void
pull(void *arg, const char *snap,
    void (*done)(void *, const char *, const char *), void *darg)
{
	struct daemon *d = arg;

	sh_beam_pull(d->d_beam, snap, done, darg);
}

/* A house's restore: the beam's (m5-restore). */
static void
restore(void *arg, const char *top, const char *house,
    void (*done)(void *, const char *, const char *), void *darg)
{
	struct daemon *d = arg;

	sh_beam_restore(d->d_beam, top, house, done, darg);
}

/* A foundation's version made: the beam carries it to the run. */
static void
made(void *arg)
{
	struct daemon *d = arg;

	if (d->d_beam != NULL)
		sh_beam_converge(d->d_beam);
}

/* C's descriptor watched for FILTER, with C told when it fires. */
static void
watch(struct daemon *d, struct conn *c, int filter, int flags)
{
	struct kevent ev;

	EV_SET(&ev, c->c_fd, filter, flags, 0, 0, c);
	(void) kevent(d->d_kq, &ev, 1, NULL, 0, NULL);
}

/* The descriptors that came with C's request let go. */
static void
let_go(struct conn *c)
{
	while (c->c_nfds > 0)
		(void) close(c->c_fds[--c->c_nfds]);
}

static void
hang_up(struct daemon *d, struct conn *c)
{
	struct conn **p;

	for (p = &d->d_conns; *p != c; p = &(*p)->c_next)
		;
	*p = c->c_next;
	let_go(c);
	(void) close(c->c_fd);
	free(c->c_term);
	free(c->c_in.b_data);
	free(c->c_out.b_data);
	free(c);
}

static void
accepted(struct daemon *d, int sk)
{
	struct conn *c;
	int fd;

	if ((fd = accept(sk, NULL, NULL)) < 0)
		return;
	(void) fcntl(fd, F_SETFD, FD_CLOEXEC);
	(void) fcntl(fd, F_SETFL, O_NONBLOCK);
	c = sh_calloc(1, sizeof (*c));
	c->c_ev = SH_EV_CONN;
	c->c_fd = fd;
	c->c_d = d;
	c->c_next = d->d_conns;
	d->d_conns = c;
	watch(d, c, EVFILT_READ, EV_ADD);
}

/*
 * Descriptors that came with C's bytes, SCM_RIGHTS in M: three, a
 * terminal's, kept with C; any others closed.
 */
static void
taken(struct conn *c, struct msghdr *m)
{
	struct cmsghdr *cm;
	int fds[8];
	size_t i, n;

	for (cm = CMSG_FIRSTHDR(m); cm != NULL; cm = CMSG_NXTHDR(m, cm)) {
		if (cm->cmsg_level != SOL_SOCKET ||
		    cm->cmsg_type != SCM_RIGHTS)
			continue;
		n = (cm->cmsg_len - CMSG_LEN(0)) / sizeof (int);
		(void) memcpy(fds, CMSG_DATA(cm), n * sizeof (int));
		for (i = 0; i < n; i++) {
			(void) fcntl(fds[i], F_SETFD, FD_CLOEXEC);
			if (n == 3 && c->c_nfds < 3)
				c->c_fds[c->c_nfds++] = fds[i];
			else
				(void) close(fds[i]);
		}
	}
}

/*
 * More of C's request: its terminal's type, once, and its arguments.
 * Whole, it is answered, and C is read no more; a person's command
 * sends nothing else, so anything else hangs up. A reply held, an
 * attended roll's, C is read on for the command's half-close or its
 * going, which is the roll's hang-up (Q15, Q16).
 */
static void
readable(struct daemon *d, struct conn *c)
{
	char buf[4096], cbuf[CMSG_SPACE(8 * sizeof (int))];
	struct msghdr m;
	struct iovec iov;
	const char *p;
	size_t len;
	ssize_t n;
	int kind;

	(void) memset(&m, 0, sizeof (m));
	iov.iov_base = buf;
	iov.iov_len = sizeof (buf);
	m.msg_iov = &iov;
	m.msg_iovlen = 1;
	m.msg_control = cbuf;
	m.msg_controllen = sizeof (cbuf);
	if ((n = recvmsg(c->c_fd, &m, 0)) < 0 && errno == EAGAIN)
		return;
	taken(c, &m);
	if (c->c_held != NULL) {
		if (n <= 0) {
			c->c_held(c->c_harg);
			watch(d, c, EVFILT_READ, EV_DELETE);
		}
		return;
	}
	if (n <= 0) {
		hang_up(d, c);
		return;
	}
	sh_buf_add(&c->c_in, buf, (size_t)n);
	for (;;) {
		if (!sh_wire_get(&c->c_in, &kind, &p, &len))
			return;
		if (kind == SH_WIRE_ARGS)
			break;
		if (kind != SH_WIRE_TERM || c->c_term != NULL) {
			hang_up(d, c);
			return;
		}
		c->c_term = sh_calloc(1, len + 1);
		(void) memcpy(c->c_term, p, len);
	}
	act(d, c, p, len);
	if (c->c_held != NULL)
		return;
	watch(d, c, EVFILT_READ, EV_DELETE);
	watch(d, c, EVFILT_WRITE, EV_ADD);
}

/*
 * As much of C's reply as the socket takes; all of it, and C is done.
 * A held reply's steps, written or refused, are let go, and C waits on
 * the roll's end (held_done).
 */
static void
writable(struct daemon *d, struct conn *c)
{
	ssize_t n;

	n = write(c->c_fd, c->c_out.b_data + c->c_out.b_off,
	    c->c_out.b_len - c->c_out.b_off);
	if (n < 0 && errno == EAGAIN)
		return;
	if (n > 0)
		c->c_out.b_off += (size_t)n;
	if (n >= 0 && c->c_out.b_off < c->c_out.b_len)
		return;
	if (c->c_held == NULL) {
		hang_up(d, c);
		return;
	}
	c->c_out.b_len = c->c_out.b_off = 0;
	watch(d, c, EVFILT_WRITE, EV_DELETE);
}

int
sh_daemon_listen(const char *lock, const char *sock, int *lk, int *sk,
    struct sh_err *e)
{
	struct sockaddr_un sun;
	struct flock fl;
	char pid[32];
	mode_t um;
	int r, rc = -1;

	*sk = -1;
	if ((*lk = open(lock, O_RDWR | O_CREAT, 0644)) < 0) {
		sh_errf(e, "%s: %s", lock, strerror(errno));
		return (-1);
	}
	(void) fcntl(*lk, F_SETFD, FD_CLOEXEC);
	/* a record lock is the process's own: no child it forks holds it */
	(void) memset(&fl, 0, sizeof (fl));
	fl.l_type = F_WRLCK;
	fl.l_whence = SEEK_SET;
	if (fcntl(*lk, F_SETLK, &fl) != 0) {
		if (errno == EAGAIN) {
			sh_errf(e, "already running");
			rc = 1;
		} else {
			sh_errf(e, "%s: %s", lock, strerror(errno));
		}
		goto fail;
	}
	(void) snprintf(pid, sizeof (pid), "%ld\n", (long)getpid());
	(void) ftruncate(*lk, 0);
	(void) pwrite(*lk, pid, strlen(pid), 0);
	(void) memset(&sun, 0, sizeof (sun));
	sun.sun_family = AF_UNIX;
	if (strlcpy(sun.sun_path, sock, sizeof (sun.sun_path)) >=
	    sizeof (sun.sun_path)) {
		sh_errf(e, "%s: path too long", sock);
		goto fail;
	}
	if (unlink(sock) != 0 && errno != ENOENT) {
		sh_errf(e, "%s: %s", sock, strerror(errno));
		goto fail;
	}
	if ((*sk = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
		sh_errf(e, "%s: %s", sock, strerror(errno));
		goto fail;
	}
	/* a socket's mode is 0777 less the umask; connect needs only w */
	um = umask(0177);
	r = bind(*sk, (struct sockaddr *)&sun, sizeof (sun));
	(void) umask(um);
	if (r != 0 || listen(*sk, 16) != 0) {
		sh_errf(e, "%s: %s", sock, strerror(errno));
		goto fail;
	}
	(void) fcntl(*sk, F_SETFD, FD_CLOEXEC);
	(void) fcntl(*sk, F_SETFL, O_NONBLOCK);
	return (0);
fail:
	if (*sk >= 0)
		(void) close(*sk);
	(void) close(*lk);
	*sk = *lk = -1;
	return (rc);
}

/*
 * refused in outer space: the machine a person's to look into, for
 * WAIT seconds, then up on the version it booted (Q-O1); a stop
 * meanwhile ends the daemon, and the machine stays
 */
static void
outer_sleep(int64_t wait, struct sh_err *e)
{
	if (wait < 0)
		return;
	(void) signal(SIGTERM, SIG_DFL);
	(void) signal(SIGINT, SIG_DFL);
	(void) sleep((unsigned)wait);
	(void) sh_host_reboot(e);
}

void
sh_daemon_refused(struct sh_zfs *z, struct sh_err *e)
{
	struct daemon d;

	(void) memset(&d, 0, sizeof (d));
	d.d_zfs = z;
	d.d_err = e;
	if (sh_outer_find(z, &d.d_rec, e) == 0) {
		(void) sh_spaces_find(z, &d.d_sp, e);
		outer_sleep(outer_wait(&d), e);
	}
	sh_spaces_free(&d.d_sp);
	sh_outer_free(&d.d_rec);
}

int
sh_daemon_run(int sk, const char *sock, struct sh_zfs *z,
    const char *logdir, const char *jaildir, const char *crontab,
    struct sh_err *e)
{
	struct daemon d;
	struct kevent ev[3];
	char path[1024];
	int64_t wait = -1;
	size_t f, n;
	int done = 0, r = -1;
	void *u;

	(void) memset(&d, 0, sizeof (d));
	d.d_zfs = z;
	d.d_err = e;
	d.d_kq = -1;
	d.d_crontab = crontab;
	sh_builder_init(&d.d_builder);
	/* the record at / is outer space's (m6-outer-space) */
	if ((r = sh_outer_find(z, &d.d_rec, e)) < 0)
		goto out;
	d.d_outer = r == 0 ? OUT_READY : OUT_NONE;
	r = -1;
	if (sh_spaces_find(z, &d.d_sp, e) != 0 ||
	    sh_spaces_skeleton(z, &d.d_sp, e) != 0)
		goto out;
	if (d.d_sp.ss_root[SH_SP_LAKE] != NULL) {
		n = strlen(d.d_sp.ss_root[SH_SP_LAKE]) +
		    sizeof ("/foundation-builds");
		d.d_froot = sh_calloc(1, n);
		d.d_oroot = sh_calloc(1, n);
		(void) snprintf(d.d_froot, n, "%s/foundations",
		    d.d_sp.ss_root[SH_SP_LAKE]);
		(void) snprintf(d.d_oroot, n, "%s/foundation-builds",
		    d.d_sp.ss_root[SH_SP_LAKE]);
		if (sh_foundations_start(z, d.d_froot, &d.d_found,
		    &d.d_nfound, e) != 0)
			goto out;
	}
	if (mkdir(logdir, 0755) != 0 && errno != EEXIST) {
		sh_errf(e, "%s: %s", logdir, strerror(errno));
		goto out;
	}
	(void) snprintf(path, sizeof (path), "%s/beam.log", logdir);
	if (d.d_sp.ss_root[SH_SP_LAKE] != NULL &&
	    d.d_sp.ss_root[SH_SP_RUN] != NULL &&
	    (d.d_benv.be_log = fopen(path, "a")) == NULL) {
		sh_errf(e, "%s: %s", path, strerror(errno));
		goto out;
	}
	if ((d.d_kq = kqueue()) < 0) {
		sh_errf(e, "kqueue: %s", strerror(errno));
		goto out;
	}
	d.d_env.re_z = z;
	d.d_env.re_builder = &d.d_builder;
	d.d_env.re_obj = d.d_oroot;
	d.d_env.re_resolv = "/etc/resolv.conf";
	d.d_env.re_kq = d.d_kq;
	d.d_env.re_logdir = logdir;
	d.d_env.re_err = e;
	d.d_env.re_flags = SF_IMMUTABLE;
	d.d_env.re_made = made;
	d.d_env.re_marg = &d;
	if (d.d_sp.ss_root[SH_SP_RUN] != NULL) {
		d.d_henv.he_z = z;
		d.d_henv.he_kq = d.d_kq;
		d.d_henv.he_lake = d.d_sp.ss_root[SH_SP_LAKE];
		d.d_henv.he_run = d.d_sp.ss_root[SH_SP_RUN];
		d.d_henv.he_resolv = "/etc/resolv.conf";
		d.d_henv.he_logdir = logdir;
		d.d_henv.he_jails = jaildir;
		d.d_henv.he_err = e;
		d.d_henv.he_flags = SF_IMMUTABLE;
		d.d_henv.he_outer = d.d_outer != OUT_NONE;
		d.d_henv.he_pull = pull;
		d.d_henv.he_restore = restore;
		d.d_henv.he_beam = made;
		d.d_henv.he_idle = house_idle;
		d.d_henv.he_parg = &d;
		if (sh_houses_start(&d.d_henv, &d.d_houses, &d.d_nhouses,
		    e) != 0)
			goto out;
	}
	/* a signal kqueue watches is recorded even while it is ignored */
	(void) signal(SIGTERM, SIG_IGN);
	(void) signal(SIGINT, SIG_IGN);
	(void) signal(SIGPIPE, SIG_IGN);
	EV_SET(&ev[0], SIGTERM, EVFILT_SIGNAL, EV_ADD, 0, 0, NULL);
	EV_SET(&ev[1], SIGINT, EVFILT_SIGNAL, EV_ADD, 0, 0, NULL);
	EV_SET(&ev[2], sk, EVFILT_READ, EV_ADD, 0, 0, NULL);
	if (kevent(d.d_kq, ev, 3, NULL, 0, NULL) != 0) {
		sh_errf(e, "kevent: %s", strerror(errno));
		goto out;
	}
	r = 0;
	if (d.d_benv.be_log != NULL) {
		/* a line at a time, as a roll's */
		(void) setvbuf(d.d_benv.be_log, NULL, _IOLBF, 0);
		d.d_benv.be_z = z;
		d.d_benv.be_err = e;
		d.d_benv.be_kq = d.d_kq;
		d.d_benv.be_lake = d.d_sp.ss_root[SH_SP_LAKE];
		d.d_benv.be_run = d.d_sp.ss_root[SH_SP_RUN];
		d.d_benv.be_period = SH_BEAM_PERIOD;
		d.d_benv.be_retry = SH_BEAM_RETRY;
		d.d_benv.be_done = pruned;
		d.d_benv.be_line = lined;
		d.d_benv.be_darg = &d;
		d.d_beam = sh_beam_start(&d.d_benv);
	}
	if (d.d_outer != OUT_NONE)
		outer_next(&d);
	/*
	 * One event at a time: an event that ends a job or a connection
	 * frees it, and no other already taken can name it then.
	 */
	while (!done) {
		if (kevent(d.d_kq, NULL, 0, ev, 1, NULL) != 1) {
			if (errno == EINTR)
				continue;
			sh_errf(e, "kevent: %s", strerror(errno));
			r = -1;
			break;
		}
		u = ev[0].udata;
		if (ev[0].filter == EVFILT_SIGNAL)
			done = 1;
		else if (u == NULL)
			accepted(&d, sk);
		else if (*(enum sh_ev *)u == SH_EV_JOB)
			sh_job_event(u, d.d_kq, &ev[0]);
		else if (*(enum sh_ev *)u == SH_EV_BEAM)
			sh_beam_timer(u);
		else if (ev[0].filter == EVFILT_READ)
			readable(&d, u);
		else
			writable(&d, u);
	}
out:
	if (r != 0 && d.d_outer != OUT_NONE)
		wait = outer_wait(&d);
	while (d.d_conns != NULL)
		hang_up(&d, d.d_conns);
	/* a stopped repository's: git takes back its clone */
	if (d.d_repo.rp_new != NULL) {
		sh_job_stop(&d.d_repo.rp_job, d.d_kq);
		repo_over(&d.d_repo, 1);
	}
	/* what a stopped roll leaves, the next start puts back */
	for (f = 0; f < d.d_nfound; f++)
		sh_roll_stop(d.d_found[f]);
	/*
	 * and a stopped create: its version, not complete, destroyed; a
	 * stopped start's jail made or left by -cm; no jail stopped (Q-J1)
	 */
	sh_houses_free(d.d_houses, d.d_nhouses);
	if (d.d_beam != NULL)
		sh_beam_stop(d.d_beam);
	if (d.d_benv.be_log != NULL)
		(void) fclose(d.d_benv.be_log);
	if (d.d_kq >= 0)
		(void) close(d.d_kq);
	(void) unlink(sock);
	sh_foundations_free(d.d_found, d.d_nfound);
	free(d.d_froot);
	free(d.d_oroot);
	sh_spaces_free(&d.d_sp);
	sh_outer_free(&d.d_rec);
	outer_sleep(wait, e);
	return (r);
}
