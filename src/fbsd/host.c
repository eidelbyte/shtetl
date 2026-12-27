/*
 * The host of the FreeBSD build: src/core/host.h over statfs(2), md(4)'s
 * control device, kenv(2), init(8)'s signals (init.c's
 * transition_handler), what reboot(8) sends, and libjail; efi(4) for the
 * firmware's variables, by its ioctls, since libefivar leaves the device
 * open for every program run after, and libefivar for device paths.
 */

#include <sys/param.h>
#include <sys/efiio.h>
#include <sys/ioctl.h>
#include <sys/mdioctl.h>
#include <sys/mount.h>
#include <sys/uio.h>

#include <efivar.h>
#include <efivar-dp.h>
#include <errno.h>
#include <fcntl.h>
#include <jail.h>
#include <kenv.h>
#include <libgeom.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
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

#define	ESP_AT	"/boot/efi"		/* hier(7)'s place for it */

/* loader.efi's own variables' (stand/efi/include/efi.h) */
static const efi_guid_t loader_guid = EFI_GUID(0xcfee69ad, 0xa0de, 0x47a9,
    0x93a8, 0xf6, 0x31, 0x06, 0xf8, 0xae, 0x99);
static const efi_guid_t global_guid = EFI_GLOBAL_GUID;

/* ACT asked of efi(4) for V, the variable NAME: 0, or -1, errno's. */
static int
efi(unsigned long act, const char *name, struct efi_var_ioctl *v)
{
	efi_char wide[64];
	size_t i;
	int fd, r, no;

	for (i = 0; i == 0 || name[i - 1] != '\0'; i++)
		wide[i] = (efi_char)name[i];
	v->name = wide;
	v->namesize = i * sizeof (efi_char);
	if ((fd = open("/dev/efi", O_RDWR | O_CLOEXEC)) < 0)
		return (-1);
	r = ioctl(fd, act, v);
	no = errno;
	(void) close(fd);
	errno = no;
	return (r);
}

/* GUID's variable NAME as sh_host_efi_get reads one. */
static int
efi_get(const efi_guid_t *guid, const char *name, void *buf, size_t *len,
    struct sh_err *e)
{
	struct efi_var_ioctl v;

	(void) memset(&v, 0, sizeof (v));
	v.vendor = *guid;
	v.data = buf;
	v.datasize = *len;
	if (efi(EFIIOC_VAR_GET, name, &v) != 0) {
		if (errno == ENOENT)
			return (1);
		sh_errf(e, "%s: %s", name, strerror(errno));
		return (-1);
	}
	/* efi(4) says so of a variable longer than the buffer */
	if (v.data == NULL) {
		sh_errf(e, "%s: too long", name);
		return (-1);
	}
	*len = v.datasize;
	return (0);
}

/* The loader's text variable NAME into TEXT, as sh_host_efi_get. */
static int
loader_text(const char *name, char *text, size_t size, struct sh_err *e)
{
	efi_char wide[SH_EFI_MAX / sizeof (efi_char)];
	size_t len = sizeof (wide), i;
	int r;

	if ((r = efi_get(&loader_guid, name, wide, &len, e)) != 0)
		return (r);
	for (i = 0; i < len / sizeof (efi_char) && i + 1 < size; i++)
		text[i] = (char)wide[i];
	text[i] = '\0';
	return (0);
}

/*
 * DEV, a device path as LoaderDev has it, ending in its partition's
 * node, "HD(2,GPT,<guid>)": that node into BUF as GEOM has it and
 * libefivar matches it, its start and size after the guid, which the
 * loader's text leaves out. 0, or -1.
 */
static int
esp_node(const char *dev, char *buf, size_t size, struct sh_err *e)
{
	const char *hd = strstr(dev, "HD(");
	struct gprovider *pp;
	struct gconfig *gc;
	struct gclass *cl;
	struct gmesh mesh;
	struct ggeom *gp;
	int r;

	if ((r = geom_gettree(&mesh)) != 0) {
		sh_errf(e, "GEOM: %s", strerror(r));
		return (-1);
	}
	r = -1;
	LIST_FOREACH(cl, &mesh.lg_class, lg_class)
		LIST_FOREACH(gp, &cl->lg_geom, lg_geom)
			LIST_FOREACH(pp, &gp->lg_provider, lg_provider)
				LIST_FOREACH(gc, &pp->lg_config, lg_config) {
					if (hd == NULL || strcmp(gc->lg_name,
					    "efimedia") != 0 ||
					    strncasecmp(gc->lg_val, hd,
					    strcspn(hd, ")")) != 0)
						continue;
					(void) snprintf(buf, size, "%s",
					    gc->lg_val);
					r = 0;
				}
	geom_deletetree(&mesh);
	if (r != 0)
		sh_errf(e, "%s: no such partition", dev);
	return (r);
}

