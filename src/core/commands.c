/*
 * A foundation's packages and commands: the children, and the calls
 * that lend the head the host's resolv.conf and take it back.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/cascade.h"
#include "core/commands.h"
#include "core/err.h"
#include "core/job.h"
#include "core/mem.h"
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

/*
 * Whether PR, a package or a piece of the label LABEL of KEY, ran
 * already: of the layer CM_RAN; or a piece CM_HAD, a house.conf of a
 * version before, holds with the same text under KEY's LABEL (m5-roll).
 */
static int
ran(const struct sh_commands *cm, const char *key, const char *label,
    const struct sh_pair *pr)
{
	const struct sh_node *had;

	if (cm->cm_ran != NULL && strcmp(pr->pr_from, cm->cm_ran) == 0)
		return (1);
	if (label == NULL)
		return (0);
	had = sh_obj_get(sh_obj_get(sh_obj_get(cm->cm_had, key), label),
	    pr->pr_key);
	return (had != NULL && had->sn_type == SH_STR &&
	    strcmp(had->sn_str, pr->pr_val->sn_str) == 0);
}

/*
 * Each piece of each label of KEY added to J as a child running it,
 * WORDS before the text: the step "WHAT: LABEL"; those that ran not.
 */
static void
cm_pieces(struct sh_job *j, const struct sh_commands *cm, const char *key,
    const char *what, const char *const *words, size_t nw)
{
	const struct sh_node *cmds, *label;
	const char *argv[16];
	char *step;
	size_t i, k;

	cmds = sh_obj_get(cm->cm_recipe->sr_merged, key);
	(void) memcpy(argv, words, nw * sizeof (*argv));
	argv[nw + 1] = NULL;
	for (i = 0; cmds != NULL && i < cmds->sn_obj.ob_n; i++) {
		label = cmds->sn_obj.ob_v[i].pr_val;
		step = cm_step(what, cmds->sn_obj.ob_v[i].pr_key);
		for (k = 0; k < label->sn_obj.ob_n; k++) {
			if (!ran(cm, key, cmds->sn_obj.ob_v[i].pr_key,
			    &label->sn_obj.ob_v[k])) {
				argv[nw] = label->sn_obj.ob_v[k].pr_val->sn_str;
				sh_job_child(j, step, argv);
			}
		}
		free(step);
	}
}

/*
 * How many of OBJ's packages run, or with KEY the pieces of OBJ's
 * labels, OBJ being the recipe's KEY.
 */
static size_t
torun(const struct sh_commands *cm, const struct sh_node *obj,
    const char *key)
{
	const struct sh_node *label;
	size_t i, k, n = 0;

	for (i = 0; obj != NULL && i < obj->sn_obj.ob_n; i++) {
		if (key == NULL) {
			n += !ran(cm, NULL, NULL, &obj->sn_obj.ob_v[i]);
			continue;
		}
		label = obj->sn_obj.ob_v[i].pr_val;
		for (k = 0; k < label->sn_obj.ob_n; k++)
			n += !ran(cm, key, obj->sn_obj.ob_v[i].pr_key,
			    &label->sn_obj.ob_v[k]);
	}
	return (n);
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

/* CM's views' directories made beneath its head, never through a link. */
static int
cm_dirs(struct sh_job *j, void *arg, struct sh_err *e)
{
	struct sh_commands *cm = arg;
	size_t i;

	(void) j;
	for (i = 0; i < cm->cm_nviews; i++) {
		if (sh_shaken_mkdir(cm->cm_head, cm->cm_views[i].v_rel,
		    e) != 0)
			return (-1);
	}
	return (0);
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

void
sh_commands_steps(struct sh_job *j, struct sh_commands *cm)
{
	const struct sh_node *pkg = cm->cm_pkgs, *cmds = NULL;
	const char **argv, *words[8];
	char *root, *name, *kind, *dev;
	size_t i, k, n = torun(cm, pkg, NULL);

	if (!cm->cm_upgrade) {
		root = cm_cat("SHTETL_ROOT=", cm->cm_head);
		name = cm_cat("SHTETL_NAME=", cm->cm_name);
		kind = cm_cat("SHTETL_KIND=", cm->cm_kind);
		words[0] = "env";
		words[1] = root;
		words[2] = name;
		words[3] = kind;
		words[4] = "sh";
		words[5] = "-e";
		words[6] = "-c";
		cm_pieces(j, cm, "commands-external", "external", words, 7);
		free(root);
		free(name);
		free(kind);
		cmds = sh_obj_get(cm->cm_recipe->sr_merged, "commands");
	}
	if (n == 0 && torun(cm, cmds, "commands") == 0)
		return;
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
		for (i = 0, k = 8; i < pkg->sn_obj.ob_n; i++) {
			if (!ran(cm, NULL, NULL, &pkg->sn_obj.ob_v[i]))
				argv[k++] = pkg->sn_obj.ob_v[i].pr_key;
		}
		sh_job_child(j, "pkg", argv);
		free(argv);
	}
	if (!cm->cm_upgrade) {
		words[0] = "chroot";
		words[1] = cm->cm_head;
		words[2] = "/bin/sh";
		words[3] = "-e";
		words[4] = "-c";
		cm_pieces(j, cm, "commands", "commands", words, 5);
	}
	sh_commands_views(j, cm, 0);
	words[0] = "umount";
	words[1] = dev;
	words[2] = NULL;
	sh_job_child(j, "devfs", words);
	sh_job_call(j, "resolv.conf", cm_return, cm);
	free(dev);
}
