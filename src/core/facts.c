/*
 * shtetl facts: the daemon's state as one JSON document, built as a
 * libucl object and emitted whole. With the parse, the one module that
 * knows the format.
 */

#include <stdlib.h>
#include <string.h>

#include <ucl.h>

#include "core/facts.h"
#include "core/mem.h"
#include "core/roll.h"
#include "core/schema.h"

/* S at KEY in O, where there is an S. */
static void
put(ucl_object_t *o, const char *key, const char *s)
{
	if (s != NULL)
		(void) ucl_object_insert_key(o, ucl_object_fromstring(s), key,
		    0, false);
}

/* X at KEY in O. */
static void
add(ucl_object_t *o, const char *key, ucl_object_t *x)
{
	(void) ucl_object_insert_key(o, x, key, 0, false);
}

static ucl_object_t *
foundation(const struct sh_foundation *f)
{
	ucl_object_t *o = ucl_object_typed_new(UCL_OBJECT);

	put(o, "name", f->f_name);
	put(o, "state", sh_fstates[f->f_state]);
	put(o, "version", f->f_newest);
	if (f->f_state == SH_F_ROLLING)
		put(o, "step", sh_roll_step(f->f_roll));
	if (f->f_state == SH_F_STALLED)
		put(o, "stall", f->f_stall);
	return (o);
}

/* H's, with its queue read from CONFIG where it is not NULL: -1. */
static ucl_object_t *
house(const struct sh_house *h, const char *config, int *rc,
    struct sh_err *e)
{
	ucl_object_t *o = ucl_object_typed_new(UCL_OBJECT), *q;
	const char *step;
	char **v;
	size_t i, n;

	put(o, "name", h->h_name);
	put(o, "kind", sh_kind_name(h->h_kind));
	put(o, "state", sh_house_state(h, &step));
	if (h->h_active != NULL)
		put(o, "version", strrchr(h->h_active, '/') + 1);
	put(o, "step", step);
	put(o, "stall", h->h_stall);
	if (h->h_state == SH_H_HELD)
		put(o, "by", h->h_hold->h_name);
	if (config == NULL)
		return (o);
	if (sh_house_queue(h, config, &v, &n, e) != 0)
		*rc = 1;
	q = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < n; i++) {
		(void) ucl_array_append(q, ucl_object_fromstring(v[i]));
		free(v[i]);
	}
	free(v);
	if (n > 0)
		add(o, "queued", q);
	else
		ucl_object_unref(q);
	return (o);
}

static ucl_object_t *
beam(const struct sh_beam *b)
{
	ucl_object_t *o = ucl_object_typed_new(UCL_OBJECT), *w;
	struct sh_bstate s;
	size_t i;

	sh_beam_state(b, &s);
	if (s.bs_busy) {
		put(o, "state", "converging");
		put(o, "step", s.bs_step);
		add(o, "left", ucl_object_fromint((int64_t)s.bs_left));
	} else if (s.bs_nwhy == 0) {
		put(o, "state", "converged");
	} else {
		put(o, "state", "retrying");
		w = ucl_object_typed_new(UCL_ARRAY);
		for (i = 0; i < s.bs_nwhy; i++)
			(void) ucl_array_append(w,
			    ucl_object_fromstring(s.bs_why[i]));
		add(o, "failing", w);
		add(o, "at", ucl_object_fromint((int64_t)s.bs_due));
	}
	return (o);
}

int
sh_facts(const struct sh_spaces *sp, struct sh_foundation *const *f,
    size_t nf, struct sh_house *const *h, size_t nh, const struct sh_beam *b,
    const char *config, FILE *out, struct sh_err *e)
{
	ucl_object_t *top = ucl_object_typed_new(UCL_OBJECT), *o;
	unsigned char *doc;
	size_t i;
	int rc = 0;

	o = ucl_object_typed_new(UCL_OBJECT);
	for (i = 0; i < SH_SP_N; i++)
		put(o, sh_space_name((enum sh_space)i), sp->ss_root[i]);
	add(top, "spaces", o);
	o = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < nf; i++) {
		/* as status: a first roll that failed leaves no version */
		if (f[i]->f_state != SH_F_IDLE || f[i]->f_newest != NULL)
			(void) ucl_array_append(o, foundation(f[i]));
	}
	add(top, "foundations", o);
	o = ucl_object_typed_new(UCL_ARRAY);
	for (i = 0; i < nh; i++)
		(void) ucl_array_append(o, house(h[i], config, &rc, e));
	add(top, "houses", o);
	if (b != NULL)
		add(top, "beam", beam(b));
	if ((doc = ucl_object_emit(top, UCL_EMIT_JSON)) == NULL)
		sh_nomem();
	(void) fprintf(out, "%s\n", doc);
	free(doc);
	ucl_object_unref(top);
	return (rc);
}
