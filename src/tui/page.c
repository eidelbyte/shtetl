/*
 * The pages drawn into a grid, and the keys answered: the frame of
 * sprints/tui-design.html, its ruled header and its key bar (t-frame),
 * and page 1 whole, its rows, its details and its acts (t-houses), and
 * the update (t-handoff); page 2's recipes, its boxes and the text of
 * one (t-recipes), and the builder's box (t-builder); page 3's pools,
 * spaces and datasets (t-resources); and each page as a graph
 * (t-graph). Nothing here knows a terminal or UCL.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/mem.h"
#include "tui/tui.h"

static const char *const pages[] = { "houses", "recipes", "resources" };
static const char hkeys[] =
	" u update  s save  f freeze  a activate  enter details  g graph"
	"  q quit";
static const char dkeys[] =
	" up/dn  u update  s save  f freeze  r restore  a activate  esc back"
	"  q quit";
static const char rkeys[] =
	" enter show  c create  a add repository  b builder  g graph"
	"  1-3 pages  q quit";
static const char tkeys[] = " up/dn  esc back  1-3 pages  q quit";
static const char akeys[] = " enter add  tab next field  esc cancel";
static const char ckeys[] = " up/dn  enter create  esc cancel";
static const char qkeys[] = " enter answer  esc cancel";
static const char bkeys[] = " any key back";
static const char pkeys[] = " up/dn  g graph  1-3 pages  q quit";
static const char gkeys[] = " up/dn  g list  1-3 pages  q quit";

/*
 * Page 1's columns, laid out for the floor's 80: a name of 12, and
 * STATE with room for STALLED and UPDATE n; a wider window widens
 * STATE alone.
 */
enum { C_NAME = 2, C_KIND = 15, C_MADE = 26, C_SCHED = 34, C_BEAM = 48,
	C_STATE = 60, C_STALL = 18 };

/* Page 2's columns: a repository's, then a recipe's. */
enum { C_CLONED = 15, C_COUNT = 23, C_REMOTE = 32, C_FROM = 40 };

/*
 * Page 3's columns: a pool's, then a space's. A dataset's are set from
 * the right edge, D_OWNER from it, so that its name takes what a wider
 * window has beyond the floor's 80.
 */
enum { C_HEALTH = 12, C_BAR = 22, C_PCT = 35, C_FULL = 40, C_SIZE = 47,
	C_DISKS = 62, C_ROOT = 12, C_POOL = 42, D_OWNER = 35 };

/*
 * The graphs' columns: page 1's edges; page 3's spaces after their
 * pools' lines, the datasets below them, and from the right edge their
 * owners and the houses that mount them.
 */
enum { G_EDGE = 15, G_RULE = 10, G_SPACE = 13, G_OWNER = 40, G_IN = 29 };

/* The lines of a details pane: at most 9, its versions besides. */
#define	DLINES	9

/* An actor of page 1, in the order the rows are drawn. */
struct actor {
	const struct tv_found	*a_f;	/* a foundation, or NULL */
	const struct tv_house	*a_h;	/* else a house */
	uint32_t		a_tree;	/* its line to its foundation, or 0 */
};

static int
is(const char *a, const char *b)
{
	return (strcmp(a, b) == 0);
}

/*
 * *TOP, the first of N lines a window of VIS shows, moved so that the
 * lines AT to END are seen, the window kept full where the lines allow.
 */
static void
sight(size_t *top, size_t at, size_t end, size_t n, size_t vis)
{
	if (*top + vis > n)
		*top = n > vis ? n - vis : 0;
	if (end >= *top + vis)
		*top = end - vis + 1;
	if (at < *top)
		*top = at;
}

/* *TOP a line up or down, where KEY is up or down. */
static void
scroll(size_t *top, int key)
{
	if (key == TV_K_UP)
		*top -= *top > 0;
	else if (key == TV_K_DOWN)
		(*top)++;
}

/* *SEL kept on one of the N there are: whether there is one. */
static int
on(size_t *sel, size_t n)
{
	if (*sel >= n)
		*sel = n > 0 ? n - 1 : 0;
	return (n > 0);
}

/*
 * Page 1's actors, into *AP: each foundation, then the houses on it,
 * a tree's line before each; then the houses on none of them. The band
 * kept on one of them, and the version or save chosen on one of its
 * house's.
 * Their count.
 */
static size_t
actors(struct tv *v, struct actor **ap)
{
	const struct tv_facts *f = &v->v_f;
	struct actor *a;
	size_t n = 0, i, k, first;

	a = sh_calloc(f->t_nfound + f->t_nhouse + 1, sizeof (*a));
	for (i = 0; i < f->t_nfound; i++) {
		a[n++].a_f = &f->t_found[i];
		for (k = 0, first = n; k < f->t_nhouse; k++) {
			if (!is(f->t_house[k].h_foundation,
			    f->t_found[i].f_name))
				continue;
			a[n].a_h = &f->t_house[k];
			a[n++].a_tree = TV_CH_TEE;
		}
		if (n > first)
			a[n - 1].a_tree = TV_CH_ELBOW;
	}
	for (k = 0; k < f->t_nhouse; k++) {
		for (i = 0; i < f->t_nfound && !is(f->t_house[k].h_foundation,
		    f->t_found[i].f_name); i++)
			;
		if (i == f->t_nfound)
			a[n++].a_h = &f->t_house[k];
	}
	if (v->v_sel >= n)
		v->v_sel = n > 0 ? n - 1 : 0;
	if (n > 0 && a[v->v_sel].a_h != NULL)
		(void) on(&v->v_vsel, a[v->v_sel].a_h->h_nver +
		    a[v->v_sel].a_h->h_nsaves);
	*ap = a;
	return (n);
}

/* A's stall, said on the line below its row; NULL where it has none. */
static const char *
stall(const struct actor *a)
{
	if (a->a_f != NULL)
		return (is(a->a_f->f_state, "stalled") ? a->a_f->f_stall :
		    NULL);
	return (is(a->a_h->h_state, "stalled") && !a->a_h->h_frozen ?
	    a->a_h->h_stall : NULL);
}

/* S at ROW from COL, cut before the column END. */
static void
field(struct tv_grid *g, int row, int col, int end, const char *s)
{
	char b[512];

	(void) snprintf(b, sizeof (b), "%.*s", end - col, s);
	(void) tv_put(g, row, col, TV_A_TEXT, b);
}

/*
 * The time T as an age at NOW, into W, in minutes, hours, days, weeks
 * or years, the first whose count is short enough to fit MADE: "-"
 * where there is no time.
 */
static const char *
age(char *w, size_t len, int64_t now, int64_t t)
{
	static const int64_t unit[] = { 60, 3600, 86400, 604800, 31536000 };
	static const int64_t below[] = { 3600, 86400, 100 * 86400,
		100 * 604800, INT64_MAX };
	int64_t s = now - t;
	int i;

	for (i = 0; s >= below[i]; i++)
		;
	if (t == 0)
		(void) snprintf(w, len, "-");
	else
		(void) snprintf(w, len, "%lld%c ago", (long long)(s / unit[i]),
		    "mhdwy"[i]);
	return (w);
}

/*
 * A badge, WORD with a blank either side in black on AT's color, at ROW
 * and COL, cut at the edge: the column after the gap that follows it.
 */
static int
badge(struct tv_grid *g, int row, int col, int at, const char *word)
{
	char b[300];

	(void) snprintf(b, sizeof (b), " %s ", word);
	return (tv_put(g, row, col, at, b) + 1);
}

/* WORD, and STEP after it where there is one, into W. */
static const char *
stepped(char *w, size_t len, const char *word, const char *step)
{
	(void) snprintf(w, len, "%s%s%s", word, step[0] != '\0' ? " " : "",
	    step);
	return (w);
}

/* F's badge: its state, one of sh_fstates. */
static void
fbadge(struct tv_grid *g, int row, const struct tv_found *f)
{
	char w[128];

	if (is(f->f_state, "idle"))
		(void) badge(g, row, C_STATE, TV_A_GREEN, "CURRENT");
	else if (is(f->f_state, "waiting"))
		(void) badge(g, row, C_STATE, TV_A_SLATE, "WAITING");
	else if (is(f->f_state, "rolling"))
		(void) badge(g, row, C_STATE, TV_A_CYAN,
		    stepped(w, sizeof (w), "BUILDING", f->f_step));
	else
		(void) badge(g, row, C_STATE, TV_A_RED, "STALLED");
}

