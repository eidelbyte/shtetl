/*
 * The houses (plan 7, 9): one actor for each value of shtetl:house on
 * the children of <run>/containers, each child a version of it, a
 * clone of a foundation version on the run; its own data at
 * <run>/data/<house>, outside every version, on one line of snapshots
 * (m5-own-line), and seen by the houses that require it (m5-nest).
 * The active version, the newest complete one, is mounted at
 * <containers>/<house>; one being made, at its own path,
 * <containers>/<version>, and named on the active version's root,
 * shtetl:making, from before it exists until the swap or its undoing
 * (m5-owned). m5-create makes a house's first version;
 * m5-jail starts a container's jail from its active version;
 * m5-save-pkg takes its saves and upgrades its packages; m5-roll rolls
 * it onto the next version of its foundation; m5-queue rolls it so
 * whenever one waits and it is idle; m5-restore brings a version the
 * lake keeps back to the run and makes it active, and m5-revert makes
 * that a revert: the house frozen there, what it went back from left to
 * the prune. A system (m6-boot-envs; ruled 2026-12-23, Q-Y1 to Q-Y3) is
 * a house whose versions are below <run>/systems, each with its own name
 * for a mountpoint (plan 4), made, rolled and restored as a container's
 * are, but with no jail: a system the host does not run has no stop,
 * swap or start, its versions mounted at their own path only while an
 * act makes or reads them; the system the host runs, its active version
 * mounted at /, is never mounted or unmounted, and its roll and its
 * restore are m6-outer-space's.
 */

#ifndef	SH_HOUSE_H
#define	SH_HOUSE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "core/err.h"
#include "core/job.h"
#include "core/recipe.h"
#include "core/zfs.h"

enum sh_hstate {
	SH_H_ACTIVE,
	SH_H_CREATING,
	SH_H_STARTING,
	SH_H_FAILED,		/* left out at the start, ZFS refusing */
	SH_H_UPGRADING,
	SH_H_ROLLING,
	SH_H_RESTORING,
	SH_H_HELD		/* until another's revert or start is over */
};

struct sh_hmake;
struct sh_hroll;
struct sh_hrestore;
struct sh_houseenv;

/*
 * A person attending a roll, shtetl roll H from a terminal (m5-queue,
 * ruled 2026-10-19): the descriptors their command sent, its standard
 * input and output, and the terminal's type it sent, its TERM,
 * or NULL; STEP, where not NULL, told with ARG as each of the roll's
 * steps begins, its name and whether it runs on their terminal
 * (t-handoff); and DONE, told with ARG once, at the roll's end, as
 * shtetl roll H's reply: 0 and "" rolled; 1 and "H: stalled STEP: why",
 * or after the update snapshot "H: STEP: why".
 */
struct sh_hattend {
	int	ha_fds[2];
	char	*ha_term;
	void	(*ha_step)(void *arg, const char *step, int term);
	void	(*ha_done)(void *arg, int status, const char *text);
	void	*ha_arg;
};

struct sh_house {
	char				*h_name;	/* its shtetl:house */
	enum sh_kind			h_kind;		/* or system */
	enum sh_hstate			h_state;
	char				*h_active;	/* the active root */
	char				*h_stall;	/* its shtetl:stall */
	const struct sh_houseenv	*h_env;
	struct sh_hmake			*h_make;	/* a create */
	struct sh_hroll			*h_roll;	/* a roll */
	struct sh_hrestore		*h_restore;	/* a restore */
	char				**h_clean;	/* incomplete, */
	size_t				h_nclean;	/* to destroy */
	struct sh_job			h_job;		/* the act's */
	FILE				*h_log;		/* H.log, in one */
	struct sh_err			h_lerr;		/* to it, "# " */
	struct sh_house			*h_hold;	/* held, by */
	char				**h_owed;	/* views owed, */
	size_t				h_nowed;	/* by house */
	struct sh_house			**h_after;	/* to start first */
	size_t				h_nafter;
	struct sh_house			**h_next;	/* to start then */
	size_t				h_nnext;
};

