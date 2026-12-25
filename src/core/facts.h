/*
 * shtetl facts (sprint 2, plan 3, Q-T1): what the daemon knows, as
 * one JSON document that libucl writes, for a program to read with
 * libucl and never to parse from status's text.
 */

#ifndef	SH_FACTS_H
#define	SH_FACTS_H

#include <stddef.h>
#include <stdio.h>

#include "core/beam.h"
#include "core/err.h"
#include "core/foundation.h"
#include "core/house.h"
#include "core/spaces.h"

/*
 * The facts written to OUT, what shtetl status says, keyed:
 *
 *	spaces		each space found, its root, by its name
 *	foundations	each foundation status shows, in its order: name,
 *			state; version, its newest; step, rolling; stall,
 *			stalled
 *	houses		each house, in its order: name, kind, state as
 *			status words it; version, its active one; step,
 *			in an act; stall, its shtetl:stall; by, the house
 *			it is held by; queued, the versions waiting for it,
 *			read from CONFIG, where it is not NULL
 *	beam		B's, where there is one: state converging, its
 *			step and left, the versions left; converged; or
 *			retrying, its failing, why each, and at, the time
 *			it tries again, in seconds since the epoch
 *
 * A key with nothing to say is left out. A queue that cannot be read
 * is said to E and the rest written: 1; else 0.
 */
int sh_facts(const struct sh_spaces *sp, struct sh_foundation *const *f,
    size_t nf, struct sh_house *const *h, size_t nh, const struct sh_beam *b,
    const char *config, FILE *out, struct sh_err *e);

#endif	/* SH_FACTS_H */