/*
 * H's badges: its state, then UPDATE n where n versions wait for it.
 * Every act, a create, a start, an upgrade, a roll or a restore, is
 * ROLLING at its step, and SAVING at a save; FROZEN is the person's
 * stall; an active house is BOOTED where the host runs it, else
 * CURRENT where none waits. The state is cut at the edge where it is
 * longer, as HELD by a long name is; UPDATE n is drawn whole or not at
 * all, the details saying what waits.
 */
static void
hbadges(struct tv_grid *g, int row, const struct tv_house *h)
{
	char w[300];
	int col = C_STATE;

	if (is(h->h_state, "failed"))
		col = badge(g, row, col, TV_A_RED, "FAILED");
	else if (h->h_frozen)
		col = badge(g, row, col, TV_A_WHITE, "FROZEN");
	else if (is(h->h_state, "stalled"))
		col = badge(g, row, col, TV_A_RED, "STALLED");
	else if (is(h->h_state, "held"))
		col = badge(g, row, col, TV_A_SLATE,
		    stepped(w, sizeof (w), "HELD", h->h_by));
	else if (is(h->h_step, "save"))
		col = badge(g, row, col, TV_A_YELLOW, "SAVING");
	else if (!is(h->h_state, "active"))
		col = badge(g, row, col, TV_A_CYAN,
		    stepped(w, sizeof (w), "ROLLING", h->h_step));
	else if (h->h_booted[0] != '\0')
		col = badge(g, row, col, TV_A_MAGENTA, "BOOTED");
	else if (h->h_nqueued == 0)
		col = badge(g, row, col, TV_A_GREEN, "CURRENT");
	(void) snprintf(w, sizeof (w), "UPDATE %zu", h->h_nqueued);
	if (h->h_nqueued > 0 && col + (int)strlen(w) + 2 <= g->g_w)
		(void) badge(g, row, col, TV_A_BLUE, w);
}

/* H's snapshots on the run: what its beam bar is a share of. */
static int64_t
held(const struct tv_house *h)
{
	int64_t n = 0;
	size_t i;

	for (i = 0; i < h->h_nver; i++)
		n += h->h_ver[i].vr_run ? h->h_ver[i].vr_snaps : 0;
	return (n);
}

/*
 * H's beam bar at ROW (Q-T6): of its snapshots on the run, the share
 * the lake has, in blue in eighths of eight cells, then the count it
 * lacks where it fits; "-" where there is no beam or nothing on the
 * run. The bar is full only where the lake lacks none.
 */
static void
bar(const struct tv *v, struct tv_grid *g, int row, const struct tv_house *h)
{
	int64_t n = held(h), e;
	char left[24];
	int col;

	if (v->v_f.t_beam[0] == '\0' || n == 0) {
		(void) tv_put(g, row, C_BEAM, TV_A_TEXT, "-");
		return;
	}
	e = h->h_left >= n ? 0 : (n - h->h_left) * 64 / n;
	for (col = C_BEAM; col < C_BEAM + 8; col++, e -= 8) {
		if (e > 0)
			tv_putc(g, row, col, TV_A_FG_BLUE,
			    (uint32_t)TV_CH_EIGHTHS(e < 8 ? e : 8));
		else
			tv_putc(g, row, col, TV_A_TEXT, TV_CH_SHADE);
	}
	(void) snprintf(left, sizeof (left), "%lld", (long long)h->h_left);
	if (h->h_left > 0 && C_BEAM + 9 + (int)strlen(left) < C_STATE)
		(void) tv_put(g, row, C_BEAM + 9, TV_A_TEXT, left);
}

/* The N strings of S, SEP between them, into W. */
static const char *
joined(char *w, size_t len, char *const *s, size_t n, const char *sep)
{
	size_t i, k = 0;

	w[0] = '\0';
	for (i = 0; i < n && k < len; i++)
		k += (size_t)snprintf(w + k, len - k, "%s%s", i > 0 ? sep : "",
		    s[i]);
	return (w);
}

/* A's mark, its tree's line and its name at ROW, cut before END. */
static void
named(struct tv_grid *g, int row, const struct actor *a, int end)
{
	const struct tv_house *h = a->a_h;

	if (a->a_f != NULL) {
		field(g, row, C_NAME, end, a->a_f->f_name);
		return;
	}
	if (h->h_booted[0] != '\0' || h->h_jail)
		tv_putc(g, row, 0, h->h_booted[0] != '\0' ? TV_A_FG_MAGENTA :
		    TV_A_FG_GREEN, TV_CH_DIAMOND);
	if (a->a_tree != 0)
		tv_putc(g, row, C_NAME, TV_A_TEXT, a->a_tree);
	field(g, row, a->a_tree != 0 ? C_NAME + 2 : C_NAME, end, h->h_name);
}

/* A's row at ROW: its name as named draws it, and its columns. */
static void
arow(const struct tv *v, struct tv_grid *g, int row, const struct actor *a)
{
	const struct tv_found *f = a->a_f;
	const struct tv_house *h = a->a_h;
	char w[512], t[32];

	named(g, row, a, C_KIND - 1);
	if (f != NULL) {
		(void) tv_put(g, row, C_KIND, TV_A_TEXT, "foundation");
		field(g, row, C_MADE, C_SCHED - 1,
		    age(t, sizeof (t), v->v_now, f->f_made));
		if (f->f_nsched == 0)
			(void) snprintf(w, sizeof (w), "by hand");
		else
			(void) snprintf(w, sizeof (w), f->f_nsched > 1 ?
			    "%s +%zu" : "%s", f->f_sched[0], f->f_nsched - 1);
		field(g, row, C_SCHED, C_BEAM - 1, w);
		fbadge(g, row, f);
		return;
	}
	field(g, row, C_KIND, C_MADE - 1, h->h_kind);
	field(g, row, C_MADE, C_SCHED - 1,
	    age(t, sizeof (t), v->v_now, h->h_made));
	if (h->h_frozen)
		(void) snprintf(w, sizeof (w), "frozen");
	else if (is(h->h_kind, "system") || h->h_foundation[0] == '\0')
		(void) snprintf(w, sizeof (w), "by hand");
	else
		(void) snprintf(w, sizeof (w), "with %s", h->h_foundation);
	field(g, row, C_SCHED, C_BEAM - 1, w);
	bar(v, g, row, h);
	hbadges(g, row, h);
}

/* A details pane's lines, each its key in ten columns and its text. */
struct dlines {
	char	d_l[DLINES][512];
	int	d_n;
};

static void
dline(struct dlines *l, const char *key, const char *val)
{
	(void) snprintf(l->d_l[l->d_n++], sizeof (l->d_l[0]), "%-10s%s", key,
	    val);
}

/* The foundation F's details into L, its title into T. */
static void
fdetails(const struct tv *v, const struct tv_found *f, struct dlines *l,
    char *t, size_t tlen)
{
	char w[512], m[32];

	(void) snprintf(t, tlen, "%s, a foundation", f->f_name);
	if (f->f_version[0] != '\0') {
		(void) snprintf(w, sizeof (w), "%s, made %s", f->f_version,
		    age(m, sizeof (m), v->v_now, f->f_made));
		dline(l, "newest", w);
	}
	dline(l, "schedule", f->f_nsched == 0 ? "by hand" :
	    joined(w, sizeof (w), f->f_sched, f->f_nsched, "; "));
	if (f->f_stall[0] != '\0')
		dline(l, "stall", f->f_stall);
}

/*
 * What the house H's jail sees into W: of other houses where OWN is 0,
 * each as HOUSE:DATA, else its own; each where it is in the jail, the
 * house it is placed in, and whether it is read-only.
 */
static const char *
seen(char *w, size_t len, const struct tv_house *h, int own)
{
	const struct tv_seen *s;
	size_t i, k = 0;

	w[0] = '\0';
	for (i = 0; i < h->h_nsees && k < len; i++) {
		s = &h->h_sees[i];
		if (is(s->se_house, h->h_name) != own)
			continue;
		k += (size_t)snprintf(w + k, len - k, "%s%s%s%s at %s%s%s%s",
		    k > 0 ? "; " : "", own ? "" : s->se_house, own ? "" : ":",
		    s->se_data, s->se_at, s->se_in[0] != '\0' ? ", in " : "",
		    s->se_in, s->se_ro ? ", read-only" : "");
	}
	return (w);
}

/*
 * The house H's details into L, its title into T: its active version
 * and what it is on, what waits for it, what the lake has, what its
 * jail sees, its recipe's layers, the version the host runs, and its
 * stall.
 */
