/*
 * A recipe's packages, files and scripts: the children, and the calls
 * that copy the files, and lend the head the host's resolv.conf and
 * take it back.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/commands.h"
#include "core/err.h"
#include "core/job.h"
#include "core/mem.h"
#include "core/recipe.h"
#include "core/root.h"
#include "core/shake.h"
#include "core/tree.h"

/* A, SEP and B, allocated. */
static char *
cm_join(const char *a, const char *sep, const char *b)
{
	size_t n = strlen(a) + strlen(sep) + strlen(b) + 1;
	char *s = sh_calloc(1, n);

	(void) snprintf(s, n, "%s%s%s", a, sep, b);
	return (s);
}

/* "A: B": a step's name. */
static char *
cm_step(const char *a, const char *b)
{
	return (cm_join(a, ": ", b));
}

/* "NAME=VALUE" with NAME= given: an environment's word. */
static char *
cm_cat(const char *a, const char *b)
{
	return (cm_join(a, "", b));
}

int
sh_commands_script(struct sh_job *j, const struct sh_rec *r,
    const struct sh_rfile *f, const char *const *words, size_t nw,
    struct sh_err *e)
{
	const char *argv[16];
	char *text, *step;
	mode_t runs;
	size_t len;

	if ((text = sh_rec_text(r, f, &len, &runs, e)) == NULL)
		return (-1);
	(void) memcpy(argv, words, nw * sizeof (*argv));
	argv[nw] = text;
	argv[nw + 1] = NULL;
	step = cm_step(f->rf_part, f->rf_rel);
	sh_job_child(j, step, argv);
	free(step);
	free(text);
	return (0);
}

/* How many files the recipe of CM has of PART. */
static size_t
cm_count(const struct sh_commands *cm, const char *part)
{
	size_t i, n = 0;

	for (i = 0; i < cm->cm_recipe->rc_nfiles; i++)
		n += strcmp(cm->cm_recipe->rc_files[i].rf_part, part) == 0;
	return (n);
}

/* Each script of the recipe's PART added to J (sh_commands_script). */
static int
cm_scripts(struct sh_job *j, const struct sh_commands *cm, const char *part,
    const char *const *words, size_t nw, struct sh_err *e)
{
	const struct sh_rec *r = cm->cm_recipe;
	size_t i;

	for (i = 0; i < r->rc_nfiles; i++) {
		if (strcmp(r->rc_files[i].rf_part, part) == 0 &&
		    sh_commands_script(j, r, &r->rc_files[i], words, nw,
		    e) != 0)
			return (-1);
	}
	return (0);
}

/* The recipe's files/ copied into the head, never through a link. */
static int
cm_files(struct sh_job *j, void *arg, struct sh_err *e)
{
	const struct sh_commands *cm = arg;
	const struct sh_rec *r = cm->cm_recipe;
	size_t i, len;
	mode_t runs;
	char *text;
	int rc = 0;

	(void) j;
	for (i = 0; rc == 0 && i < r->rc_nfiles; i++) {
		if (strcmp(r->rc_files[i].rf_part, "files") != 0)
			continue;
		if ((text = sh_rec_text(r, &r->rc_files[i], &len, &runs,
		    e)) == NULL)
			return (-1);
		rc = sh_shaken_write(cm->cm_head, r->rc_files[i].rf_rel, text,
		    len, 0644 | runs, 0, e);
		free(text);
	}
	return (rc);
}

/* The host's resolv.conf lent to a head that has none, for pkg. */
static int
cm_lend(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_commands *cm = arg;
	char buf[8192], *to;
	ssize_t n;
	int in, out, r = 0;

	(void) j;
	to = sh_root_path(cm->cm_head, "etc/resolv.conf");
	if (access(to, F_OK) == 0 ||
	    (in = open(cm->cm_resolv, O_RDONLY | O_CLOEXEC)) < 0) {
		free(to);
		return (0);
	}
	if ((out = open(to, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
	    0644)) < 0) {
		sh_errf(e, "%s: %s", to, strerror(errno));
		(void) close(in);
		free(to);
		return (-1);
	}
	cm->cm_lent = 1;
	while (r == 0 && (n = read(in, buf, sizeof (buf))) > 0)
		r = write(out, buf, (size_t)n) == n ? 0 : -1;
	if (n < 0 || r != 0 || close(out) != 0) {
		sh_errf(e, "%s: %s", to, strerror(errno));
		r = -1;
	}
	(void) close(in);
	free(to);
	return (r);
}

/* The resolv.conf lent taken back. */
static int
cm_return(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_commands *cm = arg;
	char *to;
	int r = 0;

	(void) j;
	if (!cm->cm_lent)
		return (0);
	to = sh_root_path(cm->cm_head, "etc/resolv.conf");
	if (unlink(to) != 0) {
		sh_errf(e, "%s: %s", to, strerror(errno));
		r = -1;
	}
	cm->cm_lent = 0;
	free(to);
	return (r);
}

