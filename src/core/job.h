/*
 * A job (plan 9): the steps an act takes, in order, each a child the
 * daemon runs and watches, or a call it makes, the next begun when the
 * last has ended well. A step that takes long, a build, a rebase or a
 * send, is a child, a program or a call forked, and the daemon answers
 * everyone else while it runs.
 *
 * A child runs in a process group of its own, its standard input
 * /dev/null, its standard output and error one pipe the daemon reads:
 * each line goes to the job's log, after a line "# STEP" as it begins.
 * Its exit ends the step; whatever of its group is left then is sent
 * SIGTERM, so no step's processes outlive it.
 */

#ifndef	SH_JOB_H
#define	SH_JOB_H

#include <sys/types.h>
#include <sys/event.h>

#include <stdio.h>

#include "core/err.h"
#include "core/wire.h"

/*
 * What the daemon's kqueue tells it about: a connection, a job, or the
 * beam's timer.
 */
enum sh_ev {
	SH_EV_CONN,
	SH_EV_JOB,
	SH_EV_BEAM
};

struct sh_step;

struct sh_job {
	enum sh_ev	j_ev;		/* SH_EV_JOB, first, for the udata */
	FILE		*j_log;		/* each line a child writes */
	/* the end: WHY NULL when every step ended well */
	void		(*j_end)(struct sh_job *, const char *why, void *);
	void		*j_arg;
	struct sh_step	*j_steps;	/* the one under way first */
	struct sh_step	**j_last;
	struct sh_step	*j_added;	/* the step added last */
	struct sh_step	**j_ins;	/* where a then's steps go */
	pid_t		j_pid;		/* the child under way, or 0 */
	int		j_fd;		/* its output, while j_pid */
	struct sh_buf	j_line;		/* the line it has not ended yet */
	char		j_said[1024];	/* the last line it wrote */
	/* told as each step begins, its name, on a terminal; or NULL */
	void		(*j_begun)(void *, const char *step, int term);
	void		*j_barg;
};

/*
 * J made ready, empty. Each line a child writes goes to LOG, which
 * outlives J. END is called once, when a step fails, with why ("STEP:
 * exited 2"), or when the last has ended well, with NULL; J holds
 * nothing then, and END may drop it or use it again. Its j_begun, NULL
 * from here, may be set: told with j_barg as each step begins, its name
 * and whether it runs on a person's terminal (sh_job_term).
 */
void sh_job_init(struct sh_job *j, FILE *log,
    void (*end)(struct sh_job *, const char *, void *), void *arg);

/*
 * A step added at the end: a child running ARGV (NULL-ended, copied;
 * its PATH is the daemon's), or a call of FN with ARG in the daemon,
 * which reports why it failed to E and returns -1, or 0. Either is
 * named STEP, for the log, the end's why and status. A call may add
 * steps.
 *
 * With sh_job_fork, the call is made in a child of its own, run and
 * watched as a program is, for a call that takes long: it runs in a
 * copy of the daemon, so what it changes is not the daemon's and it
 * adds no steps. What it reports to E is logged, and when it fails,
 * the last line it wrote is the end's why ("STEP: its words"), as a
 * call's words are.
 */
void sh_job_child(struct sh_job *j, const char *step,
    const char *const *argv);
void sh_job_call(struct sh_job *j, const char *step,
    int (*fn)(struct sh_job *, void *, struct sh_err *), void *arg);
void sh_job_fork(struct sh_job *j, const char *step,
    int (*fn)(struct sh_job *, void *, struct sh_err *), void *arg);

/*
 * NAME=VALUE, copied, in the environment of the step added last, a
 * child's: what other users of the host cannot read, as they can its
 * arguments.
 */
void sh_job_env(struct sh_job *j, const char *name, const char *value);

/*
 * The step added last, a child's, run on a person's terminal (m5-queue,
 * the attended roll): the descriptors FDS, copied, its standard input
 * and output, and TYPE, copied, its TERM, the terminal's type; TYPE
 * NULL, it has no TERM, the daemon's being no terminal's. Its standard
 * error is the job's, as every child's is, so that what it says is
 * logged and not drawn over what it draws (t-said); its failure is the
 * last line it wrote ("STEP: its words"), as a forked call's is. FDS
 * are the caller's, open while the step can run.
 */
void sh_job_term(struct sh_job *j, const int fds[2], const char *type);

/*
 * The step added last, a child's: its exit with STATUS no failure, but
 * FN called with ARG, as a call is, and the steps it adds run next,
 * before those after it; its -1 ends the job with its words.
 */
void sh_job_then(struct sh_job *j, int status,
    int (*fn)(struct sh_job *, void *, struct sh_err *), void *arg);

/* The child under way sent SIGTERM; its exit is told as ever. */
void sh_job_kill(struct sh_job *j);

/* J begun on the kqueue KQ: its steps run until a child, or its end. */
void sh_job_run(struct sh_job *j, int kq);

/* An event of KQ whose udata is J. */
void sh_job_event(struct sh_job *j, int kq, const struct kevent *ev);

/*
 * The child under way and its group sent SIGTERM and reaped, as when
 * the daemon stops, its watch taken off KQ first, so that no event of
 * it comes to J, or to what is in J's place, after; END is not called,
 * and J is left as sh_job_init left it.
 */
void sh_job_stop(struct sh_job *j, int kq);

/* The step under way, or NULL. */
const char *sh_job_step(const struct sh_job *j);

#endif	/* SH_JOB_H */
