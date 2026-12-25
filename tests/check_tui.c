/*
 * check_tui: shtetl-tui's pages, through their grids (sprint 2, family
 * TV in tests/MATRIX.md): the facts read, the daemon's reply taken,
 * each page drawn at the floor's size and wider, and the keys answered.
 * The terminal itself is the box's (TV19 to TV25).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "tui/tui.h"

/*
 * The facts of a site in every state page 1 badges, as UCL: a frozen
 * house is a stall whose reason is the word, STALLED until the facts
 * say it apart.
 */
static const char site[] =
	"spaces { lake = tank/lake; run = fast/run; }\n"
	"foundations [\n"
	"  { name = box; state = idle; version = v2; },\n"
	"  { name = lean; state = rolling; version = v1; step = build; },\n"
	"  { name = edge; state = waiting; },\n"
	"  { name = old; state = stalled; version = v1;\n"
	"    stall = \"build: exited 2\"; },\n"
	"]\n"
	"houses [\n"
	"  { name = apache; kind = container; state = active;\n"
	"    version = v1-apache; queued = [ v2 ]; },\n"
	"  { name = db; kind = container; state = stalled; version = v1-db;\n"
	"    stall = frozen; queued = [ v2, v3 ]; },\n"
	"  { name = nginx; kind = container; state = active;\n"
	"    version = v2-nginx; },\n"
	"  { name = php; kind = container; state = held; version = v1-php;\n"
	"    by = nginx; },\n"
	"  { name = router; kind = system; state = stalled;\n"
	"    version = v1-router; stall = \"commands: net: exited 1\"; },\n"
	"  { name = s2sys; kind = system; state = rolling;\n"
	"    version = v1-s2sys; step = replay; queued = [ v3 ]; },\n"
	"  { name = web; kind = container; state = rolling;\n"
	"    version = v1-web; step = save; },\n"
	"  { name = new; kind = container; state = creating; },\n"
	"  { name = zed; kind = container; state = failed; },\n"
	"]\n"
	"beam { state = converging; step = send; left = 3; }\n";

static const char bar[] = " 1-3 pages  q quit";

static struct tv v;
static struct tv_grid g;
static char *text;

static int
is(const char *a, const char *b)
{
	return (strcmp(a, b) == 0);
}

/* DOC taken as the daemon's reply, nothing on standard error. */
static void
facts(const char *doc)
{
	tv_reply(&v, doc, "");
	CHECK(v.v_up && is(v.v_bar, ""));
}

/* V drawn at W by H: the grid's text, the grid kept in G. */
static void
draw(int w, int h)
{
	tv_grid_free(&g);
	free(text);
	tv_grid_init(&g, w, h);
	tv_draw(&v, &g);
	text = tv_grid_text(&g);
}

/* Row R of the last drawing. */
static const char *
row(int r)
{
	static char buf[512];
	const char *p = text;

	for (; r > 0; r--)
		p = strchr(p, '\n') + 1;
	(void) snprintf(buf, sizeof (buf), "%.*s", (int)strcspn(p, "\n"), p);
	return (buf);
}

/* What the cell at R and C of the last drawing is drawn in. */
static int
at(int r, int c)
{
	return (g.g_c[r * g.g_w + c].c_at);
}

/* The character of the cell at R and C of the last drawing. */
static int
ch(int r, int c)
{
	return ((int)g.g_c[r * g.g_w + c].c_ch);
}

