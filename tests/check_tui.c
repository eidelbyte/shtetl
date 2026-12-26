/*
 * check_tui: shtetl-tui's pages, through their grids (sprint 2, families
 * TV and TA in tests/MATRIX.md): the facts read, the daemon's reply
 * taken, each page drawn at the floor's size and wider, the keys
 * answered, and the acts asked and their replies said. The terminal
 * itself, and the requests sent, are the box's (TV19 to TV25, TV37,
 * TA9).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "tui/tui.h"

/* The characters beyond ASCII, as UTF-8, so that the source stays ASCII */
#define	TEE	"\xe2\x94\x9c"
#define	ELBOW	"\xe2\x94\x94"
#define	FULL	"\xe2\x96\x88"
#define	SHADE	"\xe2\x96\x91"
#define	DIAMOND	"\xe2\x97\x86"

/*
 * The facts of a site in every state page 1 badges, as UCL, no house on
 * a foundation the facts list: a frozen house's stall is the word, and
 * the fact frozen says it.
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
	"    stall = frozen; frozen = true; queued = [ v2, v3 ]; },\n"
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

/*
 * A town as sprints/tui-design.html draws it, at NOW: houses on each
 * foundation, their jails, the system the host runs, their versions
 * and what the lake lacks of them, what they see, and their layers.
 */
#define	NOW	1800000000
static const char town[] =
	"beam { state = converging; step = send; left = 3; }\n"
	"foundations [\n"
	"  { name = box; state = idle; version = v2; made = 1799967600;\n"
	"    schedule = [ \"0 3 * * *\" ]; },\n"
	"  { name = lean; state = rolling; version = v1; step = build;\n"
	"    made = 1799481600;\n"
	"    schedule = [ \"30 4 * * 0\", \"@reboot\" ]; },\n"
	"  { name = edge; state = waiting; },\n"
	"  { name = old; state = stalled; version = v1; made = 1799000000;\n"
	"    stall = \"build: exited 2\"; },\n"
	"]\n"
	"houses [\n"
	"  { name = apache; kind = container; state = active;\n"
	"    version = v1-apache; foundation = box; on = v1; queued = [ v2 ];\n"
	"    jail = true; made = 1799740800; left = 1;\n"
	"    versions = [ { name = v1-apache; made = 1799740800;\n"
	"      snapshots = 4; run = true; lake = true; } ];\n"
	"    sees = [ { house = nginx; data = www; at = /usr/local/www;\n"
	"      ro = true; }, { house = apache; data = logs;\n"
	"      at = /var/log/httpd; in = nginx; } ];\n"
	"    layers = [ shtetl.conf, web/common/tls.conf, apache.conf ]; },\n"
	"  { name = db; kind = container; state = stalled; version = v1-db;\n"
	"    stall = frozen; frozen = true; foundation = box; on = v1;\n"
	"    jail = true; made = 1799740800;\n"
	"    versions = [ { name = v1-db; made = 1799740800; snapshots = 2;\n"
	"      run = true; lake = true; } ]; },\n"
	"  { name = nginx; kind = container; state = active;\n"
	"    version = v2-nginx; foundation = box; on = v2; jail = true;\n"
	"    made = 1799967600;\n"
	"    versions = [ { name = v1-nginx; made = 1799740800;\n"
	"      snapshots = 3; lake = true; }, { name = v2-nginx;\n"
	"      made = 1799967600; snapshots = 2; run = true; lake = true; },\n"
	"      { name = v3-nginx; made = 1799990000; snapshots = 1;\n"
	"      lake = true; } ]; },\n"
	"  { name = php; kind = container; state = held; version = v1-php;\n"
	"    by = nginx; foundation = box; on = v1; made = 1799740800;\n"
	"    left = 5; versions = [ { name = v1-php; made = 1799740800;\n"
	"      snapshots = 8; run = true; } ]; },\n"
	"  { name = s2sys; kind = system; state = active; version = v2-s2sys;\n"
	"    foundation = box; on = v2; booted = v2-s2sys; queued = [ v3 ];\n"
	"    made = 1799996400;\n"
	"    versions = [ { name = v2-s2sys; made = 1799996400;\n"
	"      snapshots = 3; run = true; lake = true; } ]; },\n"
	"  { name = router; kind = system; state = stalled;\n"
	"    version = v1-router; stall = \"commands: router-net: exited 1\";\n"
	"    foundation = lean; on = v1; made = 1799481600; left = 2;\n"
	"    versions = [ { name = v1-router; made = 1799481600;\n"
	"      snapshots = 3; run = true; } ]; },\n"
	"  { name = web; kind = container; state = rolling; version = v1-web;\n"
	"    step = replay; foundation = lean; on = v1; queued = [ v2 ];\n"
	"    made = 1799481600; },\n"
	"  { name = new; kind = container; state = creating; },\n"
	"  { name = stray; kind = container; state = active;\n"
	"    version = v1-stray; foundation = gone; on = v1;\n"
	"    made = 1799740800; },\n"
	"]\n";