/* What every house is given: the daemon's, in a test the test's. */
struct sh_houseenv {
	struct sh_zfs	*he_z;
	int		he_kq;
	const char	*he_lake;	/* the spaces' roots */
	const char	*he_run;
	const char	*he_config;	/* or NULL: no settings */
	const char	*he_resolv;	/* the host's resolv.conf */
	const char	*he_loader;	/* the running system's loader */
	const char	*he_logdir;	/* each house's log, H.log */
	const char	*he_jails;	/* the jails' blocks, H.conf */
	struct sh_err	*he_err;	/* an act's failure, said */
	unsigned long	he_flags;	/* the stored recipe's: schg */
	int		he_outer;	/* in outer space: no jail starts */
	/* sh_beam_pull, with HE_PARG for the beam: the daemon's */
	void		(*he_pull)(void *, const char *,
			    void (*)(void *, const char *, const char *),
			    void *);
	/* sh_beam_restore, with HE_PARG for the beam: the daemon's */
	void		(*he_restore)(void *, const char *, const char *,
			    void (*)(void *, const char *, const char *),
			    void *);
	/* the beam told a version or a snapshot is made, HE_PARG's */
	void		(*he_beam)(void *);
	/*
	 * a house's act over, the house active, the last thing its end
	 * does: the daemon asks every house to take the next
	 * (sh_house_next), one having waited its turn on its copy
	 */
	void		(*he_idle)(void *);
	void		*he_parg;
};

/*
 * The houses among ENV's run's containers and systems, sorted by name
 * into *HP and *NP, each started from ZFS. First every copy of a
 * foundation on the run is unmounted, a roll a crash cut short having
 * left it mounted. A version is its house's by its shtetl:house, or,
 * whatever its own properties say, by the marker on the root of a
 * version of the house, shtetl:making as that root itself holds it,
 * naming the version a roll or a restore was making (m5-owned). The
 * newest complete version, by the createtxg of its newest create or
 * update snapshot (m5-restore, PROPOSAL), is active: every other
 * version placed at <containers>/<house>, a swap a crash left undone,
 * unmounted and given back its own path (m5-roll), and the active one
 * mounted at <containers>/<house> where it is not; its shtetl:stall
 * read; a marker naming no version, or a complete one, a swap a crash
 * cut short, let go; then its jail started (sh_house_create's last
 * steps), the house starting until it is, and a start that fails said
 * to ENV's sink, "house H: why". A system's versions are each unmounted
 * instead, the active one too, but where the host runs one, mounted at
 * /. With ENV's he_outer, in outer space, no container's jail starts,
 * there or at any later start (m6-outer-space). A version that is not
 * complete is destroyed: a house's, after its start, by its job, every
 * open zfs_rebase run on it aborted first, a roll or a restore a crash
 * cut short, and the marker naming it let go once it is gone; one of a
 * house with no complete version, a create cut short, at once. A house
 * ZFS refuses a step of is said to the sink once, "house H: why", and
 * left out, failed, until the next start; the rest go on (ruled
 * 2026-11-05, Q-H1). -1 when ZFS refuses the run's containers
 * themselves, said to E. ENV outlives the houses.
 */
int sh_houses_start(const struct sh_houseenv *env, struct sh_house ***hp,
    size_t *np, struct sh_err *e);
void sh_houses_free(struct sh_house **h, size_t n);

