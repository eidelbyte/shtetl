/*
 * The host of the tests: src/core/host.h faked as tests/bin's programs
 * are (tests/bin/make says how): each act a line of $FAKE_LOG, "host
 * WHAT ARGS", in the order made, whatever process makes it; the one
 * $FAKE_FAIL names refused after its line, "hostfake: WHAT failed as
 * asked". The dataset at / is $FAKE_ROOT, or / is not ZFS's where it is
 * unset. The fake's memory disk is md0, every time; a jail runs where
 * tests/bin/jail keeps it, a file of its name in $FAKE_LOG.jails, as
 * tests/bin/jls reads it; nothing of the host is touched.
 */

#include <sys/stat.h>

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/err.h"
#include "core/host.h"

/* WHAT logged with ARG, and refused where $FAKE_FAIL names it: 0, -1. */
static int
act(const char *what, const char *arg, struct sh_err *e)
{
	const char *log = getenv("FAKE_LOG"), *fail = getenv("FAKE_FAIL");
	FILE *f;

	if ((f = fopen(log != NULL ? log : "/dev/null", "a")) != NULL) {
		(void) fprintf(f, "host %s%s%s\n", what, *arg != '\0' ? " " :
		    "", arg);
		(void) fclose(f);
	}
	if (fail == NULL || strcmp(fail, what) != 0)
		return (0);
	sh_errf(e, "hostfake: %s failed as asked", what);
	return (-1);
}

int
sh_host_root(char *ds, size_t len, struct sh_err *e)
{
	const char *root = getenv("FAKE_ROOT");

	(void) e;
	if (root == NULL)
		return (1);
	(void) snprintf(ds, len, "%s", root);
	return (0);
}

int
sh_host_md(uint64_t bytes, int *unit, struct sh_err *e)
{
	char arg[32];

	(void) snprintf(arg, sizeof (arg), "%" PRIu64, bytes);
	if (act("md", arg, e) != 0)
		return (-1);
	*unit = 0;
	return (0);
}

int
sh_host_unmd(int unit, struct sh_err *e)
{
	char arg[32];

	(void) snprintf(arg, sizeof (arg), "%d", unit);
	return (act("unmd", arg, e));
}

int
sh_host_reroot(const char *ds, struct sh_err *e)
{
	return (act("reroot", ds, e));
}

int
sh_host_reboot(struct sh_err *e)
{
	return (act("reboot", "", e));
}

int
sh_host_jail(const char *name)
{
	const char *log = getenv("FAKE_LOG");
	struct stat st;
	char path[1024];

	(void) snprintf(path, sizeof (path), "%s.jails/%s",
	    log != NULL ? log : "/dev/null", name);
	return (stat(path, &st) == 0);
}
