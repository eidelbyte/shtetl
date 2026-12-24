/*
 * The trim (m5-own-line, plan 7.1 and 8.2): a dataset of a house's own
 * data cut back, the snapshots past a mark destroyed and the dataset
 * rolled back. On the run the mark is the house's line (sh_line_later):
 * every snapshot of a house's own data carries shtetl:on, the guid of
 * the foundation snapshot its active version was a clone of when it
 * was taken, and a snapshot is past the line when that guid names a
 * foundation version later than the active version's origin, judged by
 * the createtxg of the run's copy's snapshot with that guid. A guid the
 * run's copy does not hold names an older version, since the run's copy
 * keeps every version from the active one's forward (plan 8.2), and a
 * snapshot with no shtetl:on is on the line. Only a restore, which goes
 * back along the line, leaves snapshots past it. On the lake the mark is
 * the owner on the run: a copy's snapshot its owner no longer holds is
 * past it (prune.h).
 */

#ifndef	SH_TRIM_H
#define	SH_TRIM_H

#include <stddef.h>
#include <stdint.h>

#include "core/err.h"
#include "core/zfs.h"

/*
 * A house's line, read for its active version: the guids and
 * createtxgs of the run's copy's snapshots of the foundation the
 * version is a clone of, and the createtxg of its origin, the line's
 * end.
 */
struct sh_line {
	uint64_t	*sl_guid;
	uint64_t	*sl_txg;
	size_t		sl_n;
	uint64_t	sl_end;
};

/*
 * L read for the house version ACTIVE: 1; 0 where ACTIVE is a clone of
 * nothing, a line with nothing past it; -1 said to E. L is freed with
 * sh_line_free either way.
 */
int sh_line_read(struct sh_zfs *z, const char *active, struct sh_line *l,
    struct sh_err *e);
void sh_line_free(struct sh_line *l);

/*
 * Whether the snapshot SNAP is past the line ARG, a struct sh_line: 1,
 * 0, or -1 said to E. Z is the trim's.
 */
int sh_line_later(struct sh_zfs *z, void *arg, const char *snap,
    struct sh_err *e);

/*
 * Whether the snapshot SNAP is past the trim's mark, as LATER tells,
 * with ARG: 1, 0, or -1 said to E.
 */
typedef int sh_trim_later(struct sh_zfs *z, void *arg, const char *snap,
    struct sh_err *e);

/*
 * DS trimmed back to the mark LATER tells, with ARG. Where DS's own
 * shtetl:trim names one of its snapshots, which a trim cut short
 * leaves, DS goes to that one, and is rolled back to it even with
 * nothing newer left. Otherwise,
 * where a snapshot past the mark follows one before it, DS goes to the
 * newest snapshot before the first one past it, whose guid is first set
 * in DS's shtetl:trim. Every snapshot newer than that one is destroyed,
 * newest first, then DS is rolled back to it and shtetl:trim let go.
 * Where nothing is past the mark, nothing is done, so that what a
 * running jail wrote is kept. 0, or -1 said to E, the marker left for
 * the next trim.
 */
int sh_trim(struct sh_zfs *z, const char *ds, sh_trim_later *later,
    void *arg, struct sh_err *e);

/*
 * The snapshot of DS that sh_trim, with LATER and ARG, would go to, the
 * name after its @, into TO, LEN bytes, nothing done: 1; 0 where the
 * trim would do nothing; -1 said to E (m5-nest, Q-N2 (c1)).
 */
int sh_trim_to(struct sh_zfs *z, const char *ds, sh_trim_later *later,
    void *arg, char *to, size_t len, struct sh_err *e);

#endif	/* SH_TRIM_H */