/*
 * The house NAME made on the foundation whose lake dataset is FDS, at
 * its version NEWEST, the snapshot's name after the @, as shtetl create
 * NAME --on F asks (tests/MATRIX.md family H). Refused, said to E:
 * "NAME: exists", "NAME: creating", the recipe's words; CONFIG is where
 * zconfig is mounted. The house is added to *HP in its place by name,
 * creating, and its log, NAME.log, made anew; the version is pulled,
 * cloned, made and placed as the steps go, and its jail started last
 * (family N): the jail's block written from the recipe stored in the
 * version's create snapshot, then jail -c. Its own data is made at
 * <run>/data/NAME (m5-own-line), each dataset with its place: shtetl:in
 * the dataset its mount point is inside of, HOUSE:NAME, or none, and
 * shtetl:at the path there (m5-nest, plan 7.5); once it is made, every
 * other house whose jail sees one of its datasets is owed its views,
 * mounted into that jail when the house is next idle (sh_house_next,
 * Q-N3 (b)). A failure destroys the version, its own data and any block
 * it wrote, takes the house away again, and is said to ENV's sink,
 * "house NAME: why". Refused also: "requires.O: O is restoring", a
 * house whose data it requires reverting. ENV outlives the create.
 *
 * GIVEN, copied, is the answers to its recipe's quiz, an object of them
 * by name. Before anything is made, each question GIVEN has no answer
 * to is told to ASK, in turn, and the create refused, "NAME: quiz not
 * answered". An answer that is none, or to no question, is refused too.
 *
 * Its recipe is containers/NAME, or a system's, systems/NAME
 * (m6-boot-envs): then its version is below <run>/systems, its own name
 * its mountpoint, unmounted once its create snapshot is taken, with no
 * block or jail; bootfs is left alone, shtetl activate S being the
 * system's start (Q-Y2). Refused: "NAME: a container and a system",
 * both recipes there.
 */
int sh_house_create(struct sh_house ***hp, size_t *np, const char *name,
    const char *fds, const char *newest, const struct sh_houseenv *env,
    const char *config, const struct sh_node *given,
    void (*ask)(void *arg, const char *q, const char *words, int nostore),
    void *arg, struct sh_err *e);

/*
 * H's active version snapshotted at once, every dataset of it,
 * <date>-save, kind save, and the beam told (m5-save-pkg). Refused,
 * said to E: "H: creating", "H: starting", "H: upgrading", "H:
 * failed"; what ZFS says.
 */
int sh_house_save(struct sh_house *h, struct sh_err *e);

/*
 * H's active version snapshotted as a save is, kind pkg, and the beam
 * told; then the packages its recipe lists, read from the version's
 * create or update snapshot, upgraded in its running jail, pkg -j H
 * upgrade; with none, no snapshot is taken and no pkg runs. The
 * act is H's job, "house H upgrading STEP" meanwhile, a failure said
 * to ENV's sink, "house H: why". Refused, said to E, as a save is.
 */
int sh_house_pkg(struct sh_house *h, struct sh_err *e);

/*
 * H rolled onto the next version of its foundation the run's copy holds
 * (plan 7.2, tests/MATRIX.md families W and Q): the oldest newer than
 * its active version's origin, read from the run alone, that has
 * arrived, the copy's top snapshot holding shtetl:kind, and whose
 * shtetl:branch H's ver allows, the active version's shtetl:ver; after
 * a restore, a fresh build (m5-revert). Its stall lifted first, a
 * freeze among them, whether one waits or not; then a job of the steps:
 * the jail stopped; the final save; the copy mounted; the replay into
 * the new version, named as a create names one, and named first on the
 * active version's root, shtetl:making (m5-owned); the derive scripts
 * its conflicts owe; its packages; its recipe, stored as the old
 * version holds it, zconfig's not read; the update snapshot; the swap,
 * which lets the marker go; the start; the copy unmounted where no
 * other house's roll is on it; the beam told. "house H rolling STEP"
 * meanwhile. A failure before the update snapshot aborts the open
 * zfs_rebase runs on the new version, destroys it where it is not
 * complete (a complete version at its name, not the roll's, is one a
 * revert left for the prune) and lets the marker go, starts the old
 * version again and stalls H: shtetl:stall on it, the step and why,
 * said once to ENV's sink; where the destroy is refused the marker
 * stays, for the next start. CONFIG is where zconfig is mounted; *HP
 * the houses, to see that no other is on the same copy. Refused, said
 * to E: "H: up to date"; "H: G is rolling on F", or "H: G is starting",
 * cleaning up after a crash, while another house is on the copy, one
 * roll at a time taking it (Q20); or as a save is. A system's roll
 * stops and starts nothing, its active version mounted at its own path
 * first, which zfs_rebase reads; the swap unmounts it and the start the
 * new one. Of the system the host runs, the roll is outer space's entry
 * (m6-outer-space, sh_outer_enter), "house H rolling outer space", the
 * daemon there asking the roll: refused, it is a roll's failure before
 * its update snapshot, H stalled; else H is as it was, and ATTEND told
 * 0 at its end.
 *
 * With ATTEND, allocated, the roll is attended (Q13, Q14): a replay
 * stopped at its conflicts runs zfs_rebase -c -m -i on ATTEND's
 * descriptors next, the step "picker", the built-in picker in the
 * person's terminal; its exit 0 and the roll goes on, anything else and
 * it is undone and stalled. ATTEND is the roll's from a 0 return: it
 * is told DONE at the end, and its descriptors closed and itself freed
 * then, or when the roll is stopped; on a refusal it is the caller's.
 */
