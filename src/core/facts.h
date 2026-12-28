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
#include "core/zfs.h"

/*
 * The facts written to OUT, what shtetl status says and what pages 1,
 * 2 and 3 of shtetl-tui show besides (t-facts-houses, t-facts-recipes,
 * t-facts-resources), keyed:
 *
 *	spaces		each space found, its root, by its name
 *	outer		true in outer space, OUTER
 *	foundations	each foundation status shows, in its order: name,
 *			state; version, its newest, and made, its
 *			creation; step, rolling; stall, stalled;
 *			schedule, each schedule of it in the crontab
 *			CRONTAB, as written (crontab.h)
 *	houses		each house, in its order: name, kind, state as
 *			status words it; version, its active one; step,
 *			in an act; stall, its shtetl:stall; by, the house
 *			it is held by; queued, the versions waiting for it,
 *			read from CONFIG, where it is not NULL. Then, but
 *			of a failed house: frozen; foundation and on,
 *			what its active version is a clone of; booted, the
 *			version of a system the host runs; jail, true
 *			where a jail of its name runs; made, its active
 *			version's; versions, each with its name, made,
 *			snapshots, and run and lake, true where it is;
 *			saves, those it can go back to (sh_house_saves);
 *			left, the snapshots the lake lacks, none with no
 *			lake (house.h, sh_house_kept); sees, what its jail
 *			sees, each with dataset, its name, house, data,
 *			at, in and ro (sh_house_sees);
 *			layers, its recipe's files, nearest last, read
 *			from CONFIG as it is now
 *	repositories	each recipe repository shtetl.conf names, in its
 *			order: name, remote, and cloned, true where it is
 *			in CONFIG
 *	recipes		each recipe file of CONFIG, by kind, the top's
 *			first and then each repository's, by name: name,
 *			kind, recipe as shtetl show takes it, in, the
 *			repository it is in, made, true where the house
 *			or foundation of its name and kind is listed, and
 *			layers, as a house's are, none where it is
 *			refused, as a recipe in two places is (t-graph)
 *	pools		the pools the spaces are on, each once, in the
 *			order of the first space on it: name, health,
 *			size, allocated and free, in bytes, spaces, the
 *			names of those on it, and vdevs, its top-level
 *			vdevs, each with type and disks, their paths
 *			(zfs.h, sh_zpool_of)
 *	datasets	each filesystem of each space, in the spaces'
 *			order, each before those below it: name, space,
 *			used, available and referenced, in bytes, and
 *			house, its shtetl:house, set there or inherited
 *	beam		B's, where there is one: state converging, its
 *			step and left, the versions left; converged; or
 *			retrying, its failing, why each, and at, the time
 *			it tries again, in seconds since the epoch
 *
 * Layers, repositories and recipes are written only where CONFIG's
 * shtetl.conf is read; its refusal is said once, "recipes: why". A time
 * is in seconds since the epoch. A key with nothing to say is left
 * out, a list with nothing in it too. A fact that cannot be read
 * is said to E and the rest written: 1; else 0. Z reads ZFS.
 */
int sh_facts(struct sh_zfs *z, const struct sh_spaces *sp,
    struct sh_foundation *const *f, size_t nf, struct sh_house *const *h,
    size_t nh, const struct sh_beam *b, const char *config,
    const char *crontab, int outer, FILE *out, struct sh_err *e);

#endif	/* SH_FACTS_H */