static const char bar[] = " 1-3 pages  q quit";
static const char hbar[] =
	" u update  s save  f freeze  a activate  enter details  1-3 pages"
	"  q quit";
static const char dbar[] =
	" up/dn  u update  s save  f freeze  r restore  a activate  esc back"
	"  q quit";

static struct tv v;
static struct tv_grid g;
static char *text;
static int ascii;		/* drawn as on a terminal without UTF-8 */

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
	tv_grid_init(&g, w, h, ascii);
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

/* Whether S begins with P. */
static int
starts(const char *s, const char *p)
{
	return (strncmp(s, p, strlen(p)) == 0);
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

/* V as the TUI starts, at NOW, and DOC its facts. */
static void
fresh(const char *doc)
{
	tv_facts_free(&v.v_f);
	(void) memset(&v, 0, sizeof (v));
	v.v_host = "kidon";
	v.v_now = NOW;
	facts(doc);
}

/*
 * Page 1 whole (t-houses): the town's rows, their columns, marks, bars
 * and badges; the stall's line; the header; the ages; and the same
 * drawn without UTF-8.
 */
static void
test_page(void)
{
	static const struct { int64_t ago; const char *says; } ages[] = {
		{ 0, "0m ago" }, { 59, "0m ago" }, { 3599, "59m ago" },
		{ 3600, "1h ago" }, { 86399, "23h ago" }, { 86400, "1d ago" },
		{ 100 * 86400 - 1, "99d ago" }, { 100 * 86400, "14w ago" },
		{ 100 * 604800 - 1, "99w ago" }, { 100 * 604800, "1y ago" }
	};
	char doc[4096];
	size_t n, i;

	/*
	 * TV27, TV28: the town at the floor: each foundation, then the
	 * houses on it on the tree's lines, the last on an elbow, then
	 * the houses on none the facts list; MADE as an age; SCHEDULE a
	 * foundation's first schedule as written and how many more, or by
	 * hand, with F for a container on F, by hand for a system, frozen
	 * for a frozen house; the beam's bar; the badges
	 */
	fresh(town);
	draw(80, 24);
	CHECK(is(row(4), "  box          foundation 9h ago  0 3 * * *"
	    "                  CURRENT"));
	CHECK(is(row(5), DIAMOND " " TEE " apache     container  3d ago  "
	    "with box      " FULL FULL FULL FULL FULL FULL SHADE SHADE " 1"
	    "   UPDATE 1"));
	CHECK(is(row(6), DIAMOND " " TEE " db         container  3d ago  "
	    "frozen        " FULL FULL FULL FULL FULL FULL FULL FULL
	    "     FROZEN"));
	CHECK(is(row(7), DIAMOND " " TEE " nginx      container  9h ago  "
	    "with box      " FULL FULL FULL FULL FULL FULL FULL FULL
	    "     CURRENT"));
	CHECK(is(row(8), "  " TEE " php        container  3d ago  with box"
	    "      " FULL FULL FULL SHADE SHADE SHADE SHADE SHADE " 5   HELD"
	    " nginx"));
	CHECK(is(row(9), DIAMOND " " ELBOW " s2sys      system     1h ago  "
	    "by hand       " FULL FULL FULL FULL FULL FULL FULL FULL
	    "     BOOTED   UPDATE 1"));
	CHECK(is(row(10), "  lean         foundation 6d ago  30 4 * * 0 +1"
	    "              BUILDING build"));
	CHECK(is(row(11), "  " TEE " router     system     6d ago  by hand"
	    "       " FULL FULL "\xe2\x96\x8b" SHADE SHADE SHADE SHADE SHADE
	    " 2   STALLED"));
	CHECK(is(row(12), "                  stalled: commands: router-net: "
	    "exited 1"));
	CHECK(is(row(13), "  " ELBOW " web        container  6d ago  with "
	    "lean     -            ROLLING replay"));
	CHECK(is(row(14), "  edge         foundation -       by hand"
	    "                    WAITING"));
	CHECK(is(row(15), "  old          foundation 11d ago by hand"
	    "                    STALLED"));
	CHECK(is(row(16), "                  stalled: build: exited 2"));
	CHECK(is(row(17), "  new          container  -       by hand       -"
	    "            ROLLING"));
	CHECK(is(row(18), "  stray        container  3d ago  with gone     -"
	    "            CURRENT"));
	CHECK(is(row(19), ""));

	/*
	 * TV29: the marks: green where a container's jail runs, magenta
	 * for the system the host runs, none else; on the band, the mark
	 * its own color
	 */
	CHECK(at(5, 0) == TV_A_FG_GREEN && at(9, 0) == TV_A_FG_MAGENTA &&
	    ch(8, 0) == ' ' && ch(18, 0) == ' ');
	(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(at(5, 0) == TV_A_FG_GREEN && at(5, 1) == TV_A_BAND);

	/*
	 * TV30: the beam's bar: of the snapshots the run holds, the share
	 * the lake has, in eighths of eight cells, the filled ones blue
	 * and the rest shaded: 3 of 4 six cells, 1 of 3 two and five
	 * eighths, every one full, none; the count after, where it is no
	 * more than two digits; "-" with nothing on the run, or no beam
	 */
	fresh(town);
	draw(80, 24);
	CHECK(at(5, 48) == TV_A_FG_BLUE && at(5, 53) == TV_A_FG_BLUE &&
	    at(5, 54) == TV_A_TEXT && ch(5, 54) == TV_CH_SHADE);
	CHECK(ch(11, 49) == TV_CH_EIGHTHS(8) && ch(11, 50) == 0x258b &&
	    at(11, 50) == TV_A_FG_BLUE && at(11, 51) == TV_A_TEXT);
	CHECK(ch(7, 55) == TV_CH_EIGHTHS(8) && at(7, 55) == TV_A_FG_BLUE);
	fresh("beam { state = converged; }\n"
	    "houses [ { name = a; kind = container; state = active;\n"
	    "  left = 8; versions = [ { name = v; snapshots = 8;\n"
	    "  run = true; } ]; },\n"
	    "  { name = b; kind = container; state = active;\n"
	    "  left = 100; versions = [ { name = v; snapshots = 200;\n"
	    "  run = true; } ]; },\n"
	    "  { name = c; kind = container; state = active;\n"
	    "  versions = [ { name = v; snapshots = 2; lake = true; } ]; }\n"
	    "]\n");
	draw(80, 24);
	CHECK(strstr(row(4), SHADE SHADE SHADE SHADE SHADE SHADE SHADE
	    SHADE " 8   CURRENT") != NULL && at(4, 48) != TV_A_FG_BLUE);
	CHECK(strstr(row(5), FULL FULL FULL FULL SHADE SHADE SHADE SHADE
	    "     CURRENT") != NULL && at(5, 51) == TV_A_FG_BLUE &&
	    at(5, 52) == TV_A_TEXT);
	CHECK(strstr(row(6), "by hand       -            CURRENT") != NULL);
	fresh("houses [ { name = a; kind = container; state = active;\n"
	    "  left = 1; versions = [ { name = v; snapshots = 2;\n"
	    "  run = true; } ]; } ]\n");
	draw(80, 24);
	CHECK(strstr(row(4), "by hand       -            CURRENT") != NULL);

	/*
	 * TV31: the badges page 1 adds: BOOTED magenta in place of
	 * CURRENT, UPDATE n after it (TV27); UPDATE n left out where it
	 * does not fit whole, as after ROLLING replay at the floor, and
	 * drawn where the window is wider; the state cut at the edge
	 * where it is longer, as HELD by a long name
	 */
	fresh(town);
	draw(80, 24);
	CHECK(at(9, 61) == TV_A_MAGENTA && at(9, 68) == TV_A_TEXT &&
	    at(9, 69) == TV_A_BLUE && at(13, 77) == TV_A_TEXT);
	draw(100, 24);
	CHECK(strstr(row(13), " ROLLING replay   UPDATE 1") != NULL &&
	    at(13, 78) == TV_A_BLUE);
	fresh("houses [ { name = php; kind = container; state = held;\n"
	    "  by = a-holder-whose-name-is-long; queued = [ v2 ]; } ]\n");
	draw(80, 24);
	CHECK(is(row(4) + 60, " HELD a-holder-whose") &&
	    at(4, 79) == TV_A_SLATE);

	/*
	 * TV32: a stall on the line below its row, at column 18, the
	 * band not on it (TV27 for where; none below a frozen house); the
	 * band on a row whose stall's line is past the window scrolled
	 * so that both are seen
	 */
	fresh(town);
	for (i = 0; i < 7; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(at(11, 0) == TV_A_BAND && at(12, 18) == TV_A_TEXT);
	n = (size_t)snprintf(doc, sizeof (doc), "foundations [ { name = "
	    "box; state = idle; } ]\nhouses [\n");
	for (i = 0; i < 18; i++)
		n += (size_t)snprintf(doc + n, sizeof (doc) - n, "{ name = "
		    "h%02zu; kind = container; state = %s; stall = why; },\n",
		    i, i == 17 ? "stalled" : "active");
	(void) snprintf(doc + n, sizeof (doc) - n, "]\n");
	fresh(doc);
	draw(80, 24);
	CHECK(starts(row(22), "  h17 ") && v.v_top == 0);
	for (i = 0; i < 18; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_top == 1 && starts(row(21), "  h17 ") &&
	    is(row(22), "                  stalled: why") &&
	    at(21, 0) == TV_A_BAND);

	/*
	 * TV33: the header: runs S, the system the host runs; OUTER SPACE
	 * in magenta where the host is in outer space; the counts left out
	 * where they do not fit whole, and drawn where they do
	 */
	fresh(town);
	draw(80, 24);
	CHECK(is(row(1), "| host kidon    runs s2sys    daemon up    beam "
	    "converging                     |"));
	draw(100, 24);
	CHECK(strstr(row(1), "    beam converging    4 foundations, 9 houses "
	    "  ") != NULL);
	fresh("outer = true;\nhouses [ { name = s2sys; kind = system;\n"
	    "  state = active; booted = v1; } ]\n");
	draw(100, 24);
	CHECK(starts(row(1), "| host kidon    runs s2sys     OUTER SPACE     "
	    "daemon up    no beam    0 foundations, 1 house ") &&
	    at(1, 30) == TV_A_MAGENTA && at(1, 42) == TV_A_MAGENTA &&
	    at(1, 43) == TV_A_TEXT);

	/*
	 * TV36: an age in the first unit whose count fits: minutes, hours,
	 * days below 100, weeks below 100, then years; "-" where there is
	 * no time (TV5)
	 */
	for (i = 0; i < sizeof (ages) / sizeof (ages[0]); i++) {
		(void) snprintf(doc, sizeof (doc), "foundations [ { name = f; "
		    "state = idle; made = %lld; } ]\n",
		    (long long)(NOW - ages[i].ago));
		fresh(doc);
		draw(80, 24);
		CHECK(strncmp(row(4) + 26, ages[i].says,
		    strlen(ages[i].says)) == 0 &&
		    row(4)[26 + strlen(ages[i].says)] == ' ');
	}

	/*
	 * TV35: without UTF-8: # for a full cell of the bar, . for a part
	 * of one or none, | and ` for the tree's lines, * for a mark
	 */
	fresh(town);
	ascii = 1;
	draw(80, 24);
	CHECK(is(row(5), "* | apache     container  3d ago  with box      "
	    "######.. 1   UPDATE 1"));
	CHECK(starts(row(9), "* ` s2sys ") &&
	    strstr(row(11), "by hand       ##...... 2   STALLED") != NULL);
	ascii = 0;
}

/*
 * The details pane (t-houses): a house's, a foundation's, the versions
 * and the one chosen, and the list above it.
 */
static void
test_pane(void)
{
	char doc[4096];
	size_t n, i;

	/*
	 * TV34: enter on a house: its pane at the bottom, the list above
	 * it, its title, its active version, the foundation version it is
	 * on, what waits, what the lake lacks, what its jail sees of
	 * others and of its own, its layers, its versions, * before the
	 * active one, the band on it; the pane's keys in the bar
	 */
	fresh(town);
	(void) tv_key(&v, TV_K_DOWN);
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_detail && v.v_vsel == 0);
	draw(80, 24);
	CHECK(starts(row(11), "  " TEE " router ") &&
	    is(row(13), "+-- apache, a container on box -------------------"
	    "-----------------------------+"));
	CHECK(is(row(14), "| active    v1-apache, made 3d ago, its jail up"
	    "                                |"));
	CHECK(starts(row(15), "| on        box's v1 ") &&
	    starts(row(16), "| queued    v2 "));
	CHECK(starts(row(17), "| beam      the lake lacks 1 of the snapshots "
	    "the run holds "));
	CHECK(starts(row(18), "| requires  nginx:www at /usr/local/www, "
	    "read-only "));
	CHECK(starts(row(19), "| own data  logs at /var/log/httpd, in nginx "));
	CHECK(starts(row(20), "| recipe    shtetl.conf, web/common/tls.conf, "
	    "apache.conf "));
	CHECK(starts(row(21), "| versions  * v1-apache, run and lake, 4 "
	    "snapshots, made 3d ago ") && at(21, 2) == TV_A_BAND);
	CHECK(row(22)[0] == '+' && row(22)[79] == '+' && is(row(23), dbar));

	/*
	 * up and down choose the version, stopping at either end, the
	 * active one chosen first; the lake's copy alone said; the system
	 * the host runs said; esc closes the pane
	 */
	(void) tv_key(&v, TV_K_ESC);
	(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_ENTER);
	CHECK(v.v_vsel == 1);
	draw(80, 24);
	CHECK(starts(row(19), "| versions    v1-nginx, lake, 3 snapshots, made "
	    "3d ago ") && at(19, 2) == TV_A_TEXT &&
	    starts(row(20), "|           * v2-nginx, run and lake, 2 "
	    "snapshots, made 9h ago ") && at(20, 2) == TV_A_BAND);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_vsel == 0 && at(19, 2) == TV_A_BAND && v.v_sel == 3);
	for (i = 0; i < 5; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_vsel == 2 && at(21, 2) == TV_A_BAND && v.v_sel == 3);
	(void) tv_key(&v, TV_K_ESC);
	draw(80, 24);
	CHECK(!v.v_detail && is(row(23), hbar) && at(7, 1) == TV_A_BAND);
	(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_ENTER);
	draw(80, 24);
	CHECK(starts(row(15), "+-- s2sys, a system on box --") &&
	    starts(row(20), "| booted    v2-s2sys, the version the host "
	    "runs ") && starts(row(19), "| beam      the lake has every "
	    "snapshot the run holds "));

	/* a foundation's: its newest version, its schedules */
	(void) tv_key(&v, TV_K_ESC);
	(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_ENTER);
	draw(80, 24);
	CHECK(is(row(19), "+-- lean, a foundation ------------------------"
	    "--------------------------------+") &&
	    starts(row(20), "| newest    v1, made 6d ago ") &&
	    starts(row(21), "| schedule  30 4 * * 0; @reboot "));

	/*
	 * the list above the pane scrolled to keep the band in sight; the
	 * pane no taller than leaves the band's row, its versions scrolled
	 * to keep the one chosen in sight
	 */
	n = (size_t)snprintf(doc, sizeof (doc), "houses [\n");
	for (i = 0; i < 18; i++)
		n += (size_t)snprintf(doc + n, sizeof (doc) - n, "{ name = "
		    "h%02zu; kind = container; state = active; },\n", i);
	n += (size_t)snprintf(doc + n, sizeof (doc) - n, "{ name = last; "
	    "kind = container; state = active; version = v19;\n"
	    "versions = [\n");
	for (i = 0; i < 20; i++)
		n += (size_t)snprintf(doc + n, sizeof (doc) - n, "{ name = "
		    "v%02zu; run = true; snapshots = 1; },\n", i);
	(void) snprintf(doc + n, sizeof (doc) - n, "]; } ]\n");
	fresh(doc);
	for (i = 0; i < 18; i++)
		(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_ENTER);
	CHECK(v.v_vsel == 19);
	draw(80, 24);
	CHECK(v.v_top == 18 &&
	    starts(row(4), "  last ") && at(4, 0) == TV_A_BAND &&
	    starts(row(5), "+-- last, a container --") &&
	    starts(row(21), "|           * v19, ") &&
	    at(21, 2) == TV_A_BAND && starts(row(7), "| versions    v05, "));
}

/*
 * The acts (t-houses, family TA): each key's question in the key bar,
 * the request a yes sends, and what the bar says of the reply.
 */
static void
test_acts(void)
{
	int i;

	/*
	 * TA1: s on the band's house: the question in the bar, nothing
	 * sent; y: the request save H, to be sent once, the bar saying
	 * it until the reply
	 */
	fresh(town);
	(void) tv_key(&v, TV_K_DOWN);
	CHECK(tv_key(&v, 's') == 0 && v.v_nreq == 2 && !v.v_go);
	draw(80, 24);
	CHECK(is(row(23), "save apache?  y/n") && at(23, 79) == TV_A_BAR);
	CHECK(tv_key(&v, 'y') == 0 && v.v_go && v.v_nreq == 2 &&
	    is(v.v_req[0], "save") && is(v.v_req[1], "apache"));
	draw(80, 24);
	CHECK(is(row(23), "shtetl save apache"));

	/*
	 * TA7: the reply: done where it exits 0 and says nothing, its
	 * first line where it says one, its error's first line where it
	 * exits 1, refused where it says none; the bar keeps it across
	 * the facts' replies until the next key
	 */
	tv_done(&v, 0, "", "");
	CHECK(!v.v_go && v.v_nreq == 0);
	facts(town);
	draw(80, 24);
	CHECK(is(row(23), "save apache: done"));
	(void) tv_key(&v, 'z');
	draw(80, 24);
	CHECK(is(row(23), hbar));
	(void) tv_key(&v, 's');
	(void) tv_key(&v, 'y');
	tv_done(&v, 0, "saved\nmore\n", "");
	draw(80, 24);
	CHECK(is(row(23), "saved"));
	(void) tv_key(&v, 's');
	(void) tv_key(&v, 'y');
	tv_done(&v, 1, "", "shtetl: apache: creating\nmore\n");
	draw(80, 24);
	CHECK(is(row(23), "shtetl: apache: creating"));
	(void) tv_key(&v, 's');
	(void) tv_key(&v, 'y');
	tv_done(&v, 1, "", "");
	draw(80, 24);
	CHECK(is(row(23), "save apache: refused"));

	/* TA2: f: freeze H, with its question */
	(void) tv_key(&v, 'f');
	draw(80, 24);
	CHECK(is(row(23), "freeze apache? no update reaches it until it is "
	    "rolled  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 2 && is(v.v_req[0], "freeze") &&
	    is(v.v_req[1], "apache"));
	tv_done(&v, 0, "", "");

	/* TA3: a: activate H through outer space */
	for (i = 0; i < 4; i++)
		(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, 'a');
	draw(80, 24);
	CHECK(is(row(23), "activate s2sys through outer space? this session "
	    "ends  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 2 && is(v.v_req[0], "activate") &&
	    is(v.v_req[1], "s2sys"));
	tv_done(&v, 0, "", "");

	/*
	 * TA4, TA8: r: restore H to the version chosen in the pane, and
	 * the house frozen; outside the pane, and in a foundation's,
	 * nothing asked; a question longer than the bar cut so that its
	 * y/n is seen
	 */
	CHECK(tv_key(&v, 'r') == 0 && v.v_ask[0] == '\0');
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, TV_K_ENTER);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, 'r');
	draw(100, 24);
	CHECK(is(row(23), "restore nginx to v1-nginx? its newer versions are "
	    "destroyed, and it is frozen  y/n"));
	draw(80, 24);
	CHECK(is(row(23), "restore nginx to v1-nginx? its newer versions are "
	    "destroyed, and it is fro  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 3 && is(v.v_req[0], "restore") &&
	    is(v.v_req[1], "nginx") && is(v.v_req[2], "v1-nginx"));
	draw(80, 24);
	CHECK(is(row(23), "shtetl restore nginx v1-nginx"));
	tv_done(&v, 0, "", "");
	(void) tv_key(&v, TV_K_ESC);
	v.v_sel = 6;
	(void) tv_key(&v, TV_K_ENTER);
	CHECK(tv_key(&v, 'r') == 0 && v.v_ask[0] == '\0');
	(void) tv_key(&v, TV_K_ESC);

	/*
	 * TA6: an act asked of a foundation: asked, and sent as typed, the
	 * daemon refusing what it refuses
	 */
	(void) tv_key(&v, 's');
	draw(80, 24);
	CHECK(is(row(23), "save lean?  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && is(v.v_req[1], "lean"));
	tv_done(&v, 1, "", "shtetl: lean: no such house\n");
	draw(80, 24);
	CHECK(is(row(23), "shtetl: lean: no such house"));

	/*
	 * TA5: any key but y at a question: the question gone, nothing to
	 * send, and the key nothing else: q does not quit, down does not
	 * move the band
	 */
	(void) tv_key(&v, 's');
	CHECK(tv_key(&v, 'q') == 0 && !v.v_go && v.v_nreq == 0 &&
	    v.v_ask[0] == '\0');
	(void) tv_key(&v, 'f');
	CHECK(tv_key(&v, TV_K_DOWN) == 0 && v.v_sel == 6 && !v.v_go);
	draw(80, 24);
	CHECK(is(row(23), hbar));

	/*
	 * TA10: the facts changing under the question: the request keeps
	 * the words asked
	 */
	(void) tv_key(&v, 'f');
	facts(site);
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && is(v.v_req[0], "freeze") && is(v.v_req[1], "lean"));
	tv_done(&v, 0, "", "");

	/*
	 * TA11: u on the band's house: its update, its roll, asked; y: the
	 * request roll H; TA12: each step the daemon tells as it begins
	 * said in the bar, until the reply
	 */
	fresh(town);
	(void) tv_key(&v, TV_K_DOWN);
	CHECK(tv_key(&v, 'u') == 0 && !v.v_go);
	draw(80, 24);
	CHECK(is(row(23), "update apache?  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 2 && is(v.v_req[0], "roll") &&
	    is(v.v_req[1], "apache"));
	tv_step(&v, "jail");
	draw(80, 24);
	CHECK(is(row(23), "shtetl roll apache: jail"));
	tv_step(&v, "replay");
	draw(80, 24);
	CHECK(is(row(23), "shtetl roll apache: replay") &&
	    at(23, 79) == TV_A_BAR && v.v_go);
	tv_done(&v, 1, "", "shtetl: apache: stalled picker: exited 1\n");
	draw(80, 24);
	CHECK(is(row(23), "shtetl: apache: stalled picker: exited 1"));

	/*
	 * TA13: u on the system the host runs: the warning first, outer
	 * space ending the session, and nobody there to answer a conflict
	 */
	for (i = 0; i < 4; i++)
		(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, 'u');
	draw(80, 24);
	CHECK(is(row(23), "update s2sys through outer space? this session "
	    "ends; a conflict stalls it  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && is(v.v_req[0], "roll") && is(v.v_req[1], "s2sys"));
	tv_done(&v, 0, "", "");

	/*
	 * TA14: u on a foundation, whose roll is another act: nothing
	 * asked; in a house's pane, asked as outside it
	 */
	v.v_sel = 0;
	CHECK(tv_key(&v, 'u') == 0 && v.v_ask[0] == '\0' && v.v_nreq == 0);
	(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, TV_K_ENTER);
	(void) tv_key(&v, 'u');
	draw(80, 24);
	CHECK(is(row(23), "update apache?  y/n"));
	(void) tv_key(&v, 'n');
	(void) tv_key(&v, TV_K_ESC);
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
	CHECK(is(row(3), "  NAME         KIND       MADE    SCHEDULE      BEAM"
	    "        STATE") && is(row(4), ""));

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
	 * element that is no object a row of blanks, a number or a flag
	 * of another type 0
	 */
	facts("houses [ { name = a; versions = 7; sees = x; made = x;\n"
	    "jail = 1; }, 7 ]\nfoundations { name = x; }\nbeam = 1;\n");
	CHECK(v.v_f.t_nfound == 0 && v.v_f.t_nhouse == 2 &&
	    is(v.v_f.t_house[0].h_kind, "") &&
	    v.v_f.t_house[0].h_nver == 0 && v.v_f.t_house[0].h_nsees == 0 &&
	    v.v_f.t_house[0].h_made == 0 && v.v_f.t_house[0].h_jail == 0 &&
	    is(v.v_f.t_house[1].h_name, "") &&
	    v.v_f.t_house[1].h_nqueued == 0 && is(v.v_f.t_beam, ""));

	/*
	 * TV5: page 1 at the floor: the ruled header with its tabs and
	 * the machine's line, the column heads, a row for each
	 * foundation and then each house, each with its state's badge,
	 * UPDATE n after it where versions wait, a stall on the line
	 * below its row, and the key bar on the last row; a house on no
	 * foundation listed is made by hand
	 */
	facts(site);
	draw(80, 24);
	CHECK(is(row(0), "+-- shtetl ------------------------------ "
	    "[1 houses]  2 recipes  3 resources --+"));
	CHECK(is(row(1), "| host kidon    daemon up    beam converging    "
	    "4 foundations, 9 houses        |"));
	CHECK(is(row(2), "+------------------------------------------------"
	    "------------------------------+"));
	CHECK(is(row(3), "  NAME         KIND       MADE    SCHEDULE      BEAM"
	    "        STATE"));
	CHECK(is(row(4), "  box          foundation -       by hand"
	    "                    CURRENT"));
	CHECK(is(row(5), "  lean         foundation -       by hand"
	    "                    BUILDING build"));
	CHECK(is(row(6), "  edge         foundation -       by hand"
	    "                    WAITING"));
	CHECK(is(row(7), "  old          foundation -       by hand"
	    "                    STALLED"));
	CHECK(is(row(8), "                  stalled: build: exited 2"));
	CHECK(is(row(9), "  apache       container  -       by hand       -"
	    "            UPDATE 1"));
	CHECK(is(row(10), "  db           container  -       frozen        -"
	    "            FROZEN   UPDATE 2"));
	CHECK(is(row(11), "  nginx        container  -       by hand       -"
	    "            CURRENT"));
	CHECK(is(row(12), "  php          container  -       by hand       -"
	    "            HELD nginx"));
	CHECK(is(row(13), "  router       system     -       by hand       -"
	    "            STALLED"));
	CHECK(is(row(14), "                  stalled: commands: net: "
	    "exited 1"));
	CHECK(is(row(15), "  s2sys        system     -       by hand       -"
	    "            ROLLING replay"));
	CHECK(is(row(16), "  web          container  -       by hand       -"
	    "            SAVING"));
	CHECK(is(row(17), "  new          container  -       by hand       -"
	    "            ROLLING"));
	CHECK(is(row(18), "  zed          container  -       by hand       -"
	    "            FAILED"));
	for (i = 19; i < 23; i++)
		CHECK(is(row(i), ""));
	CHECK(is(row(23), hbar));

	/*
	 * TV6: each badge black on its color, the word's every cell and
	 * the blank either side, and the gap after it not: CURRENT green,
	 * BUILDING and ROLLING cyan, WAITING and HELD slate, STALLED and
	 * FAILED red, FROZEN white, UPDATE blue, SAVING yellow; the key
	 * bar reversed across the whole row
	 */
	CHECK(at(4, 60) == TV_A_GREEN && at(4, 68) == TV_A_GREEN &&
	    at(4, 69) != TV_A_GREEN);
	CHECK(at(5, 61) == TV_A_CYAN && at(6, 61) == TV_A_SLATE &&
	    at(7, 61) == TV_A_RED && at(9, 61) == TV_A_BLUE);
	CHECK(at(10, 61) == TV_A_WHITE && at(10, 68) == TV_A_TEXT &&
	    at(10, 69) == TV_A_BLUE && at(12, 61) == TV_A_SLATE &&
	    at(13, 61) == TV_A_RED && at(15, 61) == TV_A_CYAN &&
	    at(16, 61) == TV_A_YELLOW && at(17, 61) == TV_A_CYAN &&
	    at(18, 61) == TV_A_RED);
	CHECK(at(23, 0) == TV_A_BAR && at(23, 79) == TV_A_BAR);

	/*
	 * TV7: the band on the first row: the row on bright black, its
	 * badge its own color; down and up move it, and stop at either
	 * end
	 */
	CHECK(at(4, 0) == TV_A_BAND && at(4, 79) == TV_A_BAND &&
	    at(4, 61) == TV_A_GREEN && at(5, 0) == TV_A_TEXT);
	CHECK(tv_key(&v, TV_K_UP) == 0 && v.v_sel == 0);
	CHECK(tv_key(&v, TV_K_DOWN) == 0 && v.v_sel == 1);
	draw(80, 24);
	CHECK(at(4, 0) == TV_A_TEXT && at(5, 0) == TV_A_BAND);
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_sel == 12 && at(18, 0) == TV_A_BAND);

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
	CHECK(starts(row(4), "  box ") &&
	    starts(row(22), "  h17 "));
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_sel == 20 && starts(row(4), "  h01 ") &&
	    starts(row(22), "  h19 ") && at(22, 0) == TV_A_BAND);
	for (i = 0; i < 19; i++)
		(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_sel == 1 && starts(row(4), "  h00 ") &&
	    at(4, 0) == TV_A_BAND);
	(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(starts(row(4), "  box ") && at(4, 0) == TV_A_BAND);

	/*
	 * TV9: facts that shrink under the band, scrolled to the end of a
	 * longer list: the band on the last row there is, and the rows
	 * shown from the first, the window having room for them all
	 */
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_top == 2);
	facts(site);
	draw(80, 24);
	CHECK(v.v_sel == 12 && at(18, 0) == TV_A_BAND && v.v_top == 0 &&
	    starts(row(4), "  box "));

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
	CHECK(at(18, 0) == TV_A_BAND && is(row(23), hbar));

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
	CHECK(is(row(23), hbar));

	/*
	 * TV13: no reply, the daemon down: said in the header, why in the
	 * key bar, the last facts kept
	 */
	facts(site);
	tv_reply(&v, "", "shtetl: /var/run/shtetl.sock: Connection refused\n");
	draw(80, 24);
	CHECK(!v.v_up && strstr(row(1), "    daemon down    ") != NULL &&
	    starts(row(4), "  box ") &&
	    is(row(23), "shtetl: /var/run/shtetl.sock: Connection refused"));

	/*
	 * TV14: a reply that cannot be read: why in the key bar, the
	 * daemon up, the last facts kept
	 */
	tv_reply(&v, "{ x", "");
	draw(80, 24);
	CHECK(v.v_up && starts(row(23), "facts: ") &&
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
	    strlen(row(2)) == 100 && is(row(29), hbar) &&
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
	CHECK(starts(row(4), "  a?[2Jb       system ") &&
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

	test_page();
	test_pane();
	test_acts();
	tv_facts_free(&v.v_f);
	tv_grid_free(&g);
	free(text);
	return (0);
}
