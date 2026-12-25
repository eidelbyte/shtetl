/*
 * The tests' reader of shtetl facts: DOC parsed by libucl at each call,
 * as the TUI parses it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <ucl.h>

#include "core/facts.h"
#include "core/mem.h"
#include "factread.h"

const char *
fact(const char *doc, const char *path)
{
	static char v[1024];
	struct ucl_parser *p = ucl_parser_new(0);
	const ucl_object_t *o;
	ucl_object_t *top = NULL;
	const char *r = NULL;

	if (doc != NULL && ucl_parser_add_string(p, doc, strlen(doc)) &&
	    (top = ucl_parser_get_object(p)) != NULL &&
	    (o = ucl_object_lookup_path(top, path)) != NULL) {
		if (o->type == UCL_STRING)
			(void) snprintf(v, sizeof (v), "%s",
			    ucl_object_tostring(o));
		else if (o->type == UCL_INT)
			(void) snprintf(v, sizeof (v), "%lld",
			    (long long)ucl_object_toint(o));
		else if (o->type == UCL_BOOLEAN)
			(void) snprintf(v, sizeof (v), "%s",
			    ucl_object_toboolean(o) ? "true" : "false");
		else
			(void) snprintf(v, sizeof (v), "[%u]", o->len);
		r = v;
	}
	if (top != NULL)
		ucl_object_unref(top);
	ucl_parser_free(p);
	return (r);
}

/* O's string at KEY, or NULL. */
static const char *
str(const ucl_object_t *o, const char *key)
{
	return (ucl_object_tostring(ucl_object_lookup(o, key)));
}

const char *
fact_lines(const char *doc)
{
	static char *buf;
	struct ucl_parser *p = ucl_parser_new(0);
	const ucl_object_t *o, *b, *w;
	ucl_object_iter_t it;
	ucl_object_t *top = NULL;
	const char *state, *arg;
	size_t len = 0;
	struct tm tm;
	char at[8];
	time_t t;
	int64_t n;
	FILE *f;

	free(buf);
	buf = NULL;
	if ((f = open_memstream(&buf, &len)) == NULL)
		return ("");
	if (doc == NULL || !ucl_parser_add_string(p, doc, strlen(doc)) ||
	    (top = ucl_parser_get_object(p)) == NULL)
		goto out;
	it = NULL;
	while ((o = ucl_object_iterate(ucl_object_lookup(top,
	    "foundations"), &it, true)) != NULL) {
		state = str(o, "state");
		arg = strcmp(state, "idle") == 0 ? str(o, "version") :
		    strcmp(state, "rolling") == 0 ? str(o, "step") :
		    strcmp(state, "stalled") == 0 ? str(o, "stall") : NULL;
		(void) fprintf(f, "foundation %s %s%s%s\n", str(o, "name"),
		    state, arg != NULL ? " " : "", arg != NULL ? arg : "");
	}
	it = NULL;
	while ((o = ucl_object_iterate(ucl_object_lookup(top, "houses"),
	    &it, true)) != NULL) {
		state = str(o, "state");
		if (strcmp(state, "failed") == 0) {
			(void) fprintf(f, "house %s failed\n", str(o, "name"));
			continue;
		}
		arg = strcmp(state, "held") == 0 ? str(o, "by") :
		    strcmp(state, "active") == 0 ? str(o, "version") :
		    strcmp(state, "stalled") == 0 ? str(o, "stall") :
		    str(o, "step");
		(void) fprintf(f, "house %s %s %s\n", str(o, "name"), state,
		    arg != NULL ? arg : "");
	}
	if ((b = ucl_object_lookup(top, "beam")) == NULL)
		goto out;
	state = str(b, "state");
	if (strcmp(state, "converging") == 0) {
		n = ucl_object_toint(ucl_object_lookup(b, "left"));
		(void) fprintf(f, "beam converging %s, %lld version%s left\n",
		    str(b, "step"), (long long)n, n == 1 ? "" : "s");
		goto out;
	}
	if (strcmp(state, "converged") == 0) {
		(void) fprintf(f, "beam converged\n");
		goto out;
	}
	it = NULL;
	while ((w = ucl_object_iterate(ucl_object_lookup(b, "failing"),
	    &it, true)) != NULL)
		(void) fprintf(f, "beam failing %s\n", ucl_object_tostring(w));
	t = (time_t)ucl_object_toint(ucl_object_lookup(b, "at"));
	(void) strftime(at, sizeof (at), "%H:%M", localtime_r(&t, &tm));
	(void) fprintf(f, "beam %s at %s\n", state, at);
out:
	(void) fclose(f);
	if (top != NULL)
		ucl_object_unref(top);
	ucl_parser_free(p);
	return (buf != NULL ? buf : "");
}

static char *said;

const char *
facts_of(struct sh_foundation *const *f, size_t nf,
    struct sh_house *const *h, size_t nh, const struct sh_beam *b)
{
	static char *buf;
	struct sh_spaces none;
	struct sh_zfs *z;
	struct sh_err e;
	size_t len = 0, slen = 0;
	FILE *o, *s;

	free(buf);
	free(said);
	buf = said = NULL;
	(void) memset(&none, 0, sizeof (none));
	o = sh_memstream(&buf, &len);
	s = sh_memstream(&said, &slen);
	sh_err_init(&e, s, "");
	/* the fake's ZFS, and a crontab with no schedule */
	if (sh_zfs_open(&z, &e) == 0)
		(void) sh_facts(z, &none, f, nf, h, nh, b, NULL, "/dev/null",
		    0, o, &e);
	(void) fclose(o);
	(void) fclose(s);
	return (buf);
}

const char *
facts_said(void)
{
	return (said != NULL ? said : "");
}
