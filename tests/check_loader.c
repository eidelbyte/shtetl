/*
 * The loader a system boots with, src/core/loader.c: family LD of
 * tests/MATRIX.md, over the fake host's firmware (hostfake.c), the
 * scratch directory efi: its variables files, its partition efi/esp.
 * The machine's own loader is /EFI/freebsd/loader.efi, "old", entry 0;
 * a system's is the scratch file new, "new".
 */

#include "check.h"
#include "core/loader.h"

#define	OWN	"/EFI/freebsd/loader.efi"
#define	A	"/EFI/shtetl/a.efi"
#define	B	"/EFI/shtetl/b.efi"

static struct cap c;

/* The scratch file NAME holds the LEN bytes of WANT. */
static int
holds(const char *name, const char *want, size_t len)
{
	char buf[8192];
	size_t n = 0;
	FILE *f;

	if ((f = fopen(scratch_path(name), "r")) == NULL)
		return (0);
	n = fread(buf, 1, sizeof (buf), f);
	(void) fclose(f);
	return (n == len && memcmp(buf, want, len) == 0);
}

static void
put(const char *name, const char *data, size_t len)
{
	FILE *f;

	CHECK((f = fopen(scratch_write(name, ""), "w")) != NULL);
	CHECK(fwrite(data, 1, len, f) == len && fclose(f) == 0);
}

static int
there(const char *name)
{
	return (access(scratch_path(name), F_OK) == 0);
}

/* The host's acts since the last call hold S. */
static int
logged(const char *s)
{
	char buf[4096];
	size_t n = 0;
	FILE *f;

	if ((f = fopen(scratch_path("fake.log"), "r")) != NULL) {
		n = fread(buf, 1, sizeof (buf) - 1, f);
		(void) fclose(f);
	}
	buf[n] = '\0';
	return (strstr(buf, s) != NULL);
}

/* A machine started from FILE, its order entry 0 and entry 5. */
static void
machine(const char *file)
{
	char cmd[1200];

	(void) snprintf(cmd, sizeof (cmd), "rm -rf '%s'", scratch_path("efi"));
	CHECK(system(cmd) == 0);
	(void) unlink(scratch_path("fake.log"));
	(void) scratch_write("efi/esp" OWN, "old");
	(void) scratch_write("efi/LoaderPath", file);
	put("efi/Boot0000", "own", 3);
	put("efi/Boot0005", "usb", 3);
	put("efi/BootOrder", "\0\0\5\0", 4);
	(void) scratch_write("new", "new");
	cap_reset(&c);
}

static int
stage(void)
{
	char file[2048];

	(void) snprintf(file, sizeof (file), "%s", scratch_path("new"));
	return (sh_loader_stage(file, &c.c_err));
}

static int
up(void)
{
	char file[2048];

	(void) snprintf(file, sizeof (file), "%s", scratch_path("new"));
	return (sh_loader_up(file, &c.c_err));
}

/* slot a's and b's entries: active, 17 bytes of path, the name, it */
#define	WIDE(x)	"s\0h\0t\0e\0t\0l\0 \0" x "\0\0\0"
#define	HEAD	"\1\0\0\0\21\0"
#define	ENTA	HEAD WIDE("a") A
#define	ENTB	HEAD WIDE("b") B
#define	ENTLEN	(sizeof (ENTA) - 1)

