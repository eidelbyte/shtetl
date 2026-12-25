/*
 * The crontab's schedules, src/core/crontab.c: family FA of
 * tests/MATRIX.md, FA10 to FA14.
 */

#include "check.h"
#include "core/crontab.h"

static struct cap c;
static char told[4096];

static int
is(const char *a, const char *b)
{
	return (a != NULL && strcmp(a, b) == 0);
}

/* Each schedule told, "F: WHEN" a line. */
static void
tell(void *arg, const char *f, const char *when)
{
	size_t n = strlen(told);

	(void) arg;
	(void) snprintf(told + n, sizeof (told) - n, "%s: %s\n", f, when);
}

/* The schedules of a crontab holding TEXT: 0, or -1. */
static int
read_tab(const char *text)
{
	told[0] = '\0';
	return (sh_crontab_read(scratch_write("crontab", text), tell, NULL,
	    &c.c_err));
}

int
main(void)
{
	cap_open(&c);

	/*
	 * FA10: five fields, the user, the command by its path or bare;
	 * the fields drawn together by one blank, in the file's order,
	 * two of one foundation both; FA11: an @ word alone
	 */
	CHECK(read_tab("0   3   *   *   0   root   /usr/local/sbin/shtetl "
	    "roll generic --scheduled\n"
	    "@daily\troot\tshtetl roll box --scheduled\n"
	    "30 4 * * 1-5 root shtetl roll generic --scheduled") == 0 &&
	    is(told, "generic: 0 3 * * 0\nbox: @daily\n"
	    "generic: 30 4 * * 1-5\n") && is(cap_text(&c), ""));

	/* FA12: cron's options before the command, in either order */
	CHECK(read_tab("@weekly root -n -q shtetl roll a --scheduled\n"
	    "1 2 3 4 5 root -q shtetl roll b --scheduled\n") == 0 &&
	    is(told, "a: @weekly\nb: 1 2 3 4 5\n"));

	/*
	 * FA13: no schedule: a blank line; a comment, its # against the
	 * first field; settings, NAME=VALUE and NAME =VALUE, whose words
	 * would read as an entry's; a roll by hand; a word after; another
	 * program; roll's place taken; a field short; no user; a line whose
	 * first thirteen words would read as one, more after them
	 */
	CHECK(read_tab("\n   \n"
	    "  #0 3 * * 0 root shtetl roll a --scheduled\n"
	    "X=1 2 3 4 5 root shtetl roll a --scheduled\n"
	    "X =2 3 4 5 root shtetl roll a --scheduled\n"
	    "0 3 * * 0 root shtetl roll a\n"
	    "0 3 * * 0 root shtetl roll a --scheduled now\n"
	    "0 3 * * 0 root /usr/local/sbin/notshtetl roll a --scheduled\n"
	    "0 3 * * 0 root shtetl pkg a --scheduled\n"
	    "0 3 * * root shtetl roll a --scheduled\n"
	    "@daily shtetl roll a --scheduled\n"
	    "0 3 * * 0 root -n -q -n shtetl roll a --scheduled x\n") == 0 &&
	    is(told, ""));

	/* FA14: a crontab that is not there: said, -1 */
	CHECK(sh_crontab_read(scratch_path("nope"), tell, NULL,
	    &c.c_err) == -1 && strstr(cap_text(&c), "/nope: No such file or "
	    "directory\n") != NULL);

	cap_close(&c);
	return (0);
}