int
main(void)
{
	static const char json[] =
	    "{\n    \"spaces\": {\n        \"lake\": \"tank/lake\"\n    },\n"
	    "    \"foundations\": [\n\n    ],\n    \"houses\": [\n\n    ]\n}\n";
	char err[256], many[4096];
	size_t n;
	int i;

	v.v_host = "kidon";

	/*
	 * TV1: before the daemon first answers, the facts zeroed: the
	 * header says so, and page 1 has no rows
	 */
	draw(80, 24);
	CHECK(is(row(1), "| host kidon    daemon down    no beam    "
	    "0 foundations, 0 houses              |"));
	CHECK(is(row(3), "  NAME          KIND       STATE") && is(row(4), ""));

	/*
	 * TV2: shtetl facts' JSON read, as the daemon writes it (FA1): no
	 * foundation, no house, no beam
	 */
	facts(json);
	CHECK(v.v_f.t_nfound == 0 && v.v_f.t_nhouse == 0 &&
	    is(v.v_f.t_beam, ""));

	/* TV3: what is no document, or no object, refused, why said */
	CHECK(tv_read("{ x", &v.v_f, err, sizeof (err)) == -1 &&
	    strncmp(err, "facts: ", 7) == 0 && v.v_f.t_nhouse == 0);
	CHECK(tv_read("[ 1 ]", &v.v_f, err, sizeof (err)) == -1 &&
	    is(err, "facts: not a document"));

	/*
	 * TV4: a document a daemon of another version might send: a key
	 * missing is a blank, an array that is not one no rows, an
	 * element that is no object a row of blanks
	 */
	facts("houses [ { name = a; }, 7 ]\nfoundations { name = x; }\n"
	    "beam = 1;\n");
	CHECK(v.v_f.t_nfound == 0 && v.v_f.t_nhouse == 2 &&
	    is(v.v_f.t_house[0].h_kind, "") &&
	    is(v.v_f.t_house[1].h_name, "") &&
	    v.v_f.t_house[1].h_nqueued == 0 && is(v.v_f.t_beam, ""));

	/*
	 * TV5: page 1 at the floor: the ruled header with its tabs and
	 * the machine's line, the column heads, a row for each
	 * foundation and then each house, each with its state's badge,
	 * UPDATE n after it where versions wait, and the key bar on the
	 * last row
	 */
	facts(site);
	draw(80, 24);
	CHECK(is(row(0), "+-- shtetl ------------------------------ "
	    "[1 houses]  2 recipes  3 resources --+"));
	CHECK(is(row(1), "| host kidon    daemon up    beam converging    "
	    "4 foundations, 9 houses        |"));
	CHECK(is(row(2), "+------------------------------------------------"
	    "------------------------------+"));
	CHECK(is(row(3), "  NAME          KIND       STATE"));
	CHECK(is(row(4), "  box           foundation  CURRENT"));
	CHECK(is(row(5), "  lean          foundation  BUILDING build"));
	CHECK(is(row(6), "  edge          foundation  WAITING"));
	CHECK(is(row(7), "  old           foundation  STALLED"));
	CHECK(is(row(8), "  apache        container   UPDATE 1"));
	CHECK(is(row(9), "  db            container   STALLED   UPDATE 2"));
	CHECK(is(row(10), "  nginx         container   CURRENT"));
	CHECK(is(row(11), "  php           container   HELD nginx"));
	CHECK(is(row(12), "  router        system      STALLED"));
	CHECK(is(row(13), "  s2sys         system      ROLLING replay   "
	    "UPDATE 1"));
	CHECK(is(row(14), "  web           container   SAVING"));
	CHECK(is(row(15), "  new           container   ROLLING"));
	CHECK(is(row(16), "  zed           container   FAILED"));
	for (i = 17; i < 23; i++)
		CHECK(is(row(i), ""));
	CHECK(is(row(23), bar));

	/*
	 * TV6: each badge black on its color, the word's every cell and
	 * the blank either side, and the gap after it not: CURRENT green,
	 * BUILDING and ROLLING cyan, WAITING and HELD slate, STALLED and
	 * FAILED red, UPDATE blue, SAVING yellow; the key bar reversed
	 * across the whole row
	 */
	CHECK(at(4, 27) == TV_A_GREEN && at(4, 35) == TV_A_GREEN &&
	    at(4, 36) != TV_A_GREEN);
	CHECK(at(5, 28) == TV_A_CYAN && at(6, 28) == TV_A_SLATE &&
	    at(7, 28) == TV_A_RED && at(8, 28) == TV_A_BLUE);
	CHECK(at(9, 28) == TV_A_RED && at(9, 36) == TV_A_TEXT &&
	    at(9, 37) == TV_A_BLUE && at(11, 28) == TV_A_SLATE &&
	    at(12, 28) == TV_A_RED && at(13, 28) == TV_A_CYAN &&
	    at(13, 45) == TV_A_BLUE && at(14, 28) == TV_A_YELLOW &&
	    at(15, 28) == TV_A_CYAN && at(16, 28) == TV_A_RED);
	CHECK(at(23, 0) == TV_A_BAR && at(23, 79) == TV_A_BAR);

	/*
	 * TV7: the band on the first row: the row on bright black, its
	 * badge its own color; down and up move it, and stop at either
	 * end
	 */
	CHECK(at(4, 0) == TV_A_BAND && at(4, 79) == TV_A_BAND &&
	    at(4, 28) == TV_A_GREEN && at(5, 0) == TV_A_TEXT);
	CHECK(tv_key(&v, TV_K_UP) == 0 && v.v_sel == 0);
	CHECK(tv_key(&v, TV_K_DOWN) == 0 && v.v_sel == 1);
	draw(80, 24);
	CHECK(at(4, 0) == TV_A_TEXT && at(5, 0) == TV_A_BAND);
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_sel == 12 && at(16, 0) == TV_A_BAND);

	/*
	 * TV8: more rows than the window holds, 21 for 19: the band moved
	 * past the last row shown scrolls them, its row kept in sight
	 */
	n = (size_t)snprintf(many, sizeof (many), "foundations [ { name = "
	    "box; state = idle; } ]\nhouses [\n");
	for (i = 0; i < 20; i++)
		n += (size_t)snprintf(many + n, sizeof (many) - n,
		    "{ name = h%02d; kind = container; state = active; },\n",
		    i);
	(void) snprintf(many + n, sizeof (many) - n, "]\n");
	v.v_sel = 0;
	facts(many);
	draw(80, 24);
	CHECK(is(row(4), "  box           foundation  CURRENT") &&
	    is(row(22), "  h17           container   CURRENT"));
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_sel == 20 && is(row(4), "  h01           container   "
	    "CURRENT") && is(row(22), "  h19           container   "
	    "CURRENT") && at(22, 0) == TV_A_BAND);
	for (i = 0; i < 19; i++)
		(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_sel == 1 && is(row(4), "  h00           container   "
	    "CURRENT") && at(4, 0) == TV_A_BAND);
	(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(is(row(4), "  box           foundation  CURRENT") &&
	    at(4, 0) == TV_A_BAND);

	/* TV9: facts that shrink: the band on the last row there is */
	v.v_sel = 20;
	facts(site);
	draw(80, 24);
	CHECK(v.v_sel == 12 && at(16, 0) == TV_A_BAND &&
	    is(row(4), "  box           foundation  CURRENT"));

	/*
	 * TV10: pages 2 and 3 by their keys, the tab bracketed and
	 * nothing of page 1 drawn; the band's keys do nothing there; 1
	 * back, the band where it was
	 */
	CHECK(tv_key(&v, '2') == 0 && v.v_page == TV_P_RECIPES);
	draw(80, 24);
	CHECK(is(row(0), "+-- shtetl ------------------------------ "
	    " 1 houses [2 recipes]  3 resources --+") && is(row(3), "") &&
	    is(row(23), bar));
	CHECK(tv_key(&v, TV_K_UP) == 0 && v.v_sel == 12);
	CHECK(tv_key(&v, '3') == 0 && v.v_page == TV_P_RESOURCES);
	draw(80, 24);
	CHECK(is(row(0), "+-- shtetl ------------------------------ "
	    " 1 houses  2 recipes [3 resources] --+") && is(row(4), ""));
	CHECK(tv_key(&v, '1') == 0 && v.v_page == TV_P_HOUSES);
	draw(80, 24);
	CHECK(at(16, 0) == TV_A_BAND);

	/* TV11: a key the TUI has no use for: nothing */
	CHECK(tv_key(&v, 'z') == 0 && v.v_page == TV_P_HOUSES &&
	    v.v_sel == 12);

	/*
	 * TV12: a reply with a document and a word on standard error, as
	 * a status that cannot read the config gives (FA6): the facts
	 * taken, the error's first line in the key bar in place of the
	 * keys, until the next key
	 */
	tv_reply(&v, "houses [ { name = a; kind = system; state = active; "
	    "} ]\n", "shtetl: config: gone\nmore\n");
	draw(80, 24);
	CHECK(v.v_up && v.v_f.t_nhouse == 1 &&
	    is(row(23), "shtetl: config: gone") && ch(23, 20) == ' ' &&
	    at(23, 79) == TV_A_BAR);
	(void) tv_key(&v, 'z');
	draw(80, 24);
	CHECK(is(row(23), bar));

	/*
	 * TV13: no reply, the daemon down: said in the header, why in the
	 * key bar, the last facts kept
	 */
	facts(site);
	tv_reply(&v, "", "shtetl: /var/run/shtetl.sock: Connection refused\n");
	draw(80, 24);
	CHECK(!v.v_up && strstr(row(1), "    daemon down    ") != NULL &&
	    is(row(4), "  box           foundation  CURRENT") &&
	    is(row(23), "shtetl: /var/run/shtetl.sock: Connection refused"));

	/*
	 * TV14: a reply that cannot be read: why in the key bar, the
	 * daemon up, the last facts kept
	 */
	tv_reply(&v, "{ x", "");
	draw(80, 24);
	CHECK(v.v_up && strncmp(row(23), "facts: ", 7) == 0 &&
	    v.v_f.t_nhouse == 9);

	/*
	 * TV15: the beam as the header says it, its state: converged and
	 * retrying (none, where the daemon has no lake or no run, is
	 * TV1's); the counts in the singular
	 */
	facts("beam { state = converged; }\n");
	draw(80, 24);
	CHECK(strstr(row(1), "    beam converged    0 foundations, 0 houses ")
	    != NULL);
	facts("beam { state = retrying; failing = [ x ]; at = 1766600000; "
	    "}\nfoundations [ { name = f; state = idle; } ]\n"
	    "houses [ { name = a; kind = system; state = active; } ]\n");
	draw(80, 24);
	CHECK(strstr(row(1), "    beam retrying    1 foundation, 1 house ") !=
	    NULL);

	/*
	 * TV16: wider than the floor: the header and the key bar fill the
	 * width; a line longer than the box cut at its edge
	 */
	draw(100, 30);
	CHECK(strlen(row(0)) == 100 && strlen(row(1)) == 100 &&
	    strlen(row(2)) == 100 && is(row(29), bar) &&
	    at(29, 99) == TV_A_BAR);
	v.v_host = "a-host-whose-name-is-longer-than-any-box-has-room-for";
	draw(80, 24);
	CHECK(is(row(1) + 70, " up    b |"));
	v.v_host = "kidon";

	/*
	 * TV26: bytes that are not printable ASCII, in a message and in a
	 * name: each drawn as ?, none reaching the terminal
	 */
	tv_reply(&v, "houses [ { name = \"a\\u001b[2Jb\"; kind = system; "
	    "state = active; } ]\n", "shtetl: x\ty\n");
	draw(80, 24);
	CHECK(is(row(4), "  a?[2Jb        system      CURRENT") &&
	    is(row(23), "shtetl: x?y"));

	/* TV17: q, from any page */
	CHECK(tv_key(&v, 'q') == 1);
	v.v_page = TV_P_RESOURCES;
	CHECK(tv_key(&v, 'q') == 1);

	/* TV18: the floor, 80 by 24: below it refused, said */
	CHECK(tv_small(80, 24, err, sizeof (err)) == 0 &&
	    tv_small(100, 50, err, sizeof (err)) == 0);
	CHECK(tv_small(79, 24, err, sizeof (err)) == -1 &&
	    is(err, "a terminal of 79 by 24: needs 80 by 24"));
	CHECK(tv_small(80, 23, err, sizeof (err)) == -1 &&
	    is(err, "a terminal of 80 by 23: needs 80 by 24"));

	tv_facts_free(&v.v_f);
	tv_grid_free(&g);
	free(text);
	return (0);
}
