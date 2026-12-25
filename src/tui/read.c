/*
 * The facts read: shtetl facts' document parsed by libucl and copied
 * into the TUI's own structures, so that nothing past this file knows
 * the format. Every field is a string, "" where the document has none,
 * so that a daemon older than the TUI leaves a blank, not a NULL.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ucl.h>

#include "core/mem.h"
#include "tui/tui.h"

/* O's string at KEY, copied, or "". */
static char *
str(const ucl_object_t *o, const char *key)
{
	const char *s = ucl_object_tostring(ucl_object_lookup(o, key));

	return (sh_strdup(s != NULL ? s : ""));
}

/* O's array at KEY, its length in *NP: 0 where there is none. */
static const ucl_object_t *
array(const ucl_object_t *o, const char *key, size_t *np)
{
	const ucl_object_t *a = ucl_object_lookup(o, key);

	*np = a != NULL && ucl_object_type(a) == UCL_ARRAY ? a->len : 0;
	return (a);
}

int
tv_read(const char *doc, struct tv_facts *f, char *err, size_t errlen)
{
	const ucl_object_t *a, *o;
	struct ucl_parser *p;
	const char *b;
	ucl_object_t *top = NULL;
	size_t i, n;
	int rc = -1;

	(void) memset(f, 0, sizeof (*f));
	if ((p = ucl_parser_new(0)) == NULL)
		sh_nomem();
	if (!ucl_parser_add_string(p, doc, strlen(doc))) {
		(void) snprintf(err, errlen, "facts: %s",
		    ucl_parser_get_error(p));
		goto out;
	}
	top = ucl_parser_get_object(p);
	if (ucl_object_type(top) != UCL_OBJECT) {
		(void) snprintf(err, errlen, "facts: not a document");
		goto out;
	}
	a = array(top, "foundations", &n);
	f->t_found = sh_calloc(n + 1, sizeof (*f->t_found));
	for (i = 0; i < n; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		f->t_found[i].f_name = str(o, "name");
		f->t_found[i].f_state = str(o, "state");
		f->t_found[i].f_step = str(o, "step");
	}
	f->t_nfound = n;
	a = array(top, "houses", &n);
	f->t_house = sh_calloc(n + 1, sizeof (*f->t_house));
	for (i = 0; i < n; i++) {
		o = ucl_array_find_index(a, (unsigned int)i);
		f->t_house[i].h_name = str(o, "name");
		f->t_house[i].h_kind = str(o, "kind");
		f->t_house[i].h_state = str(o, "state");
		f->t_house[i].h_step = str(o, "step");
		f->t_house[i].h_stall = str(o, "stall");
		f->t_house[i].h_by = str(o, "by");
		(void) array(o, "queued", &f->t_house[i].h_nqueued);
	}
	f->t_nhouse = n;
	b = ucl_object_tostring(ucl_object_lookup_path(top, "beam.state"));
	(void) snprintf(f->t_beam, sizeof (f->t_beam), "%s",
	    b != NULL ? b : "");
	rc = 0;
out:
	if (top != NULL)
		ucl_object_unref(top);
	ucl_parser_free(p);
	return (rc);
}

void
tv_facts_free(struct tv_facts *f)
{
	size_t i;

	for (i = 0; i < f->t_nfound; i++) {
		free(f->t_found[i].f_name);
		free(f->t_found[i].f_state);
		free(f->t_found[i].f_step);
	}
	for (i = 0; i < f->t_nhouse; i++) {
		free(f->t_house[i].h_name);
		free(f->t_house[i].h_kind);
		free(f->t_house[i].h_state);
		free(f->t_house[i].h_step);
		free(f->t_house[i].h_stall);
		free(f->t_house[i].h_by);
	}
	free(f->t_found);
	free(f->t_house);
	(void) memset(f, 0, sizeof (*f));
}