static void
hdetails(const struct tv *v, const struct tv_house *h, struct dlines *l,
    char *t, size_t tlen)
{
	char w[512], m[32];

	(void) snprintf(t, tlen, h->h_foundation[0] != '\0' ? "%s, a %s on "
	    "%s" : "%s, a %s", h->h_name, h->h_kind, h->h_foundation);
	if (h->h_version[0] != '\0') {
		(void) snprintf(w, sizeof (w), "%s, made %s%s", h->h_version,
		    age(m, sizeof (m), v->v_now, h->h_made), h->h_jail ?
		    ", its jail up" : "");
		dline(l, "active", w);
	}
	if (h->h_foundation[0] != '\0') {
		(void) snprintf(w, sizeof (w), "%s's %s", h->h_foundation,
		    h->h_on);
		dline(l, "on", w);
	}
	if (h->h_nqueued > 0)
		dline(l, "queued", joined(w, sizeof (w), h->h_queued,
		    h->h_nqueued, ", "));
	if (v->v_f.t_beam[0] != '\0' && held(h) > 0) {
		(void) snprintf(w, sizeof (w), h->h_left == 0 ? "the lake has "
		    "every snapshot the run holds" : "the lake lacks %lld of "
		    "the snapshots the run holds", (long long)h->h_left);
		dline(l, "beam", w);
	}
	if (seen(w, sizeof (w), h, 0)[0] != '\0')
		dline(l, "requires", w);
	if (seen(w, sizeof (w), h, 1)[0] != '\0')
		dline(l, "own data", w);
	if (h->h_nlayers > 0)
		dline(l, "recipe", joined(w, sizeof (w), h->h_layers,
		    h->h_nlayers, ", "));
	if (h->h_booted[0] != '\0') {
		(void) snprintf(w, sizeof (w), "%s, the version the host runs",
		    h->h_booted);
		dline(l, "booted", w);
	}
	if (h->h_stall[0] != '\0')
		dline(l, "stall", h->h_stall);
}

/*
 * The details of A into L and T; a house's versions after them. Its
 * lines.
 */
static int
details(const struct tv *v, const struct actor *a, struct dlines *l,
    char *t, size_t tlen)
{
	l->d_n = 0;
	if (a->a_f != NULL) {
		fdetails(v, a->a_f, l, t, tlen);
		return (l->d_n);
	}
	hdetails(v, a->a_h, l, t, tlen);
	return (l->d_n + (int)(a->a_h->h_nver + a->a_h->h_nsaves));
}

/* A ruled box from row TOP to BOT and column L to R, T in its top rule. */
static void
ruled(struct tv_grid *g, int top, int bot, int l, int r, const char *t)
{
	char w[600];
	int i;

	for (i = l + 1; i < r; i++) {
		(void) tv_put(g, top, i, TV_A_TEXT, "-");
		(void) tv_put(g, bot, i, TV_A_TEXT, "-");
	}
	for (i = top + 1; i < bot; i++) {
		(void) tv_put(g, i, l, TV_A_TEXT, "|");
		(void) tv_put(g, i, r, TV_A_TEXT, "|");
	}
	(void) snprintf(w, sizeof (w), "+-- %s ", t);
	field(g, top, l, r, w);
	(void) tv_put(g, top, r, TV_A_TEXT, "+");
	(void) tv_put(g, bot, l, TV_A_TEXT, "+");
	(void) tv_put(g, bot, r, TV_A_TEXT, "+");
}

/*
 * A's details pane from row TOP to the key bar: a ruled box with A's
 * title, its lines, and a house's versions, * before the active one,
 * then the saves it can go back to, the band on the one chosen, which
 * those shown scroll to keep in sight; what else does not fit is cut. A
 * version says where it is and its snapshots before its age, which a
 * long name pushes out.
 */
static void
pane(const struct tv *v, struct tv_grid *g, const struct actor *a, int top)
{
	const struct tv_ver *r;
	struct dlines l;
	char t[512], w[1024], m[32];
	int row, i, room, k, first;
	int nver = a->a_h != NULL ? (int)a->a_h->h_nver : 0;

	(void) details(v, a, &l, t, sizeof (t));
	room = g->g_h - 3 - top - l.d_n;
	first = (int)v->v_vsel >= room ? (int)v->v_vsel - room + 1 : 0;
	ruled(g, top, g->g_h - 2, 0, g->g_w - 1, t);
	for (row = top + 1, i = 0; row < g->g_h - 2; row++, i++) {
		if (i < l.d_n) {
			field(g, row, 2, g->g_w - 2, l.d_l[i]);
			continue;
		}
		if (a->a_h == NULL || (k = first + i - l.d_n - nver) >=
		    (int)a->a_h->h_nsaves)
			continue;
		if (k >= 0) {
			(void) snprintf(w, sizeof (w), "%-10s  %s", k == 0 ||
			    i == l.d_n ? "saves" : "", a->a_h->h_saves[k]);
		} else {
			r = &a->a_h->h_ver[k + nver];
			(void) snprintf(w, sizeof (w), "%-10s%c %s, %s, %lld "
			    "snapshot%s, made %s", i == l.d_n ? "versions" :
			    "", is(r->vr_name, a->a_h->h_version) ? '*' : ' ',
			    r->vr_name, r->vr_run && r->vr_lake ?
			    "run and lake" : r->vr_run ? "run" : "lake",
			    (long long)r->vr_snaps, r->vr_snaps == 1 ? "" :
			    "s", age(m, sizeof (m), v->v_now, r->vr_made));
		}
		field(g, row, 2, g->g_w - 2, w);
		if ((size_t)(k + nver) == v->v_vsel)
			tv_row_at(g, row, TV_A_BAND);
	}
}

/*
 * Page 1: the column heads on row 3, then a row for each actor, a stall
 * on the line below its row, and the band's details pane at the
 * bottom where it is open, the list above it; the band's row kept in
 * sight, and the window kept full where the lines allow. Its keys.
 */
static const char *
houses(struct tv *v, struct tv_grid *g)
{
	struct dlines l;
	struct actor *a;
	size_t n = actors(v, &a), i, ln, at = 0, end;
	int vis = g->g_h - 5, p = 0, row;
	char t[512];

	if (n > 0 && v->v_detail) {
		p = details(v, &a[v->v_sel], &l, t, sizeof (t)) + 2;
		p = p < vis - 1 ? p : vis - 1;
		vis -= p;
	}
	for (i = 0, ln = 0; i < n; i++) {
		at = i == v->v_sel ? ln : at;
		ln += stall(&a[i]) != NULL ? 2 : 1;
	}
	end = n > 0 && stall(&a[v->v_sel]) != NULL ? at + 1 : at;
	sight(&v->v_top, at, end, ln, (size_t)vis);
	(void) tv_put(g, 3, C_NAME, TV_A_TEXT, "NAME");
	(void) tv_put(g, 3, C_KIND, TV_A_TEXT, "KIND");
	(void) tv_put(g, 3, C_MADE, TV_A_TEXT, "MADE");
	(void) tv_put(g, 3, C_SCHED, TV_A_TEXT, "SCHEDULE");
	(void) tv_put(g, 3, C_BEAM, TV_A_TEXT, "BEAM");
	(void) tv_put(g, 3, C_STATE, TV_A_TEXT, "STATE");
	for (i = 0, row = 4 - (int)v->v_top; i < n; i++, row++) {
		if (row >= 4 && row < 4 + vis) {
			arow(v, g, row, &a[i]);
			if (i == v->v_sel)
				tv_row_at(g, row, TV_A_BAND);
		}
		if (stall(&a[i]) != NULL && ++row >= 4 && row < 4 + vis) {
			(void) tv_put(g, row, C_STALL, TV_A_TEXT, "stalled: ");
			field(g, row, C_STALL + 9, g->g_w, stall(&a[i]));
		}
	}
	if (p > 0)
		pane(v, g, &a[v->v_sel], g->g_h - 1 - p);
	free(a);
	return (v->v_detail ? dkeys : hkeys);
}

/*
 * At ROW, the badges of the foundation or the house made from R, as
 * page 1 draws them, or AVAILABLE where none is.
 */