int
main(void)
{
	char name[32];
	int i;

	cap_open(&c);
	CHECK(setenv("FAKE_LOG", scratch_path("fake.log"), 1) == 0);

	/* LD1: no UEFI, or not FreeBSD's loader: nothing done, nothing said */
	machine(OWN);
	CHECK(stage() == 0 && up() == 0 && !logged("host "));
	CHECK(setenv("FAKE_EFI", scratch_path("efi"), 1) == 0);
	CHECK(unlink(scratch_path("efi/LoaderPath")) == 0);
	CHECK(stage() == 0 && up() == 0 && !logged("Boot"));

	/* LD2: started from the same bytes: no slot, no variable */
	machine(OWN);
	(void) scratch_write("new", "old");
	CHECK(stage() == 0 && !there("efi/esp/EFI/shtetl") &&
	    !logged("Boot") && logged("host unesp\n"));
	CHECK(up() == 0);

	/*
	 * LD3: started from the machine's own loader: slot a, its entry the
	 * first number free, last in the order, and next; the machine's own
	 * file and entry as they were
	 */
	machine(OWN);
	CHECK(stage() == 0 && strcmp(cap_text(&c), "") == 0);
	CHECK(holds("efi/esp" A, "new", 3) && !there("efi/esp" B));
	CHECK(holds("efi/Boot0001", ENTA, ENTLEN));
	CHECK(holds("efi/BootOrder", "\0\0\5\0\1\0", 6));
	CHECK(holds("efi/BootNext", "\1\0", 2));
	CHECK(holds("efi/esp" OWN, "old", 3) &&
	    holds("efi/Boot0000", "own", 3) && logged("host unesp\n"));

	/* LD7: that trial failed, the machine up from its own loader */
	(void) unlink(scratch_path("efi/BootNext"));
	(void) unlink(scratch_path("fake.log"));
	CHECK(up() == 1 && strcmp(cap_text(&c), "") == 0 && !logged("Boot"));

	/* LD5: staged again: its entry, the firmware's bytes after it, kept */
	put("efi/Boot0001", ENTA "\0\0", ENTLEN + 2);
	CHECK(stage() == 0 && !logged("BootOrder") && !logged("Boot0") &&
	    holds("efi/BootNext", "\1\0", 2));

	/* LD6: up from it: first in the order; and then left as it is */
	(void) scratch_write("efi/LoaderPath", A);
	CHECK(up() == 0 && holds("efi/BootOrder", "\1\0\0\0\5\0", 6));
	(void) unlink(scratch_path("fake.log"));
	CHECK(up() == 0 && !logged("Boot"));

	/* LD4: from slot a, slot b, a left as it is; from b, a, any case */
	(void) scratch_write("new", "newer");
	CHECK(stage() == 0 && holds("efi/esp" B, "newer", 5) &&
	    holds("efi/esp" A, "new", 3) &&
	    holds("efi/Boot0002", ENTB, ENTLEN) &&
	    holds("efi/BootOrder", "\1\0\0\0\5\0\2\0", 8) &&
	    holds("efi/BootNext", "\2\0", 2));
	(void) scratch_write("efi/LoaderPath", "/efi/SHTETL/B.EFI");
	(void) scratch_write("efi/esp/efi/SHTETL/B.EFI", "newer");
	CHECK(up() == 0 && holds("efi/BootOrder", "\2\0\1\0\0\0\5\0", 8));
	(void) scratch_write("new", "newest");
	CHECK(stage() == 0 && holds("efi/esp" A, "newest", 6) &&
	    holds("efi/BootNext", "\1\0", 2));

	/* LD6: a machine with no order: the slot alone in one */
	machine(A);
	(void) scratch_write("efi/esp" A, "new");
	(void) unlink(scratch_path("efi/BootOrder"));
	CHECK(up() == 0 && holds("efi/BootOrder", "\1\0", 2));

	/* LD8: each refusal, said, and BootNext never set */
	machine(OWN);
	CHECK(setenv("FAKE_FAIL", "esp", 1) == 0);
	CHECK(stage() == -1 && up() == -1 && cap_has(&c, "esp failed"));
	(void) unsetenv("FAKE_FAIL");
	CHECK(unlink(scratch_path("new")) == 0);
	cap_reset(&c);
	CHECK(stage() == -1 && cap_has(&c, "/new: No such file"));
	machine(OWN);
	(void) scratch_write("efi/esp/EFI/shtetl", "a file");
	CHECK(stage() == -1 && cap_has(&c, "/EFI/shtetl/a.efi: ") &&
	    !logged("Boot") && logged("host unesp\n"));
	machine(OWN);
	CHECK(unlink(scratch_path("efi/esp" OWN)) == 0);
	CHECK(stage() == -1 && cap_has(&c, "loader.efi: No such file"));
	machine(OWN);
	for (i = 0; i < 0x100; i++) {
		(void) snprintf(name, sizeof (name), "efi/Boot%04X", i);
		put(name, "x", 1);
	}
	CHECK(stage() == -1 && cap_has(&c, "no boot entry free") &&
	    !logged("Boot"));
	machine(OWN);
	CHECK(setenv("FAKE_FAIL", "BootOrder", 1) == 0);
	CHECK(stage() == -1 && cap_has(&c, "BootOrder failed") &&
	    !there("efi/BootNext"));
	CHECK(setenv("FAKE_FAIL", "BootNext", 1) == 0);
	CHECK(stage() == -1 && cap_has(&c, "BootNext failed") &&
	    !there("efi/BootNext"));

	cap_close(&c);
	scratch_clean();
	return (0);
}
