/*
 * The pages drawn into a grid, and the keys answered: the frame of
 * sprints/tui-design.html, its ruled header and its key bar (t-frame),
 * and page 1 whole, its rows, its details and its acts (t-houses), and
 * the update (t-handoff). Nothing here knows a terminal or UCL.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/mem.h"
#include "tui/tui.h"

static const char *const pages[] = { "houses", "recipes", "resources" };
static const char keys[] = " 1-3 pages  q quit";
static const char hkeys[] =
	" u update  s save  f freeze  a activate  enter details  1-3 pages"
	"  q quit";
static const char dkeys[] =
	" up/dn  u update  s save  f freeze  r restore  a activate  esc back"
	"  q quit";

/*
 * Page 1's columns, laid out for the floor's 80: a name of 12, and
 * STATE with room for STALLED and UPDATE n; a wider window widens
 * STATE alone.
 */
enum { C_NAME = 2, C_KIND = 15, C_MADE = 26, C_SCHED = 34, C_BEAM = 48,
	C_STATE = 60, C_STALL = 18 };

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
 * Page 1's actors, into *AP: each foundation, then the houses on it,
 * a tree's line before each; then the houses on none of them. The band
 * kept on one of them, and the version chosen on one of its house's.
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
	if (n > 0 && a[v->v_sel].a_h != NULL && v->v_vsel >=
	    a[v->v_sel].a_h->h_nver)
		v->v_vsel = a[v->v_sel].a_h->h_nver > 0 ?
		    a[v->v_sel].a_h->h_nver - 1 : 0;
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

