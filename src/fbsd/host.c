/*
 * The host of the FreeBSD build: src/core/host.h over statfs(2), md(4)'s
 * control device, kenv(2), init(8)'s signals (init.c's
 * transition_handler), what reboot(8) sends, and libjail.
 */

#include <sys/param.h>
#include <sys/ioctl.h>
#include <sys/mdioctl.h>
#include <sys/mount.h>

#include <errno.h>
#include <fcntl.h>
#include <jail.h>
#include <kenv.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "core/err.h"
#include "core/host.h"

int
sh_host_root(char *ds, size_t len, struct sh_err *e)
{
	struct statfs sf;

	if (statfs("/", &sf) != 0) {
		sh_errf(e, "/: %s", strerror(errno));
		return (-1);
	}
	if (strcmp(sf.f_fstypename, "zfs") != 0)
		return (1);
	(void) snprintf(ds, len, "%s", sf.f_mntfromname);
	return (0);
}

/* The disk ACT asks of md(4)'s control device, MDIO, done: 0, or -1. */
static int
md(unsigned long act, struct md_ioctl *mdio, struct sh_err *e)
{
	int fd, r;

	if ((fd = open("/dev/" MDCTL_NAME, O_RDWR)) < 0) {
		sh_errf(e, "/dev/%s: %s", MDCTL_NAME, strerror(errno));
		return (-1);
	}
	mdio->md_version = MDIOVERSION;
	if ((r = ioctl(fd, act, mdio)) != 0)
		sh_errf(e, "memory disk: %s", strerror(errno));
	(void) close(fd);
	return (r != 0 ? -1 : 0);
}

int
sh_host_md(uint64_t bytes, int *unit, struct sh_err *e)
{
	struct md_ioctl mdio;

	(void) memset(&mdio, 0, sizeof (mdio));
	/* swap-backed, its pages taken as they are written */
	mdio.md_type = MD_SWAP;
	mdio.md_options = MD_AUTOUNIT;
	mdio.md_mediasize = (off_t)bytes;
	if (md(MDIOCATTACH, &mdio, e) != 0)
		return (-1);
	*unit = (int)mdio.md_unit;
	return (0);
}

int
sh_host_unmd(int unit, struct sh_err *e)
{
	struct md_ioctl mdio;

	(void) memset(&mdio, 0, sizeof (mdio));
	mdio.md_unit = (unsigned)unit;
	return (md(MDIOCDETACH, &mdio, e));
}

int
sh_host_reroot(const char *ds, struct sh_err *e)
{
	char was[KENV_MVALLEN + 1], to[KENV_MVALLEN + 1];

	(void) snprintf(to, sizeof (to), "zfs:%s", ds);
	if (kenv(KENV_GET, "vfs.root.mountfrom", was, sizeof (was)) < 0 ||
	    kenv(KENV_SET, "vfs.root.mountfrom", to, (int)strlen(to) + 1) !=
	    0) {
		sh_errf(e, "vfs.root.mountfrom: %s", strerror(errno));
		return (-1);
	}
	if (kill(1, SIGEMT) == 0)
		return (0);
	sh_errf(e, "init: %s", strerror(errno));
	(void) kenv(KENV_SET, "vfs.root.mountfrom", was, (int)strlen(was) + 1);
	return (-1);
}

int
sh_host_reboot(struct sh_err *e)
{
	if (kill(1, SIGINT) == 0)
		return (0);
	sh_errf(e, "init: %s", strerror(errno));
	return (-1);
}

int
sh_host_jail(const char *name)
{
	return (jail_getid(name) >= 0);
}