/* P's partition mounted at ESP_AT. */
static int
esp_mount(struct sh_esp *p, struct sh_err *e)
{
	char type[] = "fstype", fat[] = "msdosfs", path[] = "fspath";
	char from[] = "from", dev[300];
	struct iovec iov[6];
	size_t i;

	(void) snprintf(dev, sizeof (dev), "/dev/%s", p->es_dev);
	(void) snprintf(p->es_at, sizeof (p->es_at), "%s", ESP_AT);
	iov[0].iov_base = type;
	iov[1].iov_base = fat;
	iov[2].iov_base = path;
	iov[3].iov_base = p->es_at;
	iov[4].iov_base = from;
	iov[5].iov_base = dev;
	for (i = 0; i < 6; i++)
		iov[i].iov_len = strlen(iov[i].iov_base) + 1;
	if (nmount(iov, 6, 0) != 0) {
		sh_errf(e, "%s: %s", dev, strerror(errno));
		return (-1);
	}
	p->es_ours = 1;
	return (0);
}

int
sh_host_esp(struct sh_esp *p, struct sh_err *e)
{
	char from[SH_EFI_MAX], text[2 * SH_EFI_MAX];
	char *dev = NULL, *rel = NULL, *at = NULL;
	efidp_data dp[SH_EFI_MAX / sizeof (efidp_data)];
	size_t n;
	int r;

	(void) memset(p, 0, sizeof (*p));
	/* no /dev/efi: not started by UEFI */
	if (access("/dev/efi", F_OK) != 0)
		return (1);
	if ((r = loader_text("LoaderDev", from, sizeof (from), e)) != 0)
		return (r);
	if (esp_node(from, text, sizeof (text) / 2, e) != 0)
		return (-1);
	n = strlen(text);
	text[n++] = '/';
	if ((r = loader_text("LoaderPath", text + n, sizeof (text) - n, e)) !=
	    0)
		return (r);
	if (efidp_parse_device_path(text, dp, sizeof (dp)) <= 0) {
		sh_errf(e, "%s: not a device path", text);
		return (-1);
	}
	if ((r = efivar_device_path_to_unix_path(dp, &dev, &rel, &at)) != 0 ||
	    rel == NULL) {
		sh_errf(e, "%s: %s", text, strerror(r != 0 ? r : EINVAL));
		r = -1;
		goto out;
	}
	(void) snprintf(p->es_dev, sizeof (p->es_dev), "%s", dev);
	(void) snprintf(p->es_file, sizeof (p->es_file), "%s", rel);
	if (at == NULL)
		r = esp_mount(p, e);
	else	/* AT is the mount, a slash and REL */
		(void) snprintf(p->es_at, sizeof (p->es_at), "%.*s",
		    (int)(strlen(at) - strlen(rel) - 1), at);
out:
	free(dev);
	free(rel);
	free(at);
	return (r);
}

void
sh_host_esp_done(const struct sh_esp *p, struct sh_err *e)
{
	if (p->es_ours && unmount(p->es_at, 0) != 0)
		sh_errf(e, "%s: %s", p->es_at, strerror(errno));
}

int
sh_host_efi_get(const char *name, void *buf, size_t *len, struct sh_err *e)
{
	return (efi_get(&global_guid, name, buf, len, e));
}

int
sh_host_efi_set(const char *name, const void *buf, size_t len,
    struct sh_err *e)
{
	uint8_t data[SH_EFI_MAX + 2];
	struct efi_var_ioctl v;

	(void) memset(&v, 0, sizeof (v));
	(void) memcpy(data, buf, len);
	v.vendor = global_guid;
	v.attrib = EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS |
	    EFI_VARIABLE_RUNTIME_ACCESS;
	v.data = data;
	v.datasize = len;
	if (efi(EFIIOC_VAR_SET, name, &v) == 0)
		return (0);
	sh_errf(e, "%s: %s", name, strerror(errno));
	return (-1);
}

int
sh_host_efi_path(const struct sh_esp *p, const char *file, void *buf,
    size_t *len, struct sh_err *e)
{
	char path[1300];
	efidp dp = NULL;
	size_t n;
	int r;

	(void) snprintf(path, sizeof (path), "%s:%s", p->es_dev, file);
	if ((r = efivar_unix_path_to_device_path(path, &dp)) != 0) {
		sh_errf(e, "%s: %s", path, strerror(r));
		return (-1);
	}
	if ((n = efidp_size(dp)) <= *len) {
		(void) memcpy(buf, dp, n);
		*len = n;
	} else {
		sh_errf(e, "%s: too long", path);
		r = -1;
	}
	free(dp);
	return (r);
}
