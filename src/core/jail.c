/*
 * A container's jail: see src/core/jail.h.
 */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "core/err.h"
#include "core/jail.h"
#include "core/job.h"
#include "core/shake.h"

int
sh_jail_write(const char *file, const char *name, const char *path,
    const char *card, const char *options, const struct sh_view *views,
    size_t n, struct sh_err *e)
{
	const char *l, *nl;
	size_t i;
	FILE *f;
	int bad;

	if ((f = fopen(file, "w")) == NULL) {
		sh_errf(e, "%s: %s", file, strerror(errno));
		return (-1);
	}
	(void) fprintf(f, "# written by shtetl for the container %s at each "
	    "start\n%s {\n"
	    "\tpath = \"%s\";\n\thost.hostname = \"%s\";\n"
	    "\texec.start = \"/bin/sh /etc/rc\";\n"
	    "\texec.stop = \"/bin/sh /etc/rc.shutdown jail\";\n"
	    "\texec.clean;\n\tmount.devfs;\n\tdevfs_ruleset = 4;\n"
	    "\tip4 = inherit;\n\tip6 = inherit;\n", name, name, path, name);
	if (card != NULL)
		(void) fprintf(f, "\tinterface = \"%s\";\n", card);
	for (l = options; *l != '\0'; l = *nl == '\0' ? nl : nl + 1) {
		nl = l + strcspn(l, "\n");
		if (nl > l)
			(void) fprintf(f, "\t%.*s\n", (int)(nl - l), l);
	}
	for (i = 0; i < n; i++)
		(void) fprintf(f, "\tmount += \"%s %s/%s nullfs %s 0 0\";\n",
		    views[i].v_src, path, views[i].v_rel,
		    views[i].v_ro ? "ro" : "rw");
	(void) fputs("}\n", f);
	bad = ferror(f);
	if (fclose(f) != 0 || bad) {
		sh_errf(e, "%s: %s", file, strerror(errno));
		return (-1);
	}
	return (0);
}

void
sh_jail_start(struct sh_job *j, const char *file, const char *name)
{
	/* one that runs is left: jail -m refuses to set its ip4 = new */
	static const char script[] = "jls -j \"$1\" >/dev/null 2>&1 && "
	    "exit 0; exec jail -f \"$2\" -c \"$1\"";
	const char *argv[] = { "sh", "-c", script, "sh", name, file, NULL };

	sh_job_child(j, "jail", argv);
}

void
sh_jail_stop(struct sh_job *j, const char *file, const char *name)
{
	/* jail -r refuses one not running: jls -j asks the kernel first */
	static const char script[] = "jls -j \"$1\" >/dev/null 2>&1 || "
	    "exit 0; exec jail -f \"$2\" -r \"$1\"";
	const char *argv[] = { "sh", "-c", script, "sh", name, file, NULL };

	sh_job_child(j, "jail", argv);
}

void
sh_jail_mount(struct sh_job *j, const char *name, const char *src,
    const char *dst)
{
	static const char script[] = "jls -j \"$1\" >/dev/null 2>&1 || "
	    "exit 0; exec mount -t nullfs -o ro \"$2\" \"$3\"";
	const char *argv[] = { "sh", "-c", script, "sh", name, src, dst,
	    NULL };

	sh_job_child(j, "mount", argv);
}

int
sh_views_dirs(const char *root, const struct sh_view *views, size_t n,
    struct sh_err *e)
{
	const char *dir, *rel;
	size_t i, k, len;

	for (i = 0; i < n; i++) {
		dir = root;
		rel = views[i].v_rel;
		for (k = i; k > 0; k--) {
			len = strlen(views[k - 1].v_rel);
			if (strncmp(views[i].v_rel, views[k - 1].v_rel,
			    len) == 0 && views[i].v_rel[len] == '/') {
				dir = views[k - 1].v_src;
				rel = views[i].v_rel + len + 1;
				break;
			}
		}
		if (sh_shaken_mkdir(dir, rel, e) != 0)
			return (-1);
	}
	return (0);
}
