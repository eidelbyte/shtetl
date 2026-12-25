/*
 * The pages drawn into a grid, and the keys answered: the frame of
 * sprints/tui-design.html, its ruled header, its key bar and page 1's
 * rows with their state badges (t-frame). Nothing here knows a
 * terminal or UCL.
 */

#include <stdio.h>
#include <string.h>

#include "tui/tui.h"

static const char *const pages[] = { "houses", "recipes", "resources" };
static const char keys[] = " 1-3 pages  q quit";

/*
 * A badge, WORD with a blank either side in black on AT's color, at ROW
 * and COL: the column after the gap that follows it.
 */
static int
badge(struct tv_grid *g, int row, int col, int at, const char *word)
{
	char b[132];

	(void) snprintf(b, sizeof (b), " %s ", word);
	return (tv_put(g, row, col, at, b) + 1);
}

static int
is(const char *a, const char *b)
{
	return (strcmp(a, b) == 0);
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
fbadge(struct tv_grid *g, int row, int col, const struct tv_found *f)
{
	char w[128];

	if (is(f->f_state, "idle"))
		(void) badge(g, row, col, TV_A_GREEN, "CURRENT");
	else if (is(f->f_state, "waiting"))
		(void) badge(g, row, col, TV_A_SLATE, "WAITING");
	else if (is(f->f_state, "rolling"))
		(void) badge(g, row, col, TV_A_CYAN,
		    stepped(w, sizeof (w), "BUILDING", f->f_step));
	else
		(void) badge(g, row, col, TV_A_RED, "STALLED");
}

/*
 * H's badges: its state, and then UPDATE n where n versions wait for
 * it, CURRENT where it is active and none do. Every act, a create, a
 * start, an upgrade, a roll or a restore, is ROLLING at its step, and
 * SAVING at a save. A freeze is a stall whose reason is the word
 * frozen, so it is STALLED here until the facts say it apart
 * (t-facts-houses): nothing reads a stall's text.
 */
static void
hbadges(struct tv_grid *g, int row, int col, const struct tv_house *h)
{
	char w[128];

	if (is(h->h_state, "failed"))
		col = badge(g, row, col, TV_A_RED, "FAILED");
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
	else if (h->h_nqueued == 0)
		col = badge(g, row, col, TV_A_GREEN, "CURRENT");
	if (h->h_nqueued > 0) {
		(void) snprintf(w, sizeof (w), "UPDATE %zu", h->h_nqueued);
		(void) badge(g, row, col, TV_A_BLUE, w);
	}
}

/*
 * The ruled box on rows 0 to 2: the tabs, then the machine's line, cut
 * at the box's edge where it is longer.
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
	(void) snprintf(line, sizeof (line), "| host %s    daemon %s    "
	    "%s%s    %zu foundation%s, %zu house%s", v->v_host,
	    v->v_up ? "up" : "down", f->t_beam[0] != '\0' ? "beam " :
	    "no beam", f->t_beam, f->t_nfound, f->t_nfound == 1 ? "" : "s",
	    f->t_nhouse, f->t_nhouse == 1 ? "" : "s");
	(void) tv_put(g, 1, 0, TV_A_TEXT, line);
	(void) tv_put(g, 1, g->g_w - 2, TV_A_TEXT, " |");
	(void) tv_put(g, 2, 0, TV_A_TEXT, "+");
	(void) tv_put(g, 2, g->g_w - 1, TV_A_TEXT, "+");
}

/* Page 1: the column heads on row 3, then a row for each actor. */
static void
houses(struct tv *v, struct tv_grid *g)
{
	const struct tv_facts *f = &v->v_f;
	size_t n = f->t_nfound + f->t_nhouse, vis = (size_t)g->g_h - 5, i;
	char name[14];
	int row;

	if (v->v_sel >= n)
		v->v_sel = n > 0 ? n - 1 : 0;
	if (v->v_sel < v->v_top)
		v->v_top = v->v_sel;
	if (v->v_sel >= v->v_top + vis)
		v->v_top = v->v_sel - vis + 1;
	(void) tv_put(g, 3, 2, TV_A_TEXT, "NAME");
	(void) tv_put(g, 3, 16, TV_A_TEXT, "KIND");
	(void) tv_put(g, 3, 27, TV_A_TEXT, "STATE");
	for (i = v->v_top, row = 4; i < n && row < g->g_h - 1; i++, row++) {
		if (i < f->t_nfound) {
			(void) snprintf(name, sizeof (name), "%s",
			    f->t_found[i].f_name);
			(void) tv_put(g, row, 16, TV_A_TEXT, "foundation");
			fbadge(g, row, 27, &f->t_found[i]);
		} else {
			(void) snprintf(name, sizeof (name), "%s",
			    f->t_house[i - f->t_nfound].h_name);
			(void) tv_put(g, row, 16, TV_A_TEXT,
			    f->t_house[i - f->t_nfound].h_kind);
			hbadges(g, row, 27, &f->t_house[i - f->t_nfound]);
		}
		(void) tv_put(g, row, 2, TV_A_TEXT, name);
		if (i == v->v_sel)
			tv_row_at(g, row, TV_A_BAND);
	}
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

void
tv_draw(struct tv *v, struct tv_grid *g)
{
	header(v, g);
	if (v->v_page == TV_P_HOUSES)
		houses(v, g);
	(void) tv_put(g, g->g_h - 1, 0, TV_A_BAR,
	    v->v_bar[0] != '\0' ? v->v_bar : keys);
	tv_row_at(g, g->g_h - 1, TV_A_BAR);
}

/* The band moved here; page 1's draw keeps it on a row there is. */
int
tv_key(struct tv *v, int key)
{
	v->v_bar[0] = '\0';
	if (key >= '1' && key <= '3')
		v->v_page = (enum tv_page)(key - '1');
	else if (v->v_page == TV_P_HOUSES && key == TV_K_UP && v->v_sel > 0)
		v->v_sel--;
	else if (v->v_page == TV_P_HOUSES && key == TV_K_DOWN)
		v->v_sel++;
	return (key == 'q');
}