int sh_house_roll(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *config, struct sh_hattend *attend, struct sh_err *e);

/*
 * The person attending H's roll gone, or their command's signal (Q15,
 * Q16): no later conflict of the roll waits on them, and a picker
 * under way is sent SIGTERM, ending it and not the roll, which is
 * undone and stalled as an unattended one is.
 */
void sh_house_hangup(struct sh_house *h);

/*
 * H asked to take the next version waiting, as the daemon asks every
 * house when a convergence of the beam is over and a house when its
 * act is (plan 7.2): where H is active and owed views (Q-N3 (b)), a
 * job of its own, "# views" in its log, which mounts each of them that
 * is not mounted already into its jail where it runs, read-only, then
 * writes its block again with every view, its jail never stopped;
 * else, where it is not stalled, and one waits, an
 * automatic roll of it, as sh_house_roll's, which a conflict stalls.
 * Nothing waiting, or another house on the copy, nothing is said, H
 * asked again when that house's act ends; any other refusal stalls H,
 * "next: why", said once to ENV's sink, "house H: next: why", so that
 * it is not asked again until it is rolled by hand. A system is never
 * rolled so: only the person's roll takes what waits for it (Q-Y1).
 */
void sh_house_next(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *config);

/*
 * H pinned to the version it is on, as shtetl freeze H asks (plan 7.2,
 * ruled 2026-10-19): a stall the person sets, shtetl:stall "frozen" on
 * its active version, a stall it had replaced; not taken by the queue
 * until shtetl roll H lifts it. Refused, said to E, as a save is.
 */
int sh_house_freeze(struct sh_house *h, struct sh_err *e);

/*
 * The saves H can go back to, by their names, oldest first, into *VP
 * and *NP, each and the array the caller's: the snapshots of its active
 * version, from the one that completed it on, that its own data holds
 * too, those one transaction took. -1 said to E.
 */
int sh_house_saves(const struct sh_house *h, char ***vp, size_t *np,
    struct sh_err *e);

