/*
 * The daemon (plan 9, 10): one process, one kqueue loop, holding the
 * spaces and the actors and answering the shtetl command over a local
 * socket; and the command, which sends its arguments there and prints
 * the reply.
 */

#ifndef	SH_DAEMON_H
#define	SH_DAEMON_H

#include <stdio.h>

#include "core/err.h"
#include "core/zfs.h"

#define	SH_PIDFILE	"/var/run/shtetl.pid"
#define	SH_SOCKET	"/var/run/shtetl.sock"
#define	SH_LOGDIR	"/var/log/shtetl"	/* F.log, beam.log */
#define	SH_JAILDIR	"/etc/jail.conf.d"	/* a container's block */
#define	SH_CRONTAB	"/etc/crontab"		/* the schedules */
#define	SH_LOADER	"/boot/loader.efi"	/* the running system's */
#define	SH_BEAM_PERIOD	3600000		/* ms between convergences */
#define	SH_BEAM_RETRY	60000		/* ms after a first failure */

/*
 * The daemon's lock and socket. LOCK, a pidfile, is held with a record
 * lock for the calling process's life with its pid in it, so that a
 * child it forked and that outlives it keeps no next daemon out; then
 * SOCK, a socket left there by a daemon that died replaced, mode 0600,
 * so only root reaches it, listening. Their descriptors into *LK and
 * *SK, closed on exec: 0. Refused: "already running", 1, the lock
 * another daemon's; or what the system said of a path, -1.
 */
int sh_daemon_listen(const char *lock, const char *sock, int *lk, int *sk,
    struct sh_err *e);

/*
 * The daemon refused before it starts, its lock its own: in outer
 * space, outer.wait waited and init asked to reboot, as for a start
 * refused there (sh_daemon_run); elsewhere, nothing (m6-outer-wait).
 */
void sh_daemon_refused(struct sh_zfs *z, struct sh_err *e);

/*
 * The daemon, on SK, listening at SOCK: the spaces found and their
 * skeleton made, the directory LOGDIR made for the logs, the houses
 * started, each container's jail with its block in JAILDIR, the beam
 * begun where the lake and the run are both found, its log
 * LOGDIR/beam.log, and the foundations' schedules read from CRONTAB
 * for shtetl facts; where the host runs a house's version, the loader
 * the machine was started from held to LOADER, that version's
 * (sh_loader_up), status saying where it is not; then the loop until
 * SIGTERM or SIGINT, every roll and the beam stopped, and the socket
 * removed; the jails are left running. What it has to say goes to E:
 * why it could not start, and a line for each roll or start that fails.
 * -1 when it never started.
 *
 * In outer space (m6-outer-space, sh_outer_find), no container's jail
 * starts and no house takes the next version waiting; once no house is
 * busy, the record's act is asked, said where it is refused, "outer
 * space: why"; when it is over, the record's system's active version is
 * made the one the machine boots (sh_house_boot) and init asked to
 * reboot. A start refused there waits
 * outer.wait seconds, -1 for ever, and then asks init to reboot,
 * bootfs untouched; SIGTERM or SIGINT while it waits ends it, the
 * machine left in outer space (ruled 2026-12-24, Q-O1).
 */
int sh_daemon_run(int sk, const char *sock, struct sh_zfs *z,
    const char *logdir, const char *jaildir, const char *crontab,
    const char *loader, struct sh_err *e);

/*
 * A person sending a request (m5-queue): their terminal's standard
 * input and output, which go with it, or -1 at none; STEP, where not NULL,
 * told with ARG each step of an attended roll as it begins, its name
 * and whether it runs on the terminal (t-handoff); ASK, where not NULL,
 * asked with ARG each question of a create's quiz, its name, its words
 * and whether the answer is not to be shown, for an answer allocated, or
 * NULL to ask no more; and SIG, the signal
 * that half-closed the request, or 0.
 */
struct sh_person {
	int	pe_fds[2];
	void	(*pe_step)(void *arg, const char *step, int term);
	void	*pe_arg;
	int	pe_sig;
	char	*(*pe_ask)(void *arg, const char *q, const char *words,
		    int nostore);
};

/*
 * The command: its ARGC arguments sent to the daemon at SOCK, from PE,
 * or from no terminal where it is NULL; the reply written to OUT and
 * ERR as it comes, but for a create's refused for its quiz, sent again
 * with the answers PE gives. The exit status. With PE's terminal,
 * SIGINT, SIGTERM and SIGHUP while it waits half-close the socket and it
 * waits on, and the modes of the terminal are put back as it ends.
 */
int sh_command(const char *sock, int argc, char *const *argv,
    struct sh_person *pe, FILE *out, FILE *err);

#endif	/* SH_DAEMON_H */
