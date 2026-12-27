/*
 * The host of the tests: src/core/host.h faked as tests/bin's programs
 * are (tests/bin/make says how): each act a line of $FAKE_LOG, "host
 * WHAT ARGS", in the order made, whatever process makes it; the one
 * $FAKE_FAIL names refused after its line, "hostfake: WHAT failed as
 * asked". The dataset at / is $FAKE_ROOT, or / is not ZFS's where it is
 * unset. The fake's memory disk is md0, every time; a jail runs where
 * tests/bin/jail keeps it, a file of its name in $FAKE_LOG.jails, as
 * tests/bin/jls reads it; nothing of the host is touched. The firmware
 * is the directory $FAKE_EFI, no UEFI where it is unset: a variable a
 * file of its name, the loader started LoaderPath's text, the partition
 * the directory esp, always mounted, and a file's device path its name.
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

/* The firmware's file NAME, until the next call. */
static const char *
efi(const char *name)
{
	static char path[1100];

	(void) snprintf(path, sizeof (path), "%s/%s", getenv("FAKE_EFI"),
	    name);
	return (path);
}

int
sh_host_efi_get(const char *name, void *buf, size_t *len, struct sh_err *e)
{
	FILE *f;

	(void) e;
	if ((f = fopen(efi(name), "r")) == NULL)
		return (1);
	*len = fread(buf, 1, *len, f);
	(void) fclose(f);
	return (0);
}

int
sh_host_efi_set(const char *name, const void *buf, size_t len,
    struct sh_err *e)
{
	FILE *f;

	if (act(name, "", e) != 0)
		return (-1);
	if ((f = fopen(efi(name), "w")) == NULL) {
		sh_errf(e, "hostfake: %s not written", name);
		return (-1);
	}
	(void) fwrite(buf, 1, len, f);
	(void) fclose(f);
	return (0);
}

int
sh_host_esp(struct sh_esp *p, struct sh_err *e)
{
	size_t len = sizeof (p->es_file) - 1;

	(void) memset(p, 0, sizeof (*p));
	if (getenv("FAKE_EFI") == NULL)
		return (1);
	if (act("esp", "", e) != 0)
		return (-1);
	(void) snprintf(p->es_at, sizeof (p->es_at), "%s", efi("esp"));
	return (sh_host_efi_get("LoaderPath", p->es_file, &len, e));
}

void
sh_host_esp_done(const struct sh_esp *p, struct sh_err *e)
{
	(void) p;
	(void) act("unesp", "", e);
}

int
sh_host_efi_path(const struct sh_esp *p, const char *file, void *buf,
    size_t *len, struct sh_err *e)
{
	(void) p;
	(void) e;
	*len = strlen(file);
	(void) memcpy(buf, file, *len);
	return (0);
}