static void
made(struct tv_grid *g, int row, const struct tv_facts *f,
    const struct tv_recipe *r)
{
	size_t i;

	for (i = 0; i < f->t_nfound; i++) {
		if (is(r->rc_kind, "foundation") &&
		    is(f->t_found[i].f_name, r->rc_name)) {
			fbadge(g, row, &f->t_found[i]);
			return;
		}
	}
	for (i = 0; i < f->t_nhouse; i++) {
		if (is(f->t_house[i].h_kind, r->rc_kind) &&
		    is(f->t_house[i].h_name, r->rc_name)) {
			hbadges(g, row, &f->t_house[i]);
			return;
		}
	}
	(void) badge(g, row, C_STATE, TV_A_SLATE, "AVAILABLE");
}

/*
 * The line of text at P into B, cut to fit, its tabs taken to the next
 * eighth column: the next line's start.
 */
static const char *
line(const char *p, char *b, size_t len)
{
	size_t k = 0;

	for (; *p != '\0' && *p != '\n' && k + 8 < len; p++) {
		b[k++] = *p != '\t' ? *p : ' ';
		while (*p == '\t' && k % 8 != 0)
			b[k++] = ' ';
	}
	b[k] = '\0';
	p += strcspn(p, "\n");
	return (*p == '\n' ? p + 1 : p);
}

/*
 * shtetl show's text, from row 3 to the key bar: a line to a row from
 * the first shown, cut at the edge, the window kept full where the
 * lines allow. Its keys.
 */
static const char *
shown(struct tv *v, struct tv_grid *g)
{
	const char *p;
	char b[1024];
	size_t n, i;
	int row;

	for (p = v->v_text, n = 0; *p != '\0'; n++)
		p = line(p, b, sizeof (b));
	sight(&v->v_ttop, v->v_ttop, v->v_ttop, n, (size_t)(g->g_h - 4));
	for (p = v->v_text, i = 0; i < v->v_ttop; i++)
		p = line(p, b, sizeof (b));
	for (row = 3; row < g->g_h - 1 && *p != '\0'; row++) {
		p = line(p, b, sizeof (b));
		(void) tv_put(g, row, C_NAME, TV_A_TEXT, b);
	}
	return (tkeys);
}

/*
 * The add box: the remote, then the name, as typed, the field the keys
 * go to on the band, each showing its end where it is longer; and
 * what shtetl repo does. Its keys.
 */
static const char *
adding(const struct tv *v, struct tv_grid *g)
{
	int l = 10, r = g->g_w - 11, fw = r - 21, i;
	const char *s;
	char b[300];

	ruled(g, 4, 10, l, r, "add a recipe repository");
	for (i = 2; i > 0; i--) {
		s = v->v_req[i];
		s += strlen(s) > (size_t)fw ? strlen(s) - (size_t)fw : 0;
		(void) snprintf(b, sizeof (b), "%-*s", fw, s);
		(void) tv_put(g, 7 - i, l + 2, TV_A_TEXT, i == 2 ? "remote" :
		    "name");
		(void) tv_put(g, 7 - i, l + 10, i == v->v_field ? TV_A_BAND :
		    TV_A_TEXT, b);
	}
	(void) tv_put(g, 8, l + 2, TV_A_TEXT,
	    "shtetl writes it to remotes.recipes in shtetl.conf;");
	(void) tv_put(g, 9, l + 2, TV_A_TEXT,
	    "the next foundation build clones it.");
	return (akeys);
}

/*
 * The create box: the foundations to put the house on, the band on the
 * one chosen, which the list scrolls to keep in sight. Its keys.
 */
static const char *
creating(struct tv *v, struct tv_grid *g)
{
	const struct tv_facts *f = &v->v_f;
	size_t room = (size_t)(g->g_h - 7), top = 0, i, n;
	int l = 10, r = g->g_w - 11, row;
	char t[300], b[300];

	n = f->t_nfound < room ? f->t_nfound : room;
	(void) snprintf(t, sizeof (t), "create %s on", v->v_req[1]);
	ruled(g, 4, 5 + (int)n, l, r, t);
	(void) on(&v->v_fsel, f->t_nfound);
	sight(&top, v->v_fsel, v->v_fsel, f->t_nfound, room);
	for (i = top, row = 5; i < top + n; i++, row++) {
		(void) snprintf(b, sizeof (b), " %-*.*s", r - l - 2, r - l - 2,
		    f->t_found[i].f_name);
		(void) tv_put(g, row, l + 1, i == v->v_fsel ? TV_A_BAND :
		    TV_A_TEXT, b);
	}
	return (ckeys);
}

/*
 * The quiz's box: the question, then the answer as typed, its end where
 * it is longer, a * for each character of one not to be shown. Its keys.
 */
static const char *
asking(const struct tv *v, struct tv_grid *g)
{
	int l = 2, r = g->g_w - 3, fw = r - l - 3, i;
	size_t n = strlen(v->v_ans);
	char b[1024];

	(void) snprintf(b, sizeof (b), "create %s", v->v_req[1]);
	ruled(g, 4, 7, l, r, b);
	(void) snprintf(b, sizeof (b), "%.*s", fw, v->v_words);
	(void) tv_put(g, 5, l + 2, TV_A_TEXT, b);
	(void) snprintf(b, sizeof (b), "%-*s", fw,
	    v->v_ans + (n > (size_t)fw ? n - (size_t)fw : 0));
	for (i = 0; v->v_hide && b[i] != '\0' && (size_t)i < n; i++)
		b[i] = '*';
	(void) tv_put(g, 6, l + 2, TV_A_BAND, b);
	return (qkeys);
}

/*
 * The recipe builder's box (t-builder; plan 1): not plumbed, saying so.
 * Its keys.
 */
static const char *
building(struct tv_grid *g)
{
	static const char *const said[] = {
		"Not plumbed yet. This is where a recipe will be put",
		"together by asking: its kind, its foundation, its",
		"packages, its data, and what it requires. How that",
		"works is still to be decided."
	};
	int i;

	ruled(g, 4, 9, 10, g->g_w - 11, "recipe builder");
	for (i = 0; i < 4; i++)
		(void) tv_put(g, 5 + i, 12, TV_A_TEXT, said[i]);
	return (bkeys);
}

/*
 * Page 2 (t-recipes): from row 3, the recipe repositories, each its
 * name, whether it is cloned, the count of its recipes and its remote,
 * cut at the edge; then every recipe, by the name shtetl show takes,
 * the repository it is in or top, and the state of what is made from
 * it. The recipes scroll below their heads, the band's kept in sight.
 * A box open, or show's text, is drawn instead. Its keys.
 */
static const char *
recipes(struct tv *v, struct tv_grid *g)
{
	const struct tv_facts *f = &v->v_f;
	const struct tv_recipe *r;
	size_t i, k, n;
	char w[32];
	int row;

	if (v->v_text != NULL)
		return (shown(v, g));
	if (v->v_box == TV_B_ADD)
		return (adding(v, g));
	if (v->v_box == TV_B_CREATE)
		return (creating(v, g));
	if (v->v_box == TV_B_QUIZ)
		return (asking(v, g));
	if (v->v_box == TV_B_BUILD)
		return (building(g));
	(void) tv_put(g, 3, C_NAME, TV_A_TEXT, "REPOSITORY");
	(void) tv_put(g, 3, C_CLONED, TV_A_TEXT, "CLONED");
	(void) tv_put(g, 3, C_COUNT, TV_A_TEXT, "RECIPES");
	(void) tv_put(g, 3, C_REMOTE, TV_A_TEXT, "REMOTE");
	for (i = 0, row = 4; i < f->t_nrepo && row < g->g_h - 3; i++, row++) {
		for (k = 0, n = 0; k < f->t_nrecipe; k++)
			n += is(f->t_recipe[k].rc_in, f->t_repo[i].rp_name);
		(void) snprintf(w, sizeof (w), "%zu", n);
		field(g, row, C_NAME, C_CLONED - 1, f->t_repo[i].rp_name);
		(void) tv_put(g, row, C_CLONED, TV_A_TEXT,
		    f->t_repo[i].rp_cloned ? "yes" : "no");
		(void) tv_put(g, row, C_COUNT, TV_A_TEXT, w);
		(void) tv_put(g, row, C_REMOTE, TV_A_TEXT,
		    f->t_repo[i].rp_remote);
	}
	(void) tv_put(g, ++row, C_NAME, TV_A_TEXT, "RECIPE");
	(void) tv_put(g, row, C_FROM, TV_A_TEXT, "FROM");
	(void) tv_put(g, row++, C_STATE, TV_A_TEXT, "STATE");
	(void) on(&v->v_rsel, f->t_nrecipe);
	sight(&v->v_rtop, v->v_rsel, v->v_rsel, f->t_nrecipe,
	    (size_t)(g->g_h - 1 - row));
	for (i = v->v_rtop; i < f->t_nrecipe && row < g->g_h - 1; i++, row++) {
		r = &f->t_recipe[i];
		field(g, row, C_NAME, C_FROM - 1, r->rc_recipe);
		field(g, row, C_FROM, C_STATE - 1, r->rc_in[0] != '\0' ?
		    r->rc_in : "top");
		made(g, row, f, r);
		if (i == v->v_rsel)
			tv_row_at(g, row, TV_A_BAND);
	}
	return (rkeys);
}

