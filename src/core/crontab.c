/*
 * The crontab's schedules, read as cron reads /etc/crontab
 * (crontab.h).
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/crontab.h"
#include "core/err.h"

/*
 * More words than a schedule's line has: five fields, the user, both
 * options and the command's four.
 */
#define	WORDS	13

/* LINE's words, each cut in place, into W: WORDS where it has more. */
static size_t
words(char *line, char **w)
{
	size_t n = 0;

	for (line += strspn(line, " \t\n"); *line != '\0' && n < WORDS;
	    line += strspn(line, " \t\n")) {
		w[n++] = line;
		line += strcspn(line, " \t\n");
		if (*line != '\0')
			*line++ = '\0';
	}
	return (n);
}

/* LINE's schedule, if it is one: FN told. */
static void
schedule(char *line, void (*fn)(void *, const char *, const char *),
    void *arg)
{
	const char *cmd;
	char *w[WORDS], *p;
	size_t i, k, n, len;

	/* cron's setting, NAME = VALUE, which it reads before an entry */
	p = line + strspn(line, " \t");
	p += strcspn(p, " \t=");
	if (p[strspn(p, " \t")] == '=' || (n = words(line, w)) == 0 ||
	    n == WORDS || *w[0] == '#')
		return;
	k = *w[0] == '@' ? 1 : 5;
	for (i = k + 1; i < n && (strcmp(w[i], "-n") == 0 ||
	    strcmp(w[i], "-q") == 0); i++)
		;
	if (n != i + 4 || strcmp(w[i + 1], "roll") != 0 ||
	    strcmp(w[i + 3], "--scheduled") != 0)
		return;
	cmd = strrchr(w[i], '/');
	if (strcmp(cmd != NULL ? cmd + 1 : w[i], "shtetl") != 0)
		return;
	/* the fields drawn together, each word no further on than it was */
	for (p = w[0] + strlen(w[0]), i = 1; i < k; i++) {
		*p++ = ' ';
		len = strlen(w[i]);
		(void) memmove(p, w[i], len + 1);
		p += len;
	}
	fn(arg, w[n - 2], w[0]);
}

int
sh_crontab_read(const char *file,
    void (*fn)(void *arg, const char *f, const char *when), void *arg,
    struct sh_err *e)
{
	char *line = NULL;
	size_t cap = 0;
	FILE *f;
	int r = 0;

	if ((f = fopen(file, "r")) == NULL) {
		sh_errf(e, "%s: %s", file, strerror(errno));
		return (-1);
	}
	while (getline(&line, &cap, f) > 0)
		schedule(line, fn, arg);
	if (ferror(f)) {
		sh_errf(e, "%s: %s", file, strerror(errno));
		r = -1;
	}
	free(line);
	(void) fclose(f);
	return (r);
}