/*
 * H taken back to TO, as shtetl restore H TO [--stop-nested] asks, STOP
 * the flag: a save of its active version where that version holds a
 * snapshot of the name, else a version the lake keeps.
 *
 * To a save (restore-save, tests/MATRIX.md family RS), by a job: the
 * check below, against the save; the snapshots newer than it destroyed
 * on H's own data and its active version, newest first, shtetl:lakeback
 * set on the version first for the lake's copy to follow (prune.h), the
 * jail running on, so that a refusal stops nothing; the jails stopped;
 * shtetl:back set on the version, the save its value; and the start,
 * whose trim rolls every dataset back and lets the mark go, as the next
 * start does after a crash. No last save is taken, and H's stall stays
 * as it was. Refused: "SAVE: no save to go back to", one sh_house_saves
 * does not give.
 *
 * To a version, VERSION, TOP the lake's copy of it (m5-restore, plan
 * 8.1, tests/MATRIX.md family O): the run's root
 * of it named on the active version's root, shtetl:making (m5-owned);
 * and the beam asked to bring it back to the run, "house H restoring
 * beam" meanwhile; then a job of the steps: the check (m5-nest, Q-N2
 * (c1)), which finds every other house of *HP whose jail sees a dataset
 * nested in H's own data whose directory the snapshot that the trim of
 * H's data would go to lacks, and refuses the revert, "nested: K sees
 * P, which the version predates: restore with --stop-nested", or, given
 * STOP, holds each, "house K held H", refusing what a busy house
 * refuses, "nested: K is rolling" where one is busy; its placeholders
 * made canmount=off, as the active version's datasets of the same place
 * are, since a copy is noauto; the version mounted at its own path, as
 * a roll's new one is while it is made; each held house's jail stopped,
 * then H's; the final save on the active version; H frozen on the
 * restored version, shtetl:stall "frozen", a stall it had replaced
 * (m5-revert, PROPOSAL); its update snapshot, -r, kind update, which
 * makes it complete and the newest (PROPOSAL); the swap, which lets the
 * marker go; the start; the beam told, whose prune then takes every
 * version of H on a later foundation version, in both spaces: a restore
 * is a revert (m5-revert). A version the run holds still is restored as
 * one the beam has nothing to send of. A failure before the update
 * snapshot, the beam's among them, destroys what is there of the
 * restored version where it is not complete, lets the marker go and
 * starts the old version again, its stall as it was, said once to ENV's
 * sink, "house H: STEP: why"; after it, the next start finishes the
 * swap. At the end, whatever it is, each held house is let go and
 * started again by a job of its own, its jail stopped first where it
 * runs. Refused, said to E: as a save is; "VERSION: not H's", the
 * lake's copy no version of H; "VERSION: active", H's active version;
 * "no lake space";
 * what ZFS says of TOP or of the marker. Of the system the host runs,
 * the restore is outer space's entry, "house H restoring outer space",
 * as a roll's, its failure said to ENV's sink and nothing else; the
 * daemon there asks the restore. *HP and *NP outlive the job.
 */
int sh_house_restore(struct sh_house ***hp, size_t *np, struct sh_house *h,
    const char *to, int stop, struct sh_err *e);

/*
 * The system H activated (ruled 2026-12-23, Q-Y2): outer space's entry
 * from whatever root the host runs, "house H starting outer space",
 * whose daemon saves the house the host ran and boots H's active
 * version (m6-outer-space). A failure is said to ENV's sink, "house H:
 * outer space: why". The host running H's active version already, that
 * version made the one the next boot takes, at once (sh_house_boot,
 * t-loader). Refused, said to E: "H: not a system"; as a save is.
 */
int sh_house_activate(struct sh_house *h, struct sh_err *e);

/*
 * The system H's active version made the one the machine boots next:
 * bootfs set to it, and its loader staged (loader.h), read from ENV's
 * he_loader where the host runs it, else from the version, mounted
 * meanwhile. -1, said to E; a loader refused leaves bootfs set.
 */
int sh_house_boot(struct sh_house *h, struct sh_err *e);

/*
 * H's state, the word status gives it: "stalled", active with a
 * shtetl:stall; "active"; "failed"; "held"; or its act's, "creating",
 * "starting", "upgrading", "rolling" or "restoring", and then into
 * *STEP the act's step, its job's, or pull while a create pulls and
 * beam while a restore beams, NULL between two; else *STEP NULL.
 */
const char *sh_house_state(const struct sh_house *h, const char **step);

/*
 * H's line of shtetl status: its state, then its active version's
 * name, why it is stalled, the house it is held by or its step.
 */
void sh_house_status(const struct sh_house *h, FILE *out);

