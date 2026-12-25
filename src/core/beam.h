/*
 * The beam (plan 8.1, 9): one actor for the lake and the run of this
 * host, every dataset's copy converging to its owner's. Foundation
 * versions go from <lake>/foundations to the foundations
 * <run>/foundations holds, house versions from <run>/containers and
 * <run>/systems to <lake>/containers and <lake>/systems, in that
 * order: a foundation version before any house version cloned from
 * it. A foundation is on the run only while a house there needs it
 * (ruled 2026-11-03): the beam brings a copy there up to date and
 * makes none; a pull from a version on, a house's, does. A house
 * version on the run that is not complete, no snapshot of its top
 * holding shtetl:kind create or update, is its roll's or its
 * restore's, and the beam leaves it alone: nothing sent of it, and its
 * copy's properties as they were (m5-restore).
 *
 * A convergence is looks, each followed by a pass of the streams it
 * planned. A look reads both spaces. Each receive to resume below a
 * copy's root is resumed, and the top it is in, the root's child, is
 * sent nothing else in that look. For each dataset below an owner's
 * root:
 *
 *   - the shtetl:* properties of its filesystem are made its owner's on
 *     the copy, set or let go, and so are those of each version's
 *     snapshots once all of that version is there (every dataset of
 *     its top that has the snapshot); a top's snapshot last, so a
 *     version whose top's copy holds them has arrived, "# arrived
 *     SNAP" in the log;
 *   - each snapshot the copy lacks after the newest of the dataset's
 *     history whose guid the copy's space holds, wherever it is there,
 *     is sent, oldest first, a parent before its children and a clone's
 *     origin before it: an incremental onto a copy there, a clone
 *     stream onto that space's snapshot of the guid for a copy not
 *     there, a full stream where none of the history is held; a copy
 *     not there whose every snapshot that space holds is a clone of
 *     its snapshot of the newest's guid.
 *
 * Each stream is a call in a child of its own (sh_job_fork), its words
 * in the log, "# send SNAP", "# resume DS" or "# clone DS" as it
 * begins. One that
 * fails is said, "# failed: why" in the log, and nothing is destroyed:
 * a broken stream is a receive to resume. The streams that need it, the
 * dataset's later ones, and those making a copy below the one it was
 * making, are not run; every other stream is. A look follows each pass;
 * a top that failed is sent nothing more in this convergence, and the
 * first look that plans nothing ends it. A failure is said to the
 * environment's error sink, syslog in the daemon, when the convergence
 * before did not fail so: the beam's own errors, few.
 *
 * It converges when it begins, when told of a snapshot (once more at
 * the end of a convergence under way), and on a timer: the period
 * after a convergence ending well; after one failing, the retry,
 * doubled with each failure after it up to the period.
 */

#ifndef	SH_BEAM_H
#define	SH_BEAM_H

#include <stdio.h>
#include <time.h>

#include "core/zfs.h"

/* What the beam is given: the daemon's, in a test the test's. */
struct sh_beamenv {
	struct sh_zfs	*be_z;
	int		be_kq;
	const char	*be_lake;	/* the spaces' roots */
	const char	*be_run;
	FILE		*be_log;	/* beam.log */
	struct sh_err	*be_err;	/* a failure, said once */
	long		be_period;	/* ms from a convergence to the next */
	long		be_retry;	/* ms after a first failure */
	/*
	 * Told that a convergence is over: what neither space needs is
	 * pruned (prune.h), the daemon's. Its refusal, said to E with -1,
	 * is a failure of the convergence, "prune: why".
	 */
	int		(*be_done)(void *arg, struct sh_err *e);
	/*
	 * Told that a convergence begins, before its first look: the
	 * houses' lines (prune.h, sh_prune_line), the daemon's; NULL for
	 * none. Its refusal is said as be_done's is.
	 */
	int		(*be_line)(void *arg, struct sh_err *e);
	void		*be_darg;	/* both hooks' */
};

struct sh_beam;

/* The beam begun on ENV, which outlives it: it converges at once. */
struct sh_beam *sh_beam_start(const struct sh_beamenv *env);

/* Told of a snapshot: B converges. */
void sh_beam_converge(struct sh_beam *b);

/*
 * A pull (m5-create, m5-restore): the run's copy of the foundation
 * version SNAP, <lake>/foundations/F@v, made from it on where the run
 * holds none of F, or brought to it where the copy is behind; from then
 * on the copy is the beam's as any other. DONE is told with ARG once,
 * at the end of a convergence and before its prune, with the copy's
 * snapshot of the version once it holds it, arrived, or with why when
 * its top or the look failed. B converges at once, or after the
 * convergence under way.
 */
void sh_beam_pull(struct sh_beam *b, const char *snap,
    void (*done)(void *arg, const char *copy, const char *why), void *arg);

/*
 * A restore (m5-restore, plan 8.1): the lake's copy of a house version,
 * TOP, <lake>/containers/V or <lake>/systems/V, brought back to the
 * run, <run>/containers/V, by the rule the copies' streams keep, found
 * by guid in the run, a parent first; the run's top made HOUSE's,
 * shtetl:house, by the stream that makes it, and nothing else of the
 * lake's copied: the version is not complete on the run until its
 * house makes it so. DONE is told with ARG once, at the end of the
 * convergence that took it and before its prune, with the run's top,
 * or with why: its top or the look failed, or the lake has no TOP. B
 * converges at once, or after the convergence under way.
 */
void sh_beam_restore(struct sh_beam *b, const char *top, const char *house,
    void (*done)(void *arg, const char *copy, const char *why), void *arg);

/* B's timer, the event of the kqueue whose udata is B: B converges. */
void sh_beam_timer(struct sh_beam *b);

/*
 * B's state, as status says it: converging, its stream's step, NULL
 * between two, and the versions left, as below; else the failures of
 * its last convergence, none once it converged, and the time its timer
 * is set for. BS_WHY is B's, valid until B next changes.
 */
struct sh_bstate {
	int		bs_busy;	/* converging */
	const char	*bs_step;
	size_t		bs_left;
	char *const	*bs_why;
	size_t		bs_nwhy;
	time_t		bs_due;
};
void sh_beam_state(const struct sh_beam *b, struct sh_bstate *s);

/*
 * B's status: "beam converging STEP, N versions left", N the versions
 * the stream under way and those after it in the pass bring, each a
 * top's snapshot whatever number of datasets it holds; "beam
 * converged"; or a line "beam failing WHY" for each failure of the
 * last convergence, then "beam retrying at HH:MM", the local time its
 * timer is set for (m7-status).
 */
void sh_beam_status(const struct sh_beam *b, FILE *out);

/*
 * B stopped where it stands, as when the daemon stops, and freed: its
 * stream's child killed, a receive left to resume, which the next
 * beam's first convergence does.
 */
void sh_beam_stop(struct sh_beam *b);

#endif	/* SH_BEAM_H */
