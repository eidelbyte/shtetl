/*
 * The loader a system boots with: see src/core/loader.h. A boot entry
 * and BootOrder are the UEFI specification's (3.1.3, 3.3), their
 * numbers little-endian.
 */

#include <sys/stat.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "core/err.h"
#include "core/host.h"
#include "core/loader.h"
#include "core/mem.h"

#define	DIR	"/EFI/shtetl"
#define	NBOOT	0x100			/* the entries looked at */

static const char *const slots[] = { DIR "/a.efi", DIR "/b.efi" };

/* The file PATH whole into *BUF, the caller's to free, and *LEN. */
static int
slurp(const char *path, char **buf, size_t *len, struct sh_err *e)
{
	struct stat st;
	FILE *f;
	int r = -1;

	*buf = NULL;
	if ((f = fopen(path, "r")) == NULL || fstat(fileno(f), &st) != 0)
		goto out;
	*len = (size_t)st.st_size;
	*buf = sh_calloc(1, *len + 1);
	if (fread(*buf, 1, *len, f) == *len)
		r = 0;
out:
	if (r != 0)
		sh_errf(e, "%s: %s", path, strerror(errno));
	if (f != NULL)
		(void) fclose(f);
	return (r);
}

/* BUF written to the file PATH, and on the disk. */
static int
spit(const char *path, const char *buf, size_t len, struct sh_err *e)
{
	FILE *f;
	int r = -1;

	if ((f = fopen(path, "w")) != NULL &&
	    fwrite(buf, 1, len, f) == len && fflush(f) == 0 &&
	    fsync(fileno(f)) == 0)
		r = 0;
	if (r != 0)
		sh_errf(e, "%s: %s", path, strerror(errno));
	if (f != NULL)
		(void) fclose(f);
	return (r);
}

/* The slot the machine was started from, or -1; FAT folds case. */
static int
started(const struct sh_esp *p)
{
	int i;

	for (i = 0; i < 2; i++) {
		if (strcasecmp(p->es_file, slots[i]) == 0)
			return (i);
	}
	return (-1);
}

/*
 * The boot entry of slot I on P into *N: the one that holds it, or the
 * first number free, written: active, "shtetl a" or "shtetl b".
 */
static int
entry(const struct sh_esp *p, int i, unsigned *n, struct sh_err *e)
{
	char name[16], text[] = "shtetl a";
	uint8_t opt[SH_EFI_MAX], was[SH_EFI_MAX];
	size_t at = 6 + 2 * sizeof (text), len, dlen, k;
	unsigned b, hole = NBOOT;
	int r;

	(void) memset(opt, 0, at);
	opt[0] = 1;			/* LOAD_OPTION_ACTIVE */
	text[7] = (char)(text[7] + i);
	for (k = 0; k < sizeof (text); k++)
		opt[6 + 2 * k] = (uint8_t)text[k];
	dlen = sizeof (opt) - at;
	if (sh_host_efi_path(p, slots[i], opt + at, &dlen, e) != 0)
		return (-1);
	opt[4] = dlen & 0xff;
	opt[5] = (uint8_t)(dlen >> 8);
	for (b = 0; b < NBOOT; b++) {
		(void) snprintf(name, sizeof (name), "Boot%04X", b);
		len = sizeof (was);
		if ((r = sh_host_efi_get(name, was, &len, e)) < 0)
			return (-1);
		if (r == 1 && hole == NBOOT)
			hole = b;
		/* a firmware may add to the end of an entry */
		if (r == 0 && len >= at + dlen &&
		    memcmp(was, opt, at + dlen) == 0) {
			*n = b;
			return (0);
		}
	}
	if (hole == NBOOT) {
		sh_errf(e, "no boot entry free");
		return (-1);
	}
	*n = hole;
	(void) snprintf(name, sizeof (name), "Boot%04X", hole);
	return (sh_host_efi_set(name, opt, at + dlen, e));
}

/*
 * The entry N in BootOrder: the first with FIRST, else the last where
 * it is not there, since a firmware may drop an entry no order names.
 */
static int
order(unsigned n, int first, struct sh_err *e)
{
	uint8_t was[SH_EFI_MAX], to[SH_EFI_MAX + 2];
	uint8_t num[2] = { n & 0xff, (uint8_t)(n >> 8) };
	size_t len = sizeof (was), i, k = first ? 2 : 0;
	int r;

	if ((r = sh_host_efi_get("BootOrder", was, &len, e)) < 0)
		return (-1);
	if (r == 1)
		len = 0;
	for (i = 0; i + 1 < len; i += 2) {
		if (memcmp(was + i, num, 2) != 0) {
			(void) memcpy(to + k, was + i, 2);
			k += 2;
		} else if (!first || i == 0) {
			return (0);
		}
	}
	(void) memcpy(to + (first ? 0 : k), num, 2);
	return (sh_host_efi_set("BootOrder", to, first ? k : k + 2, e));
}

/* PATH's directory on the partition, there or made. */
static int
dir(const char *path, struct sh_err *e)
{
	if (mkdir(path, 0755) == 0 || errno == EEXIST)
		return (0);
	sh_errf(e, "%s: %s", path, strerror(errno));
	return (-1);
}

/* Whether P's loader, the one started, is the LEN bytes of BUF. */
static int
same(const struct sh_esp *p, const char *buf, size_t len, struct sh_err *e)
{
	char path[2048], *was;
	size_t n;
	int r;

	(void) snprintf(path, sizeof (path), "%s%s", p->es_at, p->es_file);
	if ((r = slurp(path, &was, &n, e)) == 0)
		r = n == len && memcmp(was, buf, n) == 0;
	free(was);
	return (r);
}

int
sh_loader_stage(const char *file, struct sh_err *e)
{
	char path[2048], *buf = NULL;
	struct sh_esp p;
	uint8_t num[2];
	unsigned n;
	size_t len;
	int i, r;

	if ((r = sh_host_esp(&p, e)) != 0)
		return (r < 0 ? -1 : 0);
	if ((r = slurp(file, &buf, &len, e)) != 0 ||
	    (r = same(&p, buf, len, e)) != 0) {
		r = r < 0 ? -1 : 0;
		goto out;
	}
	r = -1;
	i = started(&p) == 0;
	(void) snprintf(path, sizeof (path), "%s/EFI", p.es_at);
	if (dir(path, e) != 0)
		goto out;
	(void) snprintf(path, sizeof (path), "%s" DIR, p.es_at);
	if (dir(path, e) != 0)
		goto out;
	(void) snprintf(path, sizeof (path), "%s%s", p.es_at, slots[i]);
	if (spit(path, buf, len, e) != 0 || entry(&p, i, &n, e) != 0 ||
	    order(n, 0, e) != 0)
		goto out;
	num[0] = n & 0xff;
	num[1] = (uint8_t)(n >> 8);
	r = sh_host_efi_set("BootNext", num, 2, e);
out:
	free(buf);
	sh_host_esp_done(&p, e);
	return (r);
}

int
sh_loader_up(const char *file, struct sh_err *e)
{
	char *buf = NULL;
	struct sh_esp p;
	unsigned n;
	size_t len;
	int i, r;

	if ((r = sh_host_esp(&p, e)) != 0)
		return (r < 0 ? -1 : 0);
	r = -1;
	if ((i = started(&p)) >= 0 &&
	    (entry(&p, i, &n, e) != 0 || order(n, 1, e) != 0))
		goto out;
	if (slurp(file, &buf, &len, e) == 0 &&
	    (r = same(&p, buf, len, e)) >= 0)
		r = !r;
out:
	free(buf);
	sh_host_esp_done(&p, e);
	return (r);
}
