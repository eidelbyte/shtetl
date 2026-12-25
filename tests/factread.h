/*
 * The tests' reader of shtetl facts (sprint 2, family FA): a value of
 * the document by its path, so that no test parses the JSON itself.
 */

#ifndef	FACTREAD_H
#define	FACTREAD_H

#include <stddef.h>

#include "core/beam.h"
#include "core/foundation.h"
#include "core/house.h"

/*
 * The value at PATH in the facts document DOC, by libucl's path
 * lookup ("houses.1.state"): a string's text, a number's digits, a
 * boolean's true or false, an array's or an object's count of
 * elements as "[N]", or NULL where
 * PATH holds nothing or DOC is no document. Valid until the next call.
 */
const char *fact(const char *doc, const char *path);

/*
 * The lines of shtetl status that DOC's foundations, houses and beam
 * make, worded again here from the facts alone, the spaces' and the
 * queues' left out: a test's status() and its facts agree when the two
 * are the same. Valid until the next call; "" where DOC is no
 * document.
 */
const char *fact_lines(const char *doc);

/*
 * The facts of the foundations F, the houses H and the beam B, NULL
 * for none, as sh_facts writes them with no space and no queue: a
 * document valid until the next call.
 */
const char *facts_of(struct sh_foundation *const *f, size_t nf,
    struct sh_house *const *h, size_t nh, const struct sh_beam *b);

/*
 * What the last facts_of was told of a fact it could not read, each a
 * line as the daemon says it; "" for nothing. Valid until the next
 * facts_of.
 */
const char *facts_said(void);

#endif	/* FACTREAD_H */
