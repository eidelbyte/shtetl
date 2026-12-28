/*
 * The prune (plan 8.2): what neither space needs any more, destroyed,
 * at the end of each convergence of the beam, with both spaces read
 * anew; and the houses' lines, at its start (sh_prune_line).
 *
 *   - the run, a house's versions: the newest RUN_KEEP complete ones,
 *     the active counted; an older one once its copy on the lake has
 *     arrived at its newest snapshot. One not complete is its roll's.
 *   - the lake, the copies of a house's versions: the newest LAKE_KEEP
 *     arrived; an older one once the run holds the version no more,
 *     or the beam would send it back.
 *   - a foundation, required and forward (ruled 2026-11-03): every
 *     version from the oldest one a filesystem in either space is a
 *     clone of, by guid, kept, as a house rolls through each (7.2) and
 *     a version the lake keeps can be restored (ruled 2026-11-29).
 *     With none, the run's copy goes whole, and the lake keeps the
 *     newest until foundations are made on demand.
 *   - outer space's snapshot, shtetl:kind outerspace, of a house
 *     version on the run (m6-outer-space; ruled 2026-12-24, Q-O5):
 *     once the snapshot after it has arrived in the version's copy on
 *     the lake, destroyed on every dataset of the copy where it is
 *     there, then of the version, each a line "# prune NAME@SNAP"; a
 *     refusal on the lake keeps the run's.
 *
 * A house version is the root's child of <space>/containers or
 * <space>/systems with shtetl:house; it is complete, or its copy
 * arrived, when a snapshot of it holds shtetl:kind create or update. A
 * house's versions are ordered by the createtxg of that snapshot, the
 * newest such of each (m5-restore, PROPOSAL), a foundation's by their
 * own. A house version goes by destroying it, children first, nothing
 * being a clone of it (m5-own-line); a foundation's version is its
 * snapshot on every dataset of the foundation. The keeps take nothing
 * of a house's own data, below <space>/data: the run keeps one line of
 * it for the life of the house, and the lake its copy.
 *
 * Each version pruned is a line of LOG, "# prune NAME". A refusal is
 * said to E and leaves that version as it stands; the rest go on, and
 * the next prune takes it up from what ZFS shows. 0, or -1 when
 * something was refused.
 */

#ifndef	SH_PRUNE_H
#define	SH_PRUNE_H

#include <stdint.h>
#include <stdio.h>

#include "core/err.h"
#include "core/zfs.h"

int sh_prune(struct sh_zfs *z, const char *lake, const char *run,
    int64_t run_keep, int64_t lake_keep, FILE *log, struct sh_err *e);

/*
 * The houses' lines (plan 8.2), at the start of each convergence,
 * before the beam's first look; both spaces read anew. First the
 * lake's copies of the houses' own data, below <lake>/data: each
 * dataset trimmed back to the newest snapshot its owner on the run
 * holds (trim.h), so that the run's next save goes onto it as an
 * incremental. The run's own data loses snapshots only to the start's
 * trim, so what the owner no longer holds is what a restore went back
 * from. Then, of each house whose active version, the newest complete
 * one on the run, is a clone of a foundation version the run's copy
 * holds, every version past its line, on a later foundation version,
 * from both spaces whatever the keeps, the latest first, the run's
 * complete ones first, then the lake's copies whose name the run holds
 * no version of. Last, the lake's copy of each version whose
 * shtetl:lakeback is set, which a restore to a save sets (house.h),
 * trimmed as the own data is, and the mark let go. Said and refused as
 * sh_prune is.
 */
int sh_prune_line(struct sh_zfs *z, const char *lake, const char *run,
    FILE *log, struct sh_err *e);

#endif	/* SH_PRUNE_H */