/* A's row at ROW: its mark, its tree's line, and its columns. */
static void
arow(const struct tv *v, struct tv_grid *g, int row, const struct actor *a)
{
	const struct tv_found *f = a->a_f;
	const struct tv_house *h = a->a_h;
	char w[512], t[32];

	if (f != NULL) {
		field(g, row, C_NAME, C_KIND - 1, f->f_name);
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
	if (h->h_booted[0] != '\0' || h->h_jail)
		tv_putc(g, row, 0, h->h_booted[0] != '\0' ? TV_A_FG_MAGENTA :
		    TV_A_FG_GREEN, TV_CH_DIAMOND);
	if (a->a_tree != 0)
		tv_putc(g, row, C_NAME, TV_A_TEXT, a->a_tree);
	field(g, row, a->a_tree != 0 ? C_NAME + 2 : C_NAME, C_KIND - 1,
	    h->h_name);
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
	return (l->d_n + (int)a->a_h->h_nver);
}

/*
 * A's details pane from row TOP to the key bar: a ruled box with A's
 * title, its lines, and a house's versions, * before the active one,
 * the band on the one chosen, which the versions shown scroll to keep
 * in sight; what else does not fit is cut. A version says where it is
 * and its snapshots before its age, which a long name pushes out.
 */
static void
pane(const struct tv *v, struct tv_grid *g, const struct actor *a, int top)
{
	const struct tv_ver *r;
	struct dlines l;
	char t[512], w[1024], m[32];
	int row, i, col, room, k, first;

	(void) details(v, a, &l, t, sizeof (t));
	room = g->g_h - 3 - top - l.d_n;
	first = (int)v->v_vsel >= room ? (int)v->v_vsel - room + 1 : 0;
	for (col = 1; col < g->g_w - 1; col++) {
		(void) tv_put(g, top, col, TV_A_TEXT, "-");
		(void) tv_put(g, g->g_h - 2, col, TV_A_TEXT, "-");
	}
	(void) snprintf(w, sizeof (w), "+-- %s ", t);
	field(g, top, 0, g->g_w - 1, w);
	(void) tv_put(g, top, g->g_w - 1, TV_A_TEXT, "+");
	(void) tv_put(g, g->g_h - 2, 0, TV_A_TEXT, "+");
	(void) tv_put(g, g->g_h - 2, g->g_w - 1, TV_A_TEXT, "+");
	for (row = top + 1, i = 0; row < g->g_h - 2; row++, i++) {
		(void) tv_put(g, row, 0, TV_A_TEXT, "|");
		(void) tv_put(g, row, g->g_w - 1, TV_A_TEXT, "|");
		if (i < l.d_n) {
			field(g, row, 2, g->g_w - 2, l.d_l[i]);
			continue;
		}
		if (a->a_h == NULL || (k = first + i - l.d_n) >=
		    (int)a->a_h->h_nver)
			continue;
		r = &a->a_h->h_ver[k];
		(void) snprintf(w, sizeof (w), "%-10s%c %s, %s, %lld "
		    "snapshot%s, made %s", i == l.d_n ? "versions" : "",
		    is(r->vr_name, a->a_h->h_version) ? '*' : ' ', r->vr_name,
		    r->vr_run && r->vr_lake ? "run and lake" : r->vr_run ?
		    "run" : "lake", (long long)r->vr_snaps, r->vr_snaps == 1 ?
		    "" : "s", age(m, sizeof (m), v->v_now, r->vr_made));
		field(g, row, 2, g->g_w - 2, w);
		if ((size_t)k == v->v_vsel)
			tv_row_at(g, row, TV_A_BAND);
	}
}

/*
 * Page 1: the column heads on row 3, then a row for each actor, a stall
 * on the line below its row, and the band's details pane at the
 * bottom where it is open, the list above it; the band's row kept in
 * sight, and the window kept full where the lines allow.
 */
static void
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
	if (v->v_top + (size_t)vis > ln)
		v->v_top = ln > (size_t)vis ? ln - (size_t)vis : 0;
	if (end >= v->v_top + (size_t)vis)
		v->v_top = end - (size_t)vis + 1;
	if (at < v->v_top)
		v->v_top = at;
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
	const char *b = v->v_page != TV_P_HOUSES ? keys : v->v_detail ?
	    dkeys : hkeys;
	char q[sizeof (v->v_ask) + 8];

	header(v, g);
	if (v->v_page == TV_P_HOUSES)
		houses(v, g);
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

/*
 * The request VERB NAME, and ARG where it is not NULL, kept, and asked
 * in the key bar: the question Q, which names NAME and then ARG.
 */
static void
ask(struct tv *v, const char *q, const char *verb, const char *name,
    const char *arg)
{
	(void) snprintf(v->v_req[0], sizeof (v->v_req[0]), "%s", verb);
	(void) snprintf(v->v_req[1], sizeof (v->v_req[1]), "%s", name);
	(void) snprintf(v->v_req[2], sizeof (v->v_req[2]), "%s",
	    arg != NULL ? arg : "");
	v->v_nreq = arg != NULL ? 3 : 2;
	(void) snprintf(v->v_ask, sizeof (v->v_ask), q, name, arg);
}

/*
 * A question in the key bar takes the next key as its answer, and
 * nothing else does: y sends the request, any other key lets it go.
 * Else the band, and in the details the version chosen, move here,
 * and the draw keeps each on one there is. The acts are asked of
 * whatever is on the band, the daemon refusing what it refuses; the
 * update, a house's roll, of a house, a foundation's roll another act.
 * A roll of the system the host runs goes through outer space, which
 * ends the session, and nobody is there to answer a conflict.
 */
int
tv_key(struct tv *v, int key)
{
	const struct tv_house *h;
	struct actor *a;
	const char *name;
	size_t n;

	v->v_bar[0] = '\0';
	v->v_said[0] = '\0';
	if (v->v_ask[0] != '\0') {
		v->v_ask[0] = '\0';
		if (key != 'y') {
			v->v_nreq = 0;
			return (0);
		}
		v->v_go = 1;
		(void) snprintf(v->v_said, sizeof (v->v_said),
		    "shtetl %s %s%s%s", v->v_req[0], v->v_req[1],
		    v->v_nreq > 2 ? " " : "", v->v_req[2]);
		return (0);
	}
	if (key >= '1' && key <= '3')
		v->v_page = (enum tv_page)(key - '1');
	if (key == 'q' || v->v_page != TV_P_HOUSES)
		return (key == 'q');
	if ((n = actors(v, &a)) == 0) {
		free(a);
		return (0);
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
		ask(v, "activate %s through outer space? this session ends",
		    "activate", name, NULL);
	else if (key == 'r' && v->v_detail && h != NULL && h->h_nver > 0)
		ask(v, "restore %s to %s? its newer versions are destroyed, "
		    "and it is frozen", "restore", name,
		    h->h_ver[v->v_vsel].vr_name);
	free(a);
	return (0);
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

	if (s[0] != '\0')
		(void) snprintf(v->v_said, sizeof (v->v_said), "%.*s",
		    (int)strcspn(s, "\n"), s);
	else
		(void) snprintf(v->v_said, sizeof (v->v_said), "%s %s: %s",
		    v->v_req[0], v->v_req[1], rc == 0 ? "done" : "refused");
	v->v_go = 0;
	v->v_nreq = 0;
}