/* CM's views' directories made, beneath its head or in a view's source. */
static int
cm_dirs(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_commands *cm = arg;

	(void) j;
	return (sh_views_dirs(cm->cm_head, cm->cm_views, cm->cm_nviews, e));
}

void
sh_commands_views(struct sh_job *j, struct sh_commands *cm, int up)
{
	const struct sh_view *v;
	const char *words[8];
	size_t k, w;
	char *at;

	if (cm->cm_nviews == 0)
		return;
	if (up)
		sh_job_call(j, "views", cm_dirs, cm);
	for (k = 0; k < cm->cm_nviews; k++) {
		v = &cm->cm_views[up ? k : cm->cm_nviews - 1 - k];
		at = sh_root_path(cm->cm_head, v->v_rel);
		w = 0;
		if (up) {
			words[w++] = "mount";
			words[w++] = "-t";
			words[w++] = "nullfs";
			if (v->v_ro) {
				words[w++] = "-o";
				words[w++] = "ro";
			}
			words[w++] = v->v_src;
		} else {
			words[w++] = "umount";
		}
		words[w++] = at;
		words[w] = NULL;
		sh_job_child(j, "view", words);
		free(at);
	}
}

int
sh_commands_steps(struct sh_job *j, struct sh_commands *cm, struct sh_err *e)
{
	const struct sh_node *pkg, *base;
	const char **argv, *words[8];
	size_t i, k = 8, n = 0;
	char *root, *name, *kind, *dev;
	int r = 0;

	pkg = sh_obj_get(cm->cm_recipe->rc_merged, "pkg");
	base = cm->cm_base != NULL ? sh_obj_get(cm->cm_base->rc_merged,
	    "pkg") : NULL;
	for (i = 0; pkg != NULL && i < pkg->sn_obj.ob_n; i++)
		n += base == NULL ||
		    sh_obj_get(base, pkg->sn_obj.ob_v[i].pr_key) == NULL;
	if (cm->cm_make) {
		root = cm_cat("SHTETL_ROOT=", cm->cm_head);
		name = cm_cat("SHTETL_NAME=", cm->cm_name);
		kind = cm_cat("SHTETL_KIND=",
		    sh_kind_name(cm->cm_recipe->rc_kind));
		words[0] = "env";
		words[1] = root;
		words[2] = name;
		words[3] = kind;
		words[4] = "sh";
		words[5] = "-e";
		words[6] = "-c";
		r = cm_scripts(j, cm, "setup-host", words, 7, e);
		free(root);
		free(name);
		free(kind);
	}
	if (r != 0 || (n == 0 && (!cm->cm_make || cm_count(cm, "files") +
	    cm_count(cm, "setup") == 0)))
		return (r);
	dev = sh_root_path(cm->cm_head, "dev");
	words[0] = "mount";
	words[1] = "-t";
	words[2] = "devfs";
	words[3] = "devfs";
	words[4] = dev;
	words[5] = NULL;
	sh_job_child(j, "devfs", words);
	sh_commands_views(j, cm, 1);
	if (n > 0) {
		sh_job_call(j, "resolv.conf", cm_lend, cm);
		argv = sh_calloc(n + 9, sizeof (*argv));
		argv[0] = "env";
		argv[1] = "ASSUME_ALWAYS_YES=yes";
		argv[2] = "pkg";
		argv[3] = "-c";
		argv[4] = cm->cm_head;
		argv[5] = cm->cm_upgrade ? "upgrade" : "install";
		argv[6] = "-y";
		argv[7] = "--";
		for (i = 0; i < pkg->sn_obj.ob_n; i++) {
			if (base == NULL || sh_obj_get(base,
			    pkg->sn_obj.ob_v[i].pr_key) == NULL)
				argv[k++] = pkg->sn_obj.ob_v[i].pr_key;
		}
		sh_job_child(j, "pkg", argv);
		free(argv);
	}
	if (cm->cm_make) {
		if (cm_count(cm, "files") > 0)
			sh_job_call(j, "files", cm_files, cm);
		words[0] = "chroot";
		words[1] = cm->cm_head;
		words[2] = "/bin/sh";
		words[3] = "-e";
		words[4] = "-c";
		r = cm_scripts(j, cm, "setup", words, 5, e);
	}
	sh_commands_views(j, cm, 0);
	words[0] = "umount";
	words[1] = dev;
	words[2] = NULL;
	sh_job_child(j, "devfs", words);
	sh_job_call(j, "resolv.conf", cm_return, cm);
	free(dev);
	return (r);
}