/* N bytes as zfs list says them, into W: in 1024s, a decimal below 10. */
static const char *
bytes(char *w, size_t len, int64_t n)
{
	double d = (double)n;
	int i;

	for (i = 0; d >= 1024 && i < 6; i++)
		d /= 1024;
	(void) snprintf(w, len, i > 0 && d < 10 ? "%.1f%c" : "%.0f%c", d,
	    "BKMGTPE"[i]);
	return (w);
}

/*
 * P's row at ROW: its name and health; the share allocated, a bar of 12
 * cells in eighths in the terminal's own color, and its percent, the
 * bar yellow with a FULL badge above 80 percent; allocated of its size;
 * and its vdevs, each its type but a lone disk's and its disks' paths,
 * cut at the edge.
 */
static void
prow(struct tv_grid *g, int row, const struct tv_pool *p)
{
	int64_t e = p->pl_size > 0 ? p->pl_alloc * 96 / p->pl_size : 0;
	int full = p->pl_alloc * 100 > p->pl_size * 80, col;
	char w[512], a[16], b[16];
	size_t i;

	field(g, row, C_NAME, C_HEALTH - 1, p->pl_name);
	field(g, row, C_HEALTH, C_BAR - 1, p->pl_health);
	for (col = C_BAR; col < C_BAR + 12; col++, e -= 8) {
		if (e > 0)
			tv_putc(g, row, col, full ? TV_A_FG_YELLOW : TV_A_TEXT,
			    (uint32_t)TV_CH_EIGHTHS(e < 8 ? e : 8));
		else
			tv_putc(g, row, col, TV_A_TEXT, TV_CH_SHADE);
	}
	(void) snprintf(w, sizeof (w), "%3lld%%", (long long)(p->pl_size > 0 ?
	    p->pl_alloc * 100 / p->pl_size : 0));
	(void) tv_put(g, row, C_PCT, TV_A_TEXT, w);
	if (full)
		(void) badge(g, row, C_FULL, TV_A_YELLOW, "FULL");
	(void) snprintf(w, sizeof (w), "%s of %s", bytes(a, sizeof (a),
	    p->pl_alloc), bytes(b, sizeof (b), p->pl_size));
	field(g, row, C_SIZE, C_DISKS - 1, w);
	for (i = 0, col = C_DISKS; i < p->pl_nvdev; i++) {
		if (i > 0)
			col = tv_put(g, row, col, TV_A_TEXT, "; ");
		(void) snprintf(w, sizeof (w), "%s: ", p->pl_vdev[i].vd_type);
		if (!is(p->pl_vdev[i].vd_type, "disk"))
			col = tv_put(g, row, col, TV_A_TEXT, w);
		col = tv_put(g, row, col, TV_A_TEXT, joined(w, sizeof (w),
		    p->pl_vdev[i].vd_disks, p->pl_vdev[i].vd_ndisks, ", "));
	}
}

/* The pool the space SP is on, or "". */
static const char *
pooled(const struct tv_facts *f, const char *sp)
{
	size_t i, k;

	for (i = 0; i < f->t_npool; i++) {
		for (k = 0; k < f->t_pool[i].pl_nspaces; k++) {
			if (is(f->t_pool[i].pl_spaces[k], sp))
				return (f->t_pool[i].pl_name);
		}
	}
	return ("");
}

/*
 * D's name as page 3 shows it, into W: its space's name, then the rest
 * of it below the space's root, or the whole name where the space is
 * not listed; its middle cut out where it is longer than N.
 */
static const char *
dname(char *w, size_t len, const struct tv_facts *f,
    const struct tv_dataset *d, int n)
{
	char b[1024];
	size_t i, k, h = (size_t)(n - 3) / 2;

	(void) snprintf(b, sizeof (b), "%s", d->ds_name);
	for (i = 0; i < f->t_nspace; i++) {
		if (is(f->t_space[i].sp_name, d->ds_space))
			(void) snprintf(b, sizeof (b), "%s%s", d->ds_space,
			    d->ds_name + strlen(f->t_space[i].sp_root));
	}
	if ((k = strlen(b)) <= (size_t)n)
		(void) snprintf(w, len, "%s", b);
	else
		(void) snprintf(w, len, "%.*s...%s", (int)h, b,
		    b + k - ((size_t)n - 3 - h));
	return (w);
}

/*
 * The houses but BUT that see D, each read-only after it where it sees
 * D so, into W.
 */
static const char *
seers(char *w, size_t len, const struct tv_facts *f,
    const struct tv_dataset *d, const char *but)
{
	const struct tv_house *h;
	size_t i, k, n = 0;

	w[0] = '\0';
	for (i = 0; i < f->t_nhouse; i++) {
		h = &f->t_house[i];
		if (is(h->h_name, but))
			continue;
		for (k = 0; k < h->h_nsees; k++) {
			if (is(h->h_sees[k].se_ds, d->ds_name) && n < len)
				n += (size_t)snprintf(w + n, len - n, "%s%s%s",
				    n > 0 ? ", " : "", h->h_name,
				    h->h_sees[k].se_ro ? " read-only" : "");
		}
	}
	return (w);
}

/*
 * Page 3 (t-resources; plan 1, 2): from row 3, the pools the spaces are
 * on; the spaces, each its root and its pool; then the datasets of the
 * spaces, each its name, its sizes, its owner and the houses but its
 * owner that see it. AVAIL, which is its pool's free space for a
 * dataset without a quota, is drawn where the window has its six
 * columns beyond the floor; at the floor the name has them (ruled
 * 2026-12-26). The datasets scroll below their heads, the window kept
 * full. Its keys.
 */
static const char *
resources(struct tv *v, struct tv_grid *g)
{
	const struct tv_facts *f = &v->v_f;
	const struct tv_dataset *d;
	int o = g->g_w - D_OWNER, a = g->g_w >= TV_MIN_W + 6 ? 6 : 0;
	int u = o - 12 - a, row = 4;
	char w[512], b[16];
	size_t i;

	(void) tv_put(g, 3, C_NAME, TV_A_TEXT, "POOL");
	(void) tv_put(g, 3, C_HEALTH, TV_A_TEXT, "HEALTH");
	(void) tv_put(g, 3, C_BAR, TV_A_TEXT, "USED");
	(void) tv_put(g, 3, C_DISKS, TV_A_TEXT, "DISKS");
	for (i = 0; i < f->t_npool; i++)
		prow(g, row++, &f->t_pool[i]);
	(void) tv_put(g, ++row, C_NAME, TV_A_TEXT, "SPACE");
	(void) tv_put(g, row, C_ROOT, TV_A_TEXT, "ROOT");
	(void) tv_put(g, row++, C_POOL, TV_A_TEXT, "POOL");
	for (i = 0; i < f->t_nspace; i++, row++) {
		field(g, row, C_NAME, C_ROOT - 1, f->t_space[i].sp_name);
		field(g, row, C_ROOT, C_POOL - 1, f->t_space[i].sp_root);
		(void) tv_put(g, row, C_POOL, TV_A_TEXT, pooled(f,
		    f->t_space[i].sp_name));
	}
	(void) tv_put(g, ++row, C_NAME, TV_A_TEXT, "DATASET");
	(void) tv_put(g, row, u, TV_A_TEXT, "USED");
	(void) tv_put(g, row, u + 6, TV_A_TEXT, "REFER");
	if (a > 0)
		(void) tv_put(g, row, u + 12, TV_A_TEXT, "AVAIL");
	(void) tv_put(g, row, o, TV_A_TEXT, "OWNER");
	(void) tv_put(g, row++, o + 11, TV_A_TEXT, "SEEN BY");
	sight(&v->v_dtop, v->v_dtop, v->v_dtop, f->t_ndataset,
	    (size_t)(g->g_h - 1 - row));
	for (i = v->v_dtop; i < f->t_ndataset && row < g->g_h - 1; i++, row++) {
		d = &f->t_dataset[i];
		(void) tv_put(g, row, C_NAME, TV_A_TEXT, dname(w, sizeof (w), f,
		    d, u - 3));
		(void) tv_put(g, row, u, TV_A_TEXT, bytes(b, sizeof (b),
		    d->ds_used));
		(void) tv_put(g, row, u + 6, TV_A_TEXT, bytes(b, sizeof (b),
		    d->ds_refer));
		if (a > 0)
			(void) tv_put(g, row, u + 12, TV_A_TEXT, bytes(b,
			    sizeof (b), d->ds_avail));
		field(g, row, o, o + 10, d->ds_house[0] != '\0' ?
		    d->ds_house : "-");
		(void) tv_put(g, row, o + 11, TV_A_TEXT, seers(w, sizeof (w), f,
		    d, d->ds_house));
	}
	return (pkeys);
}

