/*
 * The notifier (plan 7.4; ruled 2026-12-23, 18): a stall's line
 * handed to the program shtetl.conf names.
 */

#include <sys/types.h>
#include <sys/wait.h>

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/err.h"
#include "core/job.h"
#include "core/mem.h"
#include "core/notify.h"
#include "core/root.h"
#include "core/site.h"

struct notice {
	struct sh_job	n_job;		/* first, for the kqueue's udata */
	FILE		*n_log;
	char		*n_prog;
	char		*n_line;
	struct sh_err	*n_err;
};

/*
 * In the job's child: the program run in a child of its own, the line
 * written to its standard input, and its exit waited for. A program
 * that cannot be run exits 127, as sh(1)'s does, its reason in the
 * log.
 */
static int
notice_run(struct sh_job *j, void *arg, struct sh_err *e)
{
	const struct notice *n = arg;
	char *argv[2];
	int p[2], st;
	pid_t pid;

	(void) j;
	argv[0] = n->n_prog;
	argv[1] = NULL;
	if (pipe(p) != 0 || (pid = fork()) < 0) {
		sh_errf(e, "%s", strerror(errno));
		return (-1);
	}
	if (pid == 0) {
		(void) dup2(p[0], 0);
		(void) close(p[0]);
		(void) close(p[1]);
		(void) execv(argv[0], argv);
		(void) dprintf(2, "%s: %s\n", argv[0], strerror(errno));
		_exit(127);
	}
	(void) close(p[0]);
	/* a program that reads none of it is no failure of the notice */
	(void) signal(SIGPIPE, SIG_IGN);
	(void) write(p[1], n->n_line, strlen(n->n_line));
	(void) close(p[1]);
	while (waitpid(pid, &st, 0) == -1 && errno == EINTR)
		;
	if (WIFEXITED(st) && WEXITSTATUS(st) == 0)
		return (0);
	if (WIFEXITED(st))
		sh_errf(e, "exited %d", WEXITSTATUS(st));
	else
		sh_errf(e, "killed by signal %d", WTERMSIG(st));
	return (-1);
}

static void
notice_end(struct sh_job *j, const char *why, void *arg)
{
	struct notice *n = arg;

	(void) j;
	if (why != NULL)
		sh_errf(n->n_err, "%s", why);
	(void) fclose(n->n_log);
	free(n->n_prog);
	free(n->n_line);
	free(n);
}

void
sh_notify(int kq, const char *logdir, const char *config,
    const char *kind, const char *name, const char *why, struct sh_err *e)
{
	struct sh_site site;
	struct sh_err ne;
	struct notice *n;
	const char *prog;
	char pfx[256], *path;
	size_t len;
	FILE *log;

	(void) snprintf(pfx, sizeof (pfx), "%snotify: ", e->se_prefix);
	sh_err_init(&ne, e->se_out, pfx);
	if (sh_site_load(config, &site, &ne) != 0)
		return;
	if ((prog = sh_site_notify(&site)) == NULL) {
		sh_site_free(&site);
		return;
	}
	path = sh_root_path(logdir, "notify.log");
	log = fopen(path, "a");
	free(path);
	if (log == NULL) {
		sh_errf(&ne, "notify.log: %s", strerror(errno));
		sh_site_free(&site);
		return;
	}
	(void) setvbuf(log, NULL, _IOLBF, 0);
	n = sh_calloc(1, sizeof (*n));
	n->n_log = log;
	n->n_prog = prog[0] == '/' ? sh_strdup(prog) :
	    sh_root_path(config, prog);
	len = strlen(kind) + strlen(name) + strlen(why) + 12;
	n->n_line = sh_calloc(1, len);
	(void) snprintf(n->n_line, len, "%s %s stalled %s\n", kind, name, why);
	n->n_err = e;
	sh_site_free(&site);
	sh_job_init(&n->n_job, log, notice_end, n);
	sh_job_fork(&n->n_job, "notify", notice_run, n);
	sh_job_run(&n->n_job, kq);
}