/*
 * H's queue (m7-status), read from the run alone: the foundation
 * versions the queue would take for H (plan 7.2) after the one a roll
 * of it is on, or else after its active version's origin, by their
 * snapshots' names, oldest first, into *VP and *NP, allocated, each and
 * the array the caller's; none where none waits, H has no version yet,
 * or its version is a clone of none. 0, or -1 said to E as "house H:
 * queued: why", what was found before it given all the same.
 */
int sh_house_queue(const struct sh_house *h, char ***vp, size_t *np,
    struct sh_err *e);

/*
 * H's queue in shtetl status: "house H queued V1 V2", or no line where
 * none waits; as sh_house_queue.
 */
int sh_house_queued(const struct sh_house *h, FILE *out,
    struct sh_err *e);

/*
 * What shtetl facts says of a house besides status (t-facts-houses,
 * sprint 2 plan 3), each read where it lives.
 */

/* Whether H is frozen: its stall the one a freeze or a revert sets. */
int sh_house_frozen(const struct sh_house *h);

/*
 * The version of the system H the host runs, the dataset at /, into
 * ROOT: 1; 0 where the host runs none of H's versions. -1 said to E.
 */
int sh_house_booted(const struct sh_house *h, char *root, size_t len,
    struct sh_err *e);

/*
 * The foundation H's active version is a clone of, its copy's last
 * word, into F, and the version of it, the snapshot's name, into V: 1;
 * 0 where H has no version, or one that is a clone of none, a hand's.
 * -1 said to E.
 */
int sh_house_on(const struct sh_house *h, char *f, size_t flen, char *v,
    size_t vlen, struct sh_err *e);

/*
 * A dataset a container's jail sees (plan 7.3, 7.5): its name; its
 * house; its name there, its path below data/HOUSE; its path in the
 * jail; the other house whose dataset it is in, or ""; read-only where SS_RO.
 */
struct sh_seen {
	char	*ss_ds;
	char	*ss_house;
	char	*ss_data;
	char	*ss_at;
	char	*ss_in;
	int	ss_ro;
};

/*
 * What the jail of the container H sees, as its start's block names it,
 * into *SP and *NP by path: its own data, and what its active
 * version's recipe requires, as ZFS places them now; nothing is mounted. None
 * for a system, which sees no house's data, or a house with no version.
 * Refused, said to E: what the block's views refuse.
 */
int sh_house_sees(struct sh_house *h, struct sh_seen **sp, size_t *np,
    struct sh_err *e);
void sh_seen_free(struct sh_seen *s, size_t n);

/*
 * A version of a house as the spaces keep it (Q-T6): its top's last
 * word; when it was made, the creation of its newest create or update
 * snapshot, which a copy keeps; how many snapshots its top holds, the
 * run's where the run holds it, the owner's; and the spaces it is in.
 */
struct sh_hver {
	char	*hv_name;
	int64_t	hv_made;
	size_t	hv_snaps;
	int	hv_run;
	int	hv_lake;
};

/*
 * What the spaces keep of H: its complete versions in the run and the
 * lake, oldest made first, into *VP and *NP; and into *LEFT the
 * snapshots of H the run holds and the lake lacks, by guid, of its
 * versions' tops and its own data's root, those one transaction took,
 * by their createtxg, counted once (Q-T6). With no lake, the run's
 * versions, and none left (Q-T8). 0, or -1 said to E.
 */
int sh_house_kept(const struct sh_house *h, struct sh_hver **vp,
    size_t *np, size_t *left, struct sh_err *e);
void sh_hver_free(struct sh_hver *v, size_t n);

/*
 * H's act stopped where it stands, as when the daemon stops: its child
 * killed, the houses a revert of it holds let go, and their jails left
 * as they are. A create's version, not complete, is destroyed by the
 * next start, and a pull or a restore it waits for is the beam's to
 * drop; a start's jail is made or left at the next; an
 * upgrade's packages stay as far as pkg took them, with no snapshot of
 * them.
 */
void sh_house_stop(struct sh_house *h);

#endif	/* SH_HOUSE_H */