/*
 * Two of the graphs' lines at ROW and COL, an arrow's head after them
 * where HEAD: the column after.
 */
static int
rule(struct tv_grid *g, int row, int col, int head)
{
	tv_putc(g, row, col++, TV_A_TEXT, TV_CH_LINE);
	tv_putc(g, row, col++, TV_A_TEXT, TV_CH_LINE);
	if (head)
		tv_putc(g, row, col++, TV_A_TEXT, TV_CH_ARROW);
	return (col);
}

/*
 * At ROW from G_EDGE, the edge from the owner of S, a dataset the house
 * B's jail sees, through it to B: how and where B sees it.
 */
static void
edge(struct tv_grid *g, int row, const struct tv_seen *s,
    const struct tv_house *b)
{
	char w[512];
	int col;

	col = tv_put(g, row, rule(g, row, G_EDGE, 0), TV_A_TEXT, " owns ");
	(void) snprintf(w, sizeof (w), " %s:%s ", s->se_house, s->se_data);
	col = tv_put(g, row, rule(g, row, col, 1), TV_A_TEXT, w);
	(void) snprintf(w, sizeof (w), " %sat %s ", s->se_ro ?
	    "read-only " : "", s->se_at);
	col = tv_put(g, row, rule(g, row, col, 0), TV_A_TEXT, w);
	(void) snprintf(w, sizeof (w), " %s", b->h_name);
	(void) tv_put(g, row, rule(g, row, col, 1), TV_A_TEXT, w);
}

/*
 * Page 1 as a graph (t-graph; plan 1), its heads into G and its lines
 * into C: the actors as the list has them, each foundation and the
 * houses on it, and after each house an edge for each dataset of its
 * own another house's jail sees, a line to each.
 */
static void
hgraph(struct tv *v, struct tv_grid *g, struct tv_grid *c)
{
	const struct tv_facts *f = &v->v_f;
	const struct tv_house *h, *b;
	struct actor *a;
	size_t n = actors(v, &a), i, k, j, e;
	int row;

	(void) tv_put(g, 3, C_NAME, TV_A_TEXT, "BUILT ON");
	(void) tv_put(g, 3, G_EDGE, TV_A_TEXT, "OWNS AND REQUIRES");
	for (i = 0; i < n; i++) {
		row = tv_grid_row(c);
		named(c, row, &a[i], G_EDGE - 1);
		h = a[i].a_h;
		for (k = 0, e = 0; h != NULL && k < f->t_nhouse; k++) {
			b = &f->t_house[k];
			for (j = 0; b != h && j < b->h_nsees; j++) {
				if (!is(b->h_sees[j].se_house, h->h_name))
					continue;
				if (e++ > 0)
					row = tv_grid_row(c);
				edge(c, row, &b->h_sees[j], b);
			}
		}
	}
	free(a);
}

/* The layers the recipes A and B begin with alike: their count. */
static size_t
shared(const struct tv_recipe *a, const struct tv_recipe *b)
{
	size_t n = 0;

	while (n < a->rc_nlayers && n < b->rc_nlayers &&
	    is(a->rc_layers[n], b->rc_layers[n]))
		n++;
	return (n);
}

/* qsort(3)'s order of two recipes, by their layers, nearest last. */
static int
bylayers(const void *x, const void *y)
{
	const struct tv_recipe *a = *(const struct tv_recipe *const *)x;
	const struct tv_recipe *b = *(const struct tv_recipe *const *)y;
	size_t n = shared(a, b);

	if (n < a->rc_nlayers && n < b->rc_nlayers)
		return (strcmp(a->rc_layers[n], b->rc_layers[n]));
	return ((a->rc_nlayers > b->rc_nlayers) -
	    (a->rc_nlayers < b->rc_nlayers));
}

/*
 * Whether the layer at depth D of the recipe I, of the N in S sorted by
 * their layers, has another after it below the same layer: a recipe
 * after I that begins with I's first D layers and not with its D + 1.
 */
static int
later(const struct tv_recipe *const *s, size_t n, size_t i, size_t d)
{
	size_t j;

	for (j = i + 1; j < n; j++) {
		if (shared(s[i], s[j]) == d)
			return (1);
	}
	return (0);
}

/*
 * Page 2 as a graph (t-graph; plan 1), its heads into G and its lines
 * into C: the recipes' layers as a tree, each below the one before it,
 * nearest last, those that recipes begin with alike drawn once; at each
 * recipe's own file, the state of what is made from it, as the list
 * draws it. A recipe refused has no layers, and is the list's alone.
 */
static void
rgraph(struct tv *v, struct tv_grid *g, struct tv_grid *c)
{
	const struct tv_facts *f = &v->v_f;
	const struct tv_recipe **s;
	size_t n = 0, i, d, k;
	int row = 0, col;

	(void) tv_put(g, 3, C_NAME, TV_A_TEXT, "LAYERS, NEAREST LAST");
	(void) tv_put(g, 3, C_STATE, TV_A_TEXT, "STATE");
	s = sh_calloc(f->t_nrecipe + 1, sizeof (*s));
	for (i = 0; i < f->t_nrecipe; i++) {
		if (f->t_recipe[i].rc_nlayers > 0)
			s[n++] = &f->t_recipe[i];
	}
	qsort(s, n, sizeof (*s), bylayers);
	for (i = 0; i < n; i++) {
		for (d = i > 0 ? shared(s[i - 1], s[i]) : 0;
		    d < s[i]->rc_nlayers; d++) {
			row = tv_grid_row(c);
			for (k = 1, col = C_NAME; k < d; k++, col += 3) {
				if (later(s, n, i, k))
					tv_putc(c, row, col, TV_A_TEXT,
					    TV_CH_BAR);
			}
			if (d > 0) {
				tv_putc(c, row, col, TV_A_TEXT, later(s, n, i,
				    d) ? TV_CH_TEE : TV_CH_ELBOW);
				tv_putc(c, row, col + 1, TV_A_TEXT, TV_CH_LINE);
				col += 3;
			}
			field(c, row, col, C_STATE - 1, s[i]->rc_layers[d]);
		}
		made(c, row, f, s[i]);
	}
	free(s);
}

/*
 * Page 3 as a graph (t-graph; plan 1), its heads into G and its lines
 * into C: each space after its pool, and below it those of its datasets
 * a house's jail sees, each its name as the list has it, its owner, and
 * every house that sees it.
 */
static void
pgraph(struct tv *v, struct tv_grid *g, struct tv_grid *c)
{
	const struct tv_facts *f = &v->v_f;
	const struct tv_dataset **d;
	int o = g->g_w - G_OWNER, m = g->g_w - G_IN, row;
	size_t i, k, n;
	char w[512];

	(void) tv_put(g, 3, C_NAME, TV_A_TEXT, "POOL");
	(void) tv_put(g, 3, G_SPACE, TV_A_TEXT, "SPACE, DATASET");
	(void) tv_put(g, 3, o, TV_A_TEXT, "OWNER");
	(void) tv_put(g, 3, m, TV_A_TEXT, "MOUNTED IN");
	d = sh_calloc(f->t_ndataset + 1, sizeof (*d));
	for (i = 0; i < f->t_nspace; i++) {
		row = tv_grid_row(c);
		field(c, row, C_NAME, G_RULE - 1, pooled(f,
		    f->t_space[i].sp_name));
		(void) rule(c, row, G_RULE, 0);
		(void) tv_put(c, row, G_SPACE, TV_A_TEXT,
		    f->t_space[i].sp_name);
		for (k = 0, n = 0; k < f->t_ndataset; k++) {
			if (is(f->t_dataset[k].ds_space,
			    f->t_space[i].sp_name) && seers(w, sizeof (w), f,
			    &f->t_dataset[k], "")[0] != '\0')
				d[n++] = &f->t_dataset[k];
		}
		for (k = 0; k < n; k++) {
			row = tv_grid_row(c);
			tv_putc(c, row, G_SPACE, TV_A_TEXT, k + 1 < n ?
			    TV_CH_TEE : TV_CH_ELBOW);
			tv_putc(c, row, G_SPACE + 1, TV_A_TEXT, TV_CH_LINE);
			(void) tv_put(c, row, G_SPACE + 3, TV_A_TEXT, dname(w,
			    sizeof (w), f, d[k], o - G_SPACE - 4));
			field(c, row, o, m - 1, d[k]->ds_house[0] != '\0' ?
			    d[k]->ds_house : "-");
			(void) tv_put(c, row, m, TV_A_TEXT, seers(w,
			    sizeof (w), f, d[k], ""));
		}
	}
	free(d);
}

/*
 * The page V is on as a graph (t-graph), its heads on row 3 and its
 * lines drawn into a grid of their own, as many as it has, of which the
 * window shows those from V_GTOP, kept full where the lines allow. Its
 * keys.
 */
static const char *
graph(struct tv *v, struct tv_grid *g)
{
	struct tv_grid c = { .g_w = g->g_w, .g_ascii = g->g_ascii };
	size_t vis = (size_t)(g->g_h - 5), w = (size_t)g->g_w, i;

	if (v->v_page == TV_P_HOUSES)
		hgraph(v, g, &c);
	else if (v->v_page == TV_P_RECIPES)
		rgraph(v, g, &c);
	else
		pgraph(v, g, &c);
	sight(&v->v_gtop, v->v_gtop, v->v_gtop, (size_t)c.g_h, vis);
	for (i = 0; i < vis && v->v_gtop + i < (size_t)c.g_h; i++)
		(void) memcpy(&g->g_c[(4 + i) * w], &c.g_c[(v->v_gtop + i) *
		    w], w * sizeof (*c.g_c));
	tv_grid_free(&c);
	return (gkeys);
}

/*
 * The ruled box on rows 0 to 2: the tabs, then the machine's line, the
 * system the host runs and outer space in it, cut at the box's edge
 * where it is longer, the counts at its end drawn whole or not at all.
 */
static void
header(const struct tv *v, struct tv_grid *g)
{
	const struct tv_facts *f = &v->v_f;
	char tabs[128], line[512];
	size_t i, n = 0;
	int col;

	for (i = 0; i < 3; i++)
		n += (size_t)snprintf(tabs + n, sizeof (tabs) - n,
		    i == (size_t)v->v_page ? " [%zu %s]" : "  %zu %s", i + 1,
		    pages[i]);
	(void) snprintf(tabs + n, sizeof (tabs) - n, " --+");
	for (col = 1; col < g->g_w - 1; col++) {
		(void) tv_put(g, 0, col, TV_A_TEXT, "-");
		(void) tv_put(g, 2, col, TV_A_TEXT, "-");
	}
	(void) tv_put(g, 0, 0, TV_A_TEXT, "+-- shtetl ");
	(void) tv_put(g, 0, g->g_w - (int)strlen(tabs), TV_A_TEXT, tabs);
	(void) snprintf(line, sizeof (line), "| host %s    ", v->v_host);
	col = tv_put(g, 1, 0, TV_A_TEXT, line);
	for (i = 0; i < f->t_nhouse; i++) {
		if (f->t_house[i].h_booted[0] == '\0')
			continue;
		(void) snprintf(line, sizeof (line), "runs %s    ",
		    f->t_house[i].h_name);
		col = tv_put(g, 1, col, TV_A_TEXT, line);
	}
	if (f->t_outer)
		col = badge(g, 1, col, TV_A_MAGENTA, "OUTER SPACE") + 3;
	(void) snprintf(line, sizeof (line), "daemon %s    %s%s    ",
	    v->v_up ? "up" : "down", f->t_beam[0] != '\0' ? "beam " :
	    "no beam", f->t_beam);
	col = tv_put(g, 1, col, TV_A_TEXT, line);
	(void) snprintf(line, sizeof (line), "%zu foundation%s, %zu house%s",
	    f->t_nfound, f->t_nfound == 1 ? "" : "s", f->t_nhouse,
	    f->t_nhouse == 1 ? "" : "s");
	if (col + (int)strlen(line) <= g->g_w - 2)
		(void) tv_put(g, 1, col, TV_A_TEXT, line);
	(void) tv_put(g, 1, g->g_w - 2, TV_A_TEXT, " |");
	(void) tv_put(g, 2, 0, TV_A_TEXT, "+");
	(void) tv_put(g, 2, g->g_w - 1, TV_A_TEXT, "+");
}

void
tv_reply(struct tv *v, const char *out, const char *err)
{
	struct tv_facts f;

	v->v_up = out[0] != '\0';
	(void) snprintf(v->v_bar, sizeof (v->v_bar), "%.*s",
	    (int)strcspn(err, "\n"), err);
	if (v->v_up && tv_read(out, &f, v->v_bar, sizeof (v->v_bar)) == 0) {
		tv_facts_free(&v->v_f);
		v->v_f = f;
	}
}

int
tv_small(int w, int h, char *err, size_t len)
{
	if (w >= TV_MIN_W && h >= TV_MIN_H)
		return (0);
	(void) snprintf(err, len, "a terminal of %d by %d: needs %d by %d",
	    w, h, TV_MIN_W, TV_MIN_H);
	return (-1);
}

/*
 * The key bar says, first of all, the question asked, cut so that its
 * y/n is seen; then what the last act's reply said, then the facts'
 * error, then the keys.
 */
void
tv_draw(struct tv *v, struct tv_grid *g)
{
	const char *b;
	char q[sizeof (v->v_ask) + 8];

	header(v, g);
	if (v->v_graph)
		b = graph(v, g);
	else if (v->v_page == TV_P_HOUSES)
		b = houses(v, g);
	else if (v->v_page == TV_P_RECIPES)
		b = recipes(v, g);
	else
		b = resources(v, g);
	(void) snprintf(q, sizeof (q), "%.*s  y/n", g->g_w - 6, v->v_ask);
	if (v->v_ask[0] != '\0')
		b = q;
	else if (v->v_said[0] != '\0')
		b = v->v_said;
	else if (v->v_bar[0] != '\0')
		b = v->v_bar;
	(void) tv_put(g, g->g_h - 1, 0, TV_A_BAR, b);
	tv_row_at(g, g->g_h - 1, TV_A_BAR);
}

/* The request of the N words W kept, to be asked or sent. */
static void
words(struct tv *v, int n, const char *const *w)
{
	int i;

	for (i = 0; i < n; i++)
		(void) snprintf(v->v_req[i], sizeof (v->v_req[i]), "%s", w[i]);
	v->v_nreq = n;
}

/*
 * The request VERB NAME, and ARG where it is not NULL, kept, and asked
 * in the key bar: the question Q, which names NAME alone; a restore's
 * ARG, its version or save, is the pane's band, a name too long for the bar.
 */
static void
ask(struct tv *v, const char *q, const char *verb, const char *name,
    const char *arg)
{
	const char *w[] = { verb, name, arg };

	words(v, arg != NULL ? 3 : 2, w);
	(void) snprintf(v->v_ask, sizeof (v->v_ask), q, name);
}

/*
 * V's request to be sent, its box closed, and the bar saying it until
 * the reply.
 */
static void
send(struct tv *v)
{
	size_t k;
	int i;

	v->v_box = TV_B_NONE;
	v->v_go = 1;
	k = (size_t)snprintf(v->v_said, sizeof (v->v_said), "shtetl");
	for (i = 0; i < v->v_nreq && k < sizeof (v->v_said); i++)
		k += (size_t)snprintf(v->v_said + k, sizeof (v->v_said) - k,
		    " %s", v->v_req[i]);
}

/*
 * Page 1's keys: the band, and in the details the line chosen, move
 * here, and the draw keeps each on one there is. The acts are asked of
 * whatever is on the band, the daemon refusing what it refuses; the
 * update, a house's roll, of a house, a foundation's roll another act.
 * A roll of the system the host runs goes through outer space, which
 * ends the session, and nobody is there to answer a conflict.
 */
static void
hkey(struct tv *v, int key)
{
	const struct tv_house *h;
	struct actor *a;
	const char *name;

	if (actors(v, &a) == 0) {
		free(a);
		return;
	}
	h = a[v->v_sel].a_h;
	name = h != NULL ? h->h_name : a[v->v_sel].a_f->f_name;
	if (key == TV_K_UP && v->v_detail)
		v->v_vsel -= v->v_vsel > 0;
	else if (key == TV_K_UP)
		v->v_sel -= v->v_sel > 0;
	else if (key == TV_K_DOWN && v->v_detail)
		v->v_vsel++;
	else if (key == TV_K_DOWN)
		v->v_sel++;
	else if (key == TV_K_ENTER && !v->v_detail) {
		/* the active version chosen first */
		v->v_detail = 1;
		for (v->v_vsel = 0; h != NULL && v->v_vsel < h->h_nver &&
		    !is(h->h_ver[v->v_vsel].vr_name, h->h_version);
		    v->v_vsel++)
			;
	} else if (key == TV_K_ESC)
		v->v_detail = 0;
	else if (key == 'u' && h != NULL)
		ask(v, h->h_booted[0] != '\0' ? "update %s through outer "
		    "space? this session ends; a conflict stalls it" :
		    "update %s?", "roll", name, NULL);
	else if (key == 's')
		ask(v, "save %s?", "save", name, NULL);
	else if (key == 'f')
		ask(v, "freeze %s? no update reaches it until it is rolled",
		    "freeze", name, NULL);
	else if (key == 'a')
		ask(v, h != NULL && h->h_booted[0] != '\0' ?
		    "boot %s from now on? nothing restarts" :
		    "activate %s through outer space? this session ends",
		    "activate", name, NULL);
	else if (key == 'r' && v->v_detail && h != NULL &&
	    v->v_vsel >= h->h_nver && h->h_nsaves > 0)
		ask(v, "take %s back to this save? what came after it is "
		    "destroyed", "restore", name,
		    h->h_saves[v->v_vsel - h->h_nver]);
	else if (key == 'r' && v->v_detail && h != NULL && h->h_nver > 0)
		ask(v, "restore %s? its newer versions are destroyed, and it "
		    "is frozen", "restore", name, h->h_ver[v->v_vsel].vr_name);
	free(a);
}

/*
 * Page 2's keys: in show's text, up and down scroll it and esc closes
 * it. Else the band moves, and the draw keeps it on a recipe there is;
 * enter sends show for the band's recipe, at once, since it changes
 * nothing; c opens the box to create the house of a container's or a
 * system's recipe, a foundation being made by its own first roll; a
 * opens the box to add a repository; b the builder's.
 */
static void
rkey(struct tv *v, int key)
{
	const struct tv_recipe *r = NULL;

	if (v->v_text != NULL) {
		if (key == TV_K_UP)
			v->v_ttop -= v->v_ttop > 0;
		else if (key == TV_K_DOWN)
			v->v_ttop++;
		else if (key == TV_K_ESC) {
			free(v->v_text);
			v->v_text = NULL;
		}
		return;
	}
	if (on(&v->v_rsel, v->v_f.t_nrecipe))
		r = &v->v_f.t_recipe[v->v_rsel];
	if (key == TV_K_UP)
		v->v_rsel -= v->v_rsel > 0;
	else if (key == TV_K_DOWN)
		v->v_rsel++;
	else if (key == TV_K_ENTER && r != NULL) {
		const char *w[] = { "show", r->rc_recipe };

		words(v, 2, w);
		send(v);
	} else if (key == 'c' && r != NULL && !is(r->rc_kind, "foundation")) {
		const char *w[] = { "create", r->rc_name, "--on", "" };

		words(v, 4, w);
		v->v_box = TV_B_CREATE;
		v->v_fsel = 0;
	} else if (key == 'a') {
		const char *w[] = { "repo", "", "" };

		words(v, 3, w);
		v->v_box = TV_B_ADD;
		v->v_field = 2;
	} else if (key == 'b')
		v->v_box = TV_B_BUILD;
}

/*
 * The create box's keys: up and down choose the foundation, and the
 * draw keeps it on one there is; enter sends create H --on F, where
 * there is one.
 */
static void
pick(struct tv *v, int key)
{
	if (key == TV_K_UP)
		v->v_fsel -= v->v_fsel > 0;
	else if (key == TV_K_DOWN)
		v->v_fsel++;
	else if (key == TV_K_ENTER && on(&v->v_fsel, v->v_f.t_nfound)) {
		(void) snprintf(v->v_req[3], sizeof (v->v_req[3]), "%s",
		    v->v_f.t_found[v->v_fsel].f_name);
		send(v);
	}
}

/*
 * KEY typed into the field S, of LEN: printable ASCII goes to its end,
 * and backspace takes the last from it.
 */
static void
typed(char *s, size_t len, int key)
{
	size_t n = strlen(s);

	if (key == TV_K_BACK && n > 0)
		s[n - 1] = '\0';
	else if (key >= ' ' && key <= '~' && n + 1 < len) {
		s[n] = (char)key;
		s[n + 1] = '\0';
	}
}

/*
 * The add box's keys: tab moves to the other field, and enter sends
 * repo NAME REMOTE as typed, the daemon refusing what it refuses.
 */
static void
add(struct tv *v, int key)
{
	if (key == TV_K_ENTER)
		send(v);
	else if (key == '\t')
		v->v_field = 3 - v->v_field;
	else
		typed(v->v_req[v->v_field], sizeof (v->v_req[0]), key);
}

/* The quiz's box's keys: enter closes it, once there is an answer. */
static void
answer(struct tv *v, int key)
{
	if (key != TV_K_ENTER)
		typed(v->v_ans, sizeof (v->v_ans), key);
	else if (v->v_ans[0] != '\0')
		v->v_box = TV_B_NONE;
}

/*
 * A question in the key bar takes the next key as its answer, and
 * nothing else does: y sends the request, any other key lets it go.
 * A box takes every key, q too, esc closing it with nothing sent, and
 * any key the builder's. g turns every page into its graph and back,
 * and a graph takes no key but up and down, which scroll it, and the
 * pages' and q.
 */
int
tv_key(struct tv *v, int key)
{
	enum tv_box b = v->v_box;

	v->v_bar[0] = '\0';
	v->v_said[0] = '\0';
	if (v->v_ask[0] != '\0') {
		v->v_ask[0] = '\0';
		if (key == 'y')
			send(v);
		else
			v->v_nreq = 0;
		return (0);
	}
	if (b != TV_B_NONE && (key == TV_K_ESC || b == TV_B_BUILD)) {
		v->v_box = TV_B_NONE;
		v->v_nreq = 0;
	} else if (b == TV_B_CREATE)
		pick(v, key);
	else if (b == TV_B_ADD)
		add(v, key);
	else if (b == TV_B_QUIZ)
		answer(v, key);
	if (b != TV_B_NONE)
		return (0);
	if (key >= '1' && key <= '3') {
		v->v_page = (enum tv_page)(key - '1');
		v->v_gtop = 0;
	}
	if (key == 'q')
		return (1);
	if (key == 'g')
		v->v_graph = !v->v_graph;
	else if (v->v_graph)
		scroll(&v->v_gtop, key);
	else if (v->v_page == TV_P_HOUSES)
		hkey(v, key);
	else if (v->v_page == TV_P_RECIPES)
		rkey(v, key);
	else
		scroll(&v->v_dtop, key);
	return (0);
}

void
tv_quiz(struct tv *v, const char *words, int hide)
{
	v->v_box = TV_B_QUIZ;
	v->v_words = words;
	v->v_hide = hide;
	v->v_ans[0] = '\0';
	v->v_said[0] = '\0';
}

void
tv_step(struct tv *v, const char *step)
{
	(void) snprintf(v->v_said, sizeof (v->v_said), "shtetl %s %s: %s",
	    v->v_req[0], v->v_req[1], step);
}

void
tv_done(struct tv *v, int rc, const char *out, const char *err)
{
	const char *s = rc == 0 ? out : err;

	if (rc == 0 && is(v->v_req[0], "show")) {
		v->v_text = sh_strdup(out);
		v->v_ttop = 0;
		v->v_said[0] = '\0';
	} else if (s[0] != '\0')
		(void) snprintf(v->v_said, sizeof (v->v_said), "%.*s",
		    (int)strcspn(s, "\n"), s);
	else
		(void) snprintf(v->v_said, sizeof (v->v_said), "%s %s: %s",
		    v->v_req[0], v->v_req[1], rc == 0 ? "done" :
		    v->v_nreq == 0 ? "cancelled" : "refused");
	v->v_go = 0;
	v->v_nreq = 0;
}
