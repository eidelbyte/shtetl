/*
 * check_tui: shtetl-tui's pages, through their grids (sprint 2, families
 * TV and TA in tests/MATRIX.md): the facts read, the daemon's reply
 * taken, each page drawn at the floor's size and wider, and as a graph,
 * the keys answered, and the acts asked and their replies said. The
 * terminal itself, and the requests sent, are the box's (TV19 to TV25,
 * TV37, TV49, TA9, TA22).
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
#define	LINE	"\xe2\x94\x80"
#define	BAR	"\xe2\x94\x82"
#define	ARROW	"\xe2\x86\x92"
#define	OWNS	LINE LINE " owns " LINE LINE ARROW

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

/*
 * Page 2's facts: foundations and houses, two repositories, one not
 * cloned, and recipes of each kind, at the top and in web, as the
 * facts list them: a recipe in two places, a foundation's recipe named
 * as a container is, a container's named as a system is.
 */
static const char shelf[] =
	"foundations [\n"
	"  { name = box; state = idle; version = v2; },\n"
	"  { name = lean; state = rolling; version = v1; step = build; },\n"
	"]\n"
	"houses [\n"
	"  { name = apache; kind = container; state = active;\n"
	"    version = v1-apache; queued = [ v2 ]; },\n"
	"  { name = db; kind = container; state = stalled; version = v1-db;\n"
	"    stall = frozen; frozen = true; },\n"
	"  { name = s2sys; kind = system; state = active; version = v2-s2sys;\n"
	"    booted = v2-s2sys; },\n"
	"  { name = edge; kind = container; state = active;\n"
	"    version = v1-edge; },\n"
	"]\n"
	"repositories [\n"
	"  { name = web; remote = \"github.com/example/shtetl-web\";\n"
	"    cloned = true; },\n"
	"  { name = kiosk-of-the-east;\n"
	"    remote = \"https://git.example.org/a-remote-longer-than-its-"
	"column.git\"; },\n"
	"]\n"
	"recipes [\n"
	"  { name = box; kind = foundation; recipe = foundations/box; },\n"
	"  { name = edge; kind = foundation; recipe = foundations/edge; },\n"
	"  { name = lean; kind = foundation; recipe = foundations/lean;\n"
	"    in = web; },\n"
	"  { name = db; kind = container; recipe = containers/db; },\n"
	"  { name = apache; kind = container; recipe = containers/apache;\n"
	"    in = web; },\n"
	"  { name = db; kind = container; recipe = containers/db;\n"
	"    in = web; },\n"
	"  { name = redis; kind = container; recipe = containers/redis;\n"
	"    in = web; },\n"
	"  { name = s2sys; kind = container; recipe = containers/s2sys;\n"
	"    in = web; },\n"
	"  { name = s2sys; kind = system; recipe = systems/s2sys; },\n"
	"]\n";

/*
 * The facts of page 3: the spaces on three pools, a mirror under half
 * full, two disks above 80 percent, one unavailable that says no size;
 * a dozen datasets, one of a space not listed; three houses, each
 * seeing nginx's www, nginx apache's own data read-only.
 */
static const char estate[] =
	"spaces { lake = tank/shtetl/lake; config = zroot/shtetl/config;\n"
	"  build = cold/build; run = zroot/shtetl/run; }\n"
	"pools [\n"
	"  { name = zroot; health = ONLINE; size = 128849018880;\n"
	"    allocated = 59055800320; spaces = [ config, run ];\n"
	"    vdevs = [ { type = mirror; disks = [ /dev/ada0p3, /dev/ada1p3 ]; }"
	" ]; },\n"
	"  { name = tank; health = DEGRADED; size = 107374182400;\n"
	"    allocated = 90194313216; spaces = [ lake ];\n"
	"    vdevs = [ { type = disk; disks = [ /dev/da0 ]; },\n"
	"      { type = disk; disks = [ /dev/da1 ]; } ]; },\n"
	"  { name = cold; health = UNAVAIL; spaces = [ build ]; },\n"
	"]\n"
	"houses [\n"
	"  { name = nginx; kind = container; state = active; sees = [\n"
	"    { dataset = zroot/shtetl/run/data/nginx/www; house = nginx; },\n"
	"    { dataset = zroot/shtetl/run/data/apache/apache; house = apache;"
	"\n      ro = true; } ]; },\n"
	"  { name = apache; kind = container; state = active; sees = [\n"
	"    { dataset = zroot/shtetl/run/data/nginx/www; house = nginx;\n"
	"      ro = true; },\n"
	"    { dataset = zroot/shtetl/run/data/apache/apache; house = apache;"
	" } ]; },\n"
	"  { name = php; kind = container; state = active; sees = [\n"
	"    { dataset = zroot/shtetl/run/data/nginx/www; house = nginx; } ];"
	" },\n"
	"]\n"
	"datasets [\n"
	"  { name = tank/shtetl/lake; space = lake; used = 2607239168;\n"
	"    available = 17179869184; referenced = 106496; },\n"
	"  { name = tank/shtetl/lake/containers; space = lake; used = 98304;\n"
	"    available = 17179869184; referenced = 98304; },\n"
	"  { name = zroot/shtetl/config; space = config; used = 139264;\n"
	"    available = 69793218560; referenced = 139264; },\n"
	"  { name = zroot/shtetl/run; space = run; used = 5153960755;\n"
	"    available = 69793218560; referenced = 98304; },\n"
	"  { name = zroot/shtetl/run/containers; space = run;\n"
	"    used = 1288490188; available = 69793218560;\n"
	"    referenced = 98304; },\n"
	"  { name = \"zroot/shtetl/run/containers/15.1-releng-2026-12-25T06_"
	"16_23Z-nginx\";\n    space = run; house = nginx; used = 1288490188;\n"
	"    available = 69793218560; referenced = 922746880; },\n"
	"  { name = zroot/shtetl/run/data; space = run; used = 3768254464;\n"
	"    available = 69793218560; referenced = 98304; },\n"
	"  { name = zroot/shtetl/run/data/nginx; space = run; house = nginx;\n"
	"    used = 3328599654; available = 69793218560;\n"
	"    referenced = 98304; },\n"
	"  { name = zroot/shtetl/run/data/nginx/www; space = run;\n"
	"    house = nginx; used = 3328599654; available = 69793218560;\n"
	"    referenced = 3328599654; },\n"
	"  { name = zroot/shtetl/run/data/apache; space = run;\n"
	"    house = apache; used = 440401920; available = 69793218560;\n"
	"    referenced = 98304; },\n"
	"  { name = zroot/shtetl/run/data/apache/apache; space = run;\n"
	"    house = apache; used = 440401920; available = 69793218560;\n"
	"    referenced = 440401920; },\n"
	"  { name = elsewhere/x; space = gone; used = 512;\n"
	"    available = 1024; referenced = 512; },\n"
	"]\n";

/*
 * The facts of the graphs (t-graph): two foundations, houses on each
 * and one on none, each seeing what another owns or its own, one what
 * a house not listed owns; recipes whose layers begin alike, one whose
 * file another imports, one refused; four spaces, one on no pool
 * listed, and the datasets the houses see, one that none sees.
 */
static const char web[] =
	"spaces { run = zroot/run; build = zroot/build; lake = tank/lake;\n"
	"  cold = cold/x; }\n"
	"pools [\n"
	"  { name = zroot; health = ONLINE; spaces = [ run, build ]; },\n"
	"  { name = tank; health = ONLINE; spaces = [ lake ]; },\n"
	"]\n"
	"foundations [\n"
	"  { name = box; state = idle; version = v2; },\n"
	"  { name = lean; state = idle; version = v1; },\n"
	"]\n"
	"houses [\n"
	"  { name = nginx; kind = container; state = active;\n"
	"    foundation = box; jail = true; sees = [\n"
	"    { dataset = zroot/run/data/nginx/www; house = nginx; data = www;\n"
	"      at = /usr/local/www; } ]; },\n"
	"  { name = apache; kind = container; state = active;\n"
	"    foundation = box; jail = true; sees = [\n"
	"    { dataset = zroot/run/data/nginx/www; house = nginx; data = www;\n"
	"      at = /usr/local/www; ro = true; },\n"
	"    { dataset = zroot/run/data/db/pgdata; house = db; data = pgdata;\n"
	"      at = /var/db/pg; ro = true; },\n"
	"    { dataset = zroot/run/data/apache/apache; house = apache;\n"
	"      data = apache; at = /usr/local/www/apache; in = nginx; } ]; },\n"
	"  { name = php; kind = container; state = active; foundation = box;\n"
	"    sees = [ { dataset = zroot/run/data/nginx/www; house = nginx;\n"
	"      data = www; at = /srv; },\n"
	"    { dataset = \"zroot/run/data/nginx/www/a-dataset-longer-than-"
	"its-column\";\n      house = nginx;\n"
	"      data = \"www/a-dataset-longer-than-its-column\";\n"
	"      at = /srv/long; ro = true; } ]; },\n"
	"  { name = db; kind = container; state = active; foundation = lean;\n"
	"    jail = true; sees = [ { dataset = zroot/run/data/db/pgdata;\n"
	"    house = db; data = pgdata; at = /var/db/pg; } ]; },\n"
	"  { name = s2sys; kind = system; state = active; foundation = lean;\n"
	"    booted = v1-s2sys; },\n"
	"  { name = stray-of-the-east; kind = container; state = active;\n"
	"    sees = [\n"
	"    { dataset = zroot/run/data/gone/x; house = gone; data = x;\n"
	"      at = /x; ro = true; } ]; },\n"
	"]\n"
	"recipes [\n"
	"  { name = box; kind = foundation; recipe = foundations/box;\n"
	"    layers = [ shtetl.conf, foundations/box.conf ]; },\n"
	"  { name = lean; kind = foundation; recipe = foundations/lean;\n"
	"    in = web; layers = [ shtetl.conf, web/common/base.conf,\n"
	"    web/foundations/lean.conf ]; },\n"
	"  { name = apache; kind = container; recipe = containers/apache;\n"
	"    in = web; layers = [ shtetl.conf, \"container in shtetl.conf\",\n"
	"    web/common/tls.conf, web/containers/apache.conf ]; },\n"
	"  { name = nginx; kind = container; recipe = containers/nginx;\n"
	"    in = web; layers = [ shtetl.conf, \"container in shtetl.conf\",\n"
	"    web/common/tls.conf, web/containers/nginx.conf ]; },\n"
	"  { name = php; kind = container; recipe = containers/php; in = web;\n"
	"    layers = [ shtetl.conf, \"container in shtetl.conf\",\n"
	"    web/common/tls.conf, web/containers/php.conf ]; },\n"
	"  { name = redis; kind = container; recipe = containers/redis;\n"
	"    in = web; layers = [ shtetl.conf, \"container in shtetl.conf\",\n"
	"    web/common/tls.conf, web/containers/redis.conf ]; },\n"
	"  { name = app; kind = container; recipe = containers/app;\n"
	"    layers = [ shtetl.conf, \"container in shtetl.conf\",\n"
	"    containers/base.conf, containers/app.conf ]; },\n"
	"  { name = base; kind = container; recipe = containers/base;\n"
	"    layers = [ shtetl.conf, \"container in shtetl.conf\",\n"
	"    containers/base.conf ]; },\n"
	"  { name = broken; kind = container; recipe = containers/broken; },\n"
	"  { name = s2sys; kind = system; recipe = systems/s2sys;\n"
	"    layers = [ shtetl.conf, systems/s2sys.conf ]; },\n"
	"]\n"
	"datasets [\n"
	"  { name = zroot/run; space = run; },\n"
	"  { name = zroot/run/data/nginx/www; space = run; house = nginx; },\n"
	"  { name = \"zroot/run/data/nginx/www/a-dataset-longer-than-its-"
	"column\";\n    space = run; house = nginx; },\n"
	"  { name = zroot/run/data/apache/apache; space = run;\n"
	"    house = apache; },\n"
	"  { name = zroot/run/data/db/pgdata; space = run; house = db; },\n"
	"  { name = zroot/run/data/plain; space = run; },\n"
	"  { name = zroot/build; space = build; },\n"
	"  { name = tank/lake; space = lake; },\n"
	"]\n";

static const char pbar[] = " up/dn  g graph  1-3 pages  q quit";
static const char gbar[] = " up/dn  g list  1-3 pages  q quit";
static const char hbar[] =
	" u update  s save  f freeze  a activate  enter details  g graph"
	"  q quit";
static const char dbar[] =
	" up/dn  u update  s save  f freeze  r restore  a activate  esc back"
	"  q quit";
static const char rbar[] =
	" enter show  c create  a add repository  b builder  g graph"
	"  1-3 pages  q quit";
static const char tbar[] = " up/dn  esc back  1-3 pages  q quit";
static const char abar[] = " enter add  tab next field  esc cancel";
static const char cbar[] = " up/dn  enter create  esc cancel";
static const char rhead[] = "  REPOSITORY   CLONED  RECIPES  REMOTE";
static const char chead[] =
	"  RECIPE                                FROM                STATE";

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
	free(v.v_text);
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

	/*
	 * RS18: the saves below the versions, the band moving over both and
	 * no further; r on a save asks, whole at 80 columns, then sends it;
	 * on the version above them, as ever
	 */
	fresh("houses [ { name = web; kind = container; state = active;\n"
	    "version = v1; versions = [ { name = v1; run = true;\n"
	    "snapshots = 3; } ]; saves = [ s1, s2 ]; } ]\n");
	(void) tv_key(&v, TV_K_ENTER);
	for (i = 0; i < 3; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_vsel == 2 && starts(row(19), "| versions  * v1, run, ") &&
	    starts(row(20), "| saves       s1 ") &&
	    starts(row(21), "|             s2 ") && at(21, 2) == TV_A_BAND);
	(void) tv_key(&v, 'r');
	draw(80, 24);
	CHECK(is(row(23), "take web back to this save? what came after it is "
	    "destroyed  y/n"));
	(void) tv_key(&v, 'n');
	CHECK(!v.v_go);
	(void) tv_key(&v, 'r');
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 3 && is(v.v_req[0], "restore") &&
	    is(v.v_req[1], "web") && is(v.v_req[2], "s2"));
	tv_done(&v, 0, "", "");
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, 'r');
	draw(80, 24);
	CHECK(starts(row(23), "restore web? its newer versions "));
	(void) tv_key(&v, 'n');
}

/*
 * The acts (t-houses, family TA): each key's question in the key bar,
 * the request a yes sends, and what the bar says of the reply.
 */
static void
test_acts(void)
{
	char idle[sizeof (town)], *p;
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

	/* TA23: a on the system the host runs: nothing restarts */
	for (i = 0; i < 4; i++)
		(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, 'a');
	draw(80, 24);
	CHECK(is(row(23), "boot s2sys from now on? nothing restarts  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 2 && is(v.v_req[0], "activate") &&
	    is(v.v_req[1], "s2sys"));
	tv_done(&v, 0, "", "");

	/* TA3: a on one it does not: activate H through outer space */
	(void) snprintf(idle, sizeof (idle), "%s", town);
	CHECK((p = strstr(idle, "booted")) != NULL);
	*p = '_';
	facts(idle);
	(void) tv_key(&v, 'a');
	draw(80, 24);
	CHECK(is(row(23), "activate s2sys through outer space? this session "
	    "ends  y/n"));
	(void) tv_key(&v, 'y');
	CHECK(v.v_go && v.v_nreq == 2 && is(v.v_req[0], "activate") &&
	    is(v.v_req[1], "s2sys"));
	tv_done(&v, 0, "", "");
	facts(town);

	/*
	 * TA4: r: restore H to the version chosen in the pane, and the
	 * house frozen, the question naming H alone, its warning whole at
	 * 80 columns, and the request the version; outside the pane, and
	 * in a foundation's, nothing asked
	 */
	CHECK(tv_key(&v, 'r') == 0 && v.v_ask[0] == '\0');
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, TV_K_ENTER);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, 'r');
	draw(80, 24);
	CHECK(is(row(23), "restore nginx? its newer versions are destroyed, "
	    "and it is frozen  y/n"));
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
	/* HO8: a stall's why zfs_rebase's last line, cut at the edge */
	tv_done(&v, 1, "", "shtetl: apache: stalled picker: zfs_rebase: 1 name "
	    "unanswered in the resolution /var/db/zfs_rebase/zrun/containers/"
	    "15.1-releng-U-apache/resolution\n");
	draw(80, 24);
	CHECK(is(row(23), "shtetl: apache: stalled picker: zfs_rebase: 1 name "
	    "unanswered in the resolution"));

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

	/*
	 * TA8: a question longer than the bar, its house's name long: cut
	 * so that its y/n is seen
	 */
	fresh("houses [ { name = a-house-whose-name-is-so-long-that-every-"
	    "question-about-it-is-cut-at-the-key-bar; kind = container;\n"
	    "  state = active; version = v1; }, ]\n");
	(void) tv_key(&v, 's');
	draw(80, 24);
	CHECK(is(row(23), "save a-house-whose-name-is-so-long-that-every-"
	    "question-about-it-is-cut-at-  y/n"));
	(void) tv_key(&v, 'n');
}

/* Each character of S pressed, as a paste types it. */
static void
typed(const char *s)
{
	for (; *s != '\0'; s++)
		CHECK(tv_key(&v, (unsigned char)*s) == 0);
}

/*
 * N things named PFX00 on, as the facts list them under KEY, each with
 * the fields MORE, into B, of LEN: page 2's lists longer than the
 * window.
 */
static void
many(char *b, size_t len, const char *key, const char *pfx,
    const char *more, int n)
{
	size_t k;
	int i;

	k = (size_t)snprintf(b, len, "%s [\n", key);
	for (i = 0; i < n; i++)
		k += (size_t)snprintf(b + k, len - k,
		    "{ name = %s%02d; %s },\n", pfx, i, more);
	(void) snprintf(b + k, len - k, "]\n");
}

/*
 * Page 2 (t-recipes): the repositories and the recipes, each recipe's
 * state; the band; lists longer than the window; none; the text show
 * sends; the boxes.
 */
static void
test_recipes(void)
{
	char doc[8192], more[4096];
	int i;

	/*
	 * TV38: the repositories and the recipes read; a daemon of another
	 * version: none where a list is missing, blanks for an element
	 * that is no object
	 */
	fresh(shelf);
	CHECK(v.v_f.t_nrepo == 2 && is(v.v_f.t_repo[0].rp_name, "web") &&
	    v.v_f.t_repo[0].rp_cloned && !v.v_f.t_repo[1].rp_cloned &&
	    v.v_f.t_nrecipe == 9 &&
	    is(v.v_f.t_recipe[2].rc_recipe, "foundations/lean") &&
	    is(v.v_f.t_recipe[2].rc_in, "web") &&
	    is(v.v_f.t_recipe[3].rc_in, "") &&
	    is(v.v_f.t_recipe[8].rc_kind, "system"));
	facts("repositories [ 7 ]\nrecipes = 1;\n");
	CHECK(v.v_f.t_nrepo == 1 && is(v.v_f.t_repo[0].rp_name, "") &&
	    is(v.v_f.t_repo[0].rp_remote, "") && v.v_f.t_nrecipe == 0);
	facts("houses [ ]\n");
	CHECK(v.v_f.t_nrepo == 0 && v.v_f.t_nrecipe == 0);

	/*
	 * TV39: page 2 at the floor: each repository, its name cut at 12,
	 * cloned or not, its recipes counted, its remote cut at the edge;
	 * a blank line; each recipe as the facts list it, by the name
	 * shtetl show takes, top or its repository, and the badges of
	 * what is made from it, page 1's, AVAILABLE in slate where
	 * nothing is; page 2's key bar. TV40: what is made from a recipe
	 * is the foundation or the house of its kind and its name: a
	 * foundation's recipe named as a container is, and a container's
	 * named as a system is, AVAILABLE; a recipe in two places, both
	 * with its house's badges
	 */
	fresh(shelf);
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(is(row(0), "+-- shtetl ------------------------------ "
	    " 1 houses [2 recipes]  3 resources --+"));
	CHECK(is(row(3), rhead));
	CHECK(is(row(4), "  web          yes     5        "
	    "github.com/example/shtetl-web"));
	CHECK(is(row(5), "  kiosk-of-the no      0        "
	    "https://git.example.org/a-remote-longer-than-its"));
	CHECK(is(row(6), "") && is(row(7), chead));
	CHECK(is(row(8), "  foundations/box                       top"
	    "                  CURRENT"));
	CHECK(is(row(9), "  foundations/edge                      top"
	    "                  AVAILABLE"));
	CHECK(is(row(10), "  foundations/lean                      web"
	    "                  BUILDING build"));
	CHECK(is(row(11), "  containers/db                         top"
	    "                  FROZEN"));
	CHECK(is(row(12), "  containers/apache                     web"
	    "                  UPDATE 1"));
	CHECK(is(row(13), "  containers/db                         web"
	    "                  FROZEN"));
	CHECK(is(row(14), "  containers/redis                      web"
	    "                  AVAILABLE"));
	CHECK(is(row(15), "  containers/s2sys                      web"
	    "                  AVAILABLE"));
	CHECK(is(row(16), "  systems/s2sys                         top"
	    "                  BOOTED"));
	CHECK(is(row(17), "") && is(row(23), rbar));
	CHECK(at(8, 61) == TV_A_GREEN && at(9, 61) == TV_A_SLATE &&
	    at(9, 70) == TV_A_SLATE && at(9, 71) != TV_A_SLATE &&
	    at(10, 61) == TV_A_CYAN && at(11, 61) == TV_A_WHITE &&
	    at(12, 61) == TV_A_BLUE && at(13, 61) == TV_A_WHITE &&
	    at(14, 61) == TV_A_SLATE && at(15, 61) == TV_A_SLATE &&
	    at(16, 61) == TV_A_MAGENTA);

	/* TV40: a container's recipe named as a foundation is: AVAILABLE */
	facts("foundations [ { name = box; state = idle; } ]\n"
	    "recipes [ { name = box; kind = container; "
	    "recipe = containers/box; } ]\n");
	draw(80, 24);
	CHECK(is(row(6), "  containers/box                        top"
	    "                  AVAILABLE"));
	facts(shelf);

	/* TV45: wider, the remote drawn further, to its end */
	draw(100, 24);
	CHECK(is(row(5), "  kiosk-of-the no      0        "
	    "https://git.example.org/a-remote-longer-than-its-column.git"));

	/*
	 * TV41: the band on the first recipe at the start, the row on
	 * bright black, its badge its own color; down and up move it and
	 * stop at either end; page 1's band and page 2's each kept across
	 * the pages
	 */
	draw(80, 24);
	CHECK(at(8, 0) == TV_A_BAND && at(8, 79) == TV_A_BAND &&
	    at(8, 61) == TV_A_GREEN && at(4, 0) == TV_A_TEXT &&
	    at(9, 0) == TV_A_TEXT);
	CHECK(tv_key(&v, TV_K_UP) == 0 && v.v_rsel == 0);
	for (i = 0; i < 12; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_rsel == 8 && at(16, 0) == TV_A_BAND &&
	    at(16, 61) == TV_A_MAGENTA && at(15, 0) == TV_A_TEXT);
	(void) tv_key(&v, TV_K_UP);
	(void) tv_key(&v, '1');
	(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_sel == 1 && v.v_rsel == 7 && is(row(23), hbar));
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(at(15, 0) == TV_A_BAND && v.v_sel == 1);

	/*
	 * TV42: more recipes than the window holds, 25 for 17: the band
	 * moved past the last shown scrolls them, the heads kept, the
	 * band's row in sight both ways; then facts that shrink under the
	 * band: on the last there is, the recipes shown from the first
	 */
	many(doc, sizeof (doc), "recipes", "c",
	    "kind = container; recipe = containers/x;", 25);
	fresh(doc);
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(is(row(3), rhead) && is(row(4), "") && is(row(5), chead) &&
	    at(6, 0) == TV_A_BAND && is(row(23), rbar));
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_rsel == 20 && v.v_rtop == 4 && is(row(5), chead) &&
	    at(22, 0) == TV_A_BAND && is(row(23), rbar));
	for (i = 0; i < 19; i++)
		(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_rsel == 1 && v.v_rtop == 1 && at(6, 0) == TV_A_BAND);
	(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_rtop == 0 && at(6, 0) == TV_A_BAND);
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	facts(shelf);
	draw(80, 24);
	CHECK(v.v_rsel == 8 && v.v_rtop == 0 && at(16, 0) == TV_A_BAND &&
	    starts(row(8), "  foundations/box "));

	/*
	 * TV43: more repositories than the window holds, 20: cut so that
	 * the recipes' heads are seen, no recipe and nothing over the key
	 * bar; the band's keys nothing to fear
	 */
	many(doc, sizeof (doc), "repositories", "r", "remote = x;", 20);
	many(more, sizeof (more), "recipes", "c",
	    "kind = container; recipe = containers/x;", 3);
	(void) snprintf(doc + strlen(doc), sizeof (doc) - strlen(doc), "%s",
	    more);
	fresh(doc);
	(void) tv_key(&v, '2');
	(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(starts(row(4), "  r00 ") && starts(row(20), "  r16 ") &&
	    is(row(21), "") && is(row(22), chead) && is(row(23), rbar));

	/*
	 * TV44: no lists, as where the daemon is down or shtetl.conf is
	 * refused: the heads alone, why in the bar (TV12); enter and c
	 * nothing
	 */
	fresh(site);
	tv_reply(&v, site, "shtetl: recipes: shtetl.conf: x: invalid key\n");
	(void) tv_key(&v, '2');
	tv_reply(&v, site, "shtetl: recipes: shtetl.conf: x: invalid key\n");
	draw(80, 24);
	CHECK(is(row(3), rhead) && is(row(4), "") && is(row(5), chead) &&
	    is(row(6), "") &&
	    is(row(23), "shtetl: recipes: shtetl.conf: x: invalid key"));
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && !v.v_go && v.v_nreq == 0);
	CHECK(tv_key(&v, 'c') == 0 && v.v_box == TV_B_NONE);
}

/*
 * Page 2's acts (t-recipes): show's text, the add box and the create
 * box, each the request the shtetl command sends.
 */
static void
test_shelf(void)
{
	static const char shown[] =
	    "# containers/apache.conf: a container's recipe, its layers "
	    "merged\n"
	    "# layers, nearest last: shtetl.conf, web/containers/apache.conf"
	    "\n"
	    "commands {\n"
	    "    up = <<EOD\n"
	    "\techo\ta\n"
	    "EOD;\n"
	    "}\n";
	static const int keys[] = { 'x', 'q', '1', TV_K_ESC, TV_K_ENTER };
	char doc[8192], text[4096], *t;
	size_t k;
	int i;

	/*
	 * TA16: enter on a recipe: no question, the request show RECIPE
	 * to be sent at once, the bar saying it; TV46: its text, from row
	 * 3 to the key bar, a line to a row, its tabs to the next eighth
	 * column; esc: the list back, the band where it was
	 */
	fresh(shelf);
	(void) tv_key(&v, '2');
	for (i = 0; i < 4; i++)
		(void) tv_key(&v, TV_K_DOWN);
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_ask[0] == '\0' && v.v_go &&
	    v.v_nreq == 2 && is(v.v_req[0], "show") &&
	    is(v.v_req[1], "containers/apache"));
	draw(80, 24);
	CHECK(is(row(23), "shtetl show containers/apache") &&
	    is(row(12), "  containers/apache                     web"
	    "                  UPDATE 1"));
	tv_done(&v, 0, shown, "");
	CHECK(!v.v_go && v.v_nreq == 0 && v.v_text != NULL);
	draw(80, 24);
	CHECK(is(row(3), "  # containers/apache.conf: a container's recipe, "
	    "its layers merged"));
	CHECK(is(row(4), "  # layers, nearest last: shtetl.conf, "
	    "web/containers/apache.conf"));
	CHECK(is(row(5), "  commands {") && is(row(6), "      up = <<EOD") &&
	    is(row(7), "          echo    a") && is(row(8), "  EOD;") &&
	    is(row(9), "  }") && is(row(10), "") && is(row(23), tbar));
	CHECK(tv_key(&v, TV_K_ESC) == 0 && v.v_text == NULL);
	draw(80, 24);
	CHECK(is(row(7), chead) && at(12, 0) == TV_A_BAND &&
	    is(row(23), rbar));

	/*
	 * TV46: a text longer than the window, a line wider: cut at the
	 * edge; down scrolls it a line at a time and stops with the last
	 * line on the last row, up stops at the first; the pages while it
	 * is shown: page 1, and page 2 with the text still on it; q ends
	 * the TUI
	 */
	k = (size_t)snprintf(text, sizeof (text), "%0100d\n", 0);
	for (i = 0; i < 30; i++)
		k += (size_t)snprintf(text + k, sizeof (text) - k, "l%02d\n",
		    i);
	(void) tv_key(&v, TV_K_ENTER);
	tv_done(&v, 0, text, "");
	draw(80, 24);
	CHECK(strlen(row(3)) == 80 && is(row(4), "  l00") &&
	    is(row(22), "  l18"));
	for (i = 0; i < 30; i++) {
		(void) tv_key(&v, TV_K_DOWN);
		draw(80, 24);
	}
	CHECK(v.v_ttop == 11 && is(row(3), "  l10") && is(row(22), "  l29"));
	for (i = 0; i < 30; i++)
		(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_ttop == 0 && strlen(row(3)) == 80);
	(void) tv_key(&v, '1');
	draw(80, 24);
	CHECK(is(row(23), hbar));
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(is(row(4), "  l00") && is(row(23), tbar));
	CHECK(tv_key(&v, 'q') == 1);
	(void) tv_key(&v, TV_K_ESC);

	/*
	 * TA16: show refused: the refusal's first line in the bar, no text
	 * shown
	 */
	(void) tv_key(&v, TV_K_ENTER);
	tv_done(&v, 1, "", "shtetl: containers/apache: x: invalid key\nmore\n");
	draw(80, 24);
	CHECK(v.v_text == NULL && is(row(7), chead) &&
	    is(row(23), "shtetl: containers/apache: x: invalid key"));

	/*
	 * TA17, TV47: a: the add box, the remote's field first, on the
	 * band, the box's keys in the bar; what is typed goes to the end
	 * of the field, tab moves to the other, backspace takes the last;
	 * enter: the request repo NAME REMOTE, the box closed, the bar
	 * saying it until the reply, which is said as TA7's
	 */
	CHECK(tv_key(&v, 'a') == 0 && v.v_box == TV_B_ADD && !v.v_go);
	draw(80, 24);
	CHECK(is(row(3), "") && is(row(4), "          +-- add a recipe "
	    "repository -------------------------------+"));
	CHECK(is(row(5), "          | remote                           "
	    "                        |"));
	CHECK(at(5, 20) == TV_A_BAND && at(5, 67) == TV_A_BAND &&
	    at(5, 68) == TV_A_TEXT && at(6, 20) == TV_A_TEXT);
	CHECK(is(row(7), "          |                                  "
	    "                        |"));
	CHECK(is(row(8), "          | shtetl writes it to remotes.recipes in "
	    "shtetl.conf;      |"));
	CHECK(is(row(9), "          | the next foundation build clones it.   "
	    "                  |"));
	CHECK(is(row(10), "          +---------------------------------------"
	    "-------------------+"));
	CHECK(is(row(11), "") && is(row(23), abar));
	typed("github.com/example/shtetl-mailx");
	(void) tv_key(&v, TV_K_BACK);
	typed("\tmail");
	draw(80, 24);
	CHECK(is(row(5), "          | remote  github.com/example/shtetl-mail   "
	    "                |"));
	CHECK(is(row(6), "          | name    mail                             "
	    "                |"));
	CHECK(at(5, 20) == TV_A_TEXT && at(6, 20) == TV_A_BAND);
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_go && v.v_nreq == 3 &&
	    v.v_box == TV_B_NONE && is(v.v_req[0], "repo") &&
	    is(v.v_req[1], "mail") &&
	    is(v.v_req[2], "github.com/example/shtetl-mail"));
	draw(80, 24);
	CHECK(is(row(7), chead) &&
	    is(row(23), "shtetl repo mail github.com/example/shtetl-mail"));
	tv_done(&v, 0, "", "");
	draw(80, 24);
	CHECK(is(row(23), "repo mail: done"));

	/*
	 * TA18: the add box takes every key: q, the pages' digits, y and
	 * the band's letters typed; keys with no text nothing; a field at
	 * its room takes no more; a field longer than its room shows its
	 * end; esc closes it, nothing sent, the page's bar back
	 */
	(void) tv_key(&v, 'a');
	CHECK(tv_key(&v, 'q') == 0 && tv_key(&v, '2') == 0 &&
	    tv_key(&v, TV_K_UP) == 0 && tv_key(&v, TV_K_DOWN) == 0);
	typed("ycas");
	(void) tv_key(&v, '\t');
	(void) tv_key(&v, TV_K_BACK);
	CHECK(is(v.v_req[2], "q2ycas") && is(v.v_req[1], "") &&
	    v.v_box == TV_B_ADD && v.v_page == TV_P_RECIPES && !v.v_go);
	(void) tv_key(&v, '\t');
	typed("https://git.example.org/xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
	draw(80, 24);
	CHECK(is(row(5), "          | remote  example.org/xxxxxxxxxxxxxxxxxxxx"
	    "xxxxxxxxxxxxxxxx |"));
	for (i = 0; i < 300; i++)
		(void) tv_key(&v, 'x');
	CHECK(strlen(v.v_req[2]) == 255);
	CHECK(tv_key(&v, TV_K_ESC) == 0 && v.v_box == TV_B_NONE &&
	    v.v_nreq == 0 && !v.v_go);
	draw(80, 24);
	CHECK(is(row(7), chead) && is(row(23), rbar));

	/*
	 * TA19: enter with the fields empty: sent as typed, the daemon
	 * refusing what it refuses, its refusal said
	 */
	(void) tv_key(&v, 'a');
	(void) tv_key(&v, TV_K_ENTER);
	CHECK(v.v_go && v.v_nreq == 3 && is(v.v_req[1], "") &&
	    is(v.v_req[2], ""));
	tv_done(&v, 1, "", "shtetl: shtetl.conf: remotes.recipes.\"\": "
	    "invalid name: empty\n");
	draw(80, 24);
	CHECK(is(row(23), "shtetl: shtetl.conf: remotes.recipes.\"\": "
	    "invalid name: empty"));

	/*
	 * TA20, TV48: c on a container's recipe: the create box, the
	 * foundations in it, the band on the first; down and up move it
	 * and stop at either end; q nothing; enter: the request create H
	 * --on F, the box closed, the bar saying it
	 */
	for (i = 0; i < 2; i++)
		(void) tv_key(&v, TV_K_DOWN);
	CHECK(v.v_rsel == 6 && tv_key(&v, 'c') == 0 &&
	    v.v_box == TV_B_CREATE && !v.v_go);
	draw(80, 24);
	CHECK(is(row(4), "          +-- create redis on -----------------------"
	    "----------------+"));
	CHECK(is(row(5), "          | box                                    "
	    "                  |"));
	CHECK(is(row(6), "          | lean                                   "
	    "                  |"));
	CHECK(is(row(7), "          +---------------------------------------"
	    "-------------------+"));
	CHECK(at(5, 11) == TV_A_BAND && at(5, 68) == TV_A_BAND &&
	    at(5, 69) == TV_A_TEXT && at(6, 11) == TV_A_TEXT &&
	    is(row(23), cbar));
	CHECK(tv_key(&v, TV_K_UP) == 0 && v.v_fsel == 0);
	for (i = 0; i < 3; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_fsel == 1 && at(6, 11) == TV_A_BAND &&
	    tv_key(&v, 'q') == 0 && v.v_box == TV_B_CREATE);
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_go && v.v_nreq == 4 &&
	    v.v_box == TV_B_NONE && is(v.v_req[0], "create") &&
	    is(v.v_req[1], "redis") && is(v.v_req[2], "--on") &&
	    is(v.v_req[3], "lean"));
	draw(80, 24);
	CHECK(is(row(23), "shtetl create redis --on lean"));
	tv_done(&v, 0, "", "");
	draw(80, 24);
	CHECK(is(row(23), "create redis: done"));

	/*
	 * TA20: c on a system's recipe: the box, esc closing it with
	 * nothing sent; on a foundation's: nothing, a foundation being
	 * made by its first roll
	 */
	for (i = 0; i < 2; i++)
		(void) tv_key(&v, TV_K_DOWN);
	(void) tv_key(&v, 'c');
	draw(80, 24);
	CHECK(v.v_box == TV_B_CREATE && is(v.v_req[1], "s2sys") &&
	    v.v_fsel == 0 && at(5, 11) == TV_A_BAND);
	CHECK(tv_key(&v, TV_K_ESC) == 0 && v.v_box == TV_B_NONE &&
	    v.v_nreq == 0 && !v.v_go);
	v.v_rsel = 0;
	CHECK(tv_key(&v, 'c') == 0 && v.v_box == TV_B_NONE &&
	    v.v_nreq == 0);

	/*
	 * TA21: the facts changing under the create box: the band on the
	 * last foundation there is, the request keeping its house; none
	 * left: the box empty, enter nothing, esc closing it
	 */
	v.v_rsel = 6;
	(void) tv_key(&v, 'c');
	(void) tv_key(&v, TV_K_DOWN);
	facts("foundations [ { name = box; state = idle; } ]\n"
	    "recipes [ { name = x; kind = container; recipe = "
	    "containers/x; } ]\n");
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_go &&
	    is(v.v_req[1], "redis") && is(v.v_req[3], "box"));
	tv_done(&v, 0, "", "");
	(void) tv_key(&v, 'c');
	facts("recipes [ { name = x; kind = container; recipe = "
	    "containers/x; } ]\n");
	draw(80, 24);
	CHECK(is(row(4), "          +-- create x on ---------------------------"
	    "----------------+"));
	CHECK(is(row(5), "          +---------------------------------------"
	    "-------------------+") && is(row(6), ""));
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && !v.v_go &&
	    v.v_box == TV_B_CREATE);
	(void) tv_key(&v, TV_K_ESC);

	/*
	 * TA24, TV68: a question of the quiz of a create sent: its box, the
	 * answer typed on the band, q and a digit typed too; enter nothing
	 * until there is an answer, then the box closed, the request kept
	 */
	fresh(shelf);
	(void) tv_key(&v, '2');
	v.v_rsel = 6;
	(void) tv_key(&v, 'c');
	(void) tv_key(&v, TV_K_ENTER);
	tv_quiz(&v, "Its address on the home network", 0);
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_box == TV_B_QUIZ);
	typed("q2/24x");
	(void) tv_key(&v, TV_K_BACK);
	(void) tv_key(&v, '\t');
	(void) tv_key(&v, TV_K_NONE);
	draw(80, 24);
	CHECK(is(row(3), "") && is(row(4), "  +-- create redis ----------"
	    "------------------------------------------------+"));
	CHECK(is(row(5), "  | Its address on the home network"
	    "                                          |"));
	CHECK(is(row(6), "  | q2/24                          "
	    "                                          |"));
	CHECK(is(row(7), "  +--------------------------------"
	    "------------------------------------------+") &&
	    is(row(8), "") && is(row(23), " enter answer  esc cancel"));
	CHECK(at(5, 4) == TV_A_TEXT && at(6, 4) == TV_A_BAND);
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_box == TV_B_NONE &&
	    is(v.v_ans, "q2/24") && v.v_nreq == 4 && v.v_go);

	/*
	 * TA24, TV68: one not to be shown: a * for each character, the
	 * answer before it gone; longer than its field, the field full; esc:
	 * the request let go, and its reply cancelled
	 */
	tv_quiz(&v, "Your password", 1);
	CHECK(v.v_ans[0] == '\0');
	typed("s2 pw");
	draw(80, 24);
	CHECK(is(row(6), "  | *****                          "
	    "                                          |"));
	for (i = 0; i < 100; i++)
		(void) tv_key(&v, 'x');
	draw(80, 24);
	CHECK(is(row(6), "  | ********************************"
	    "**************************************** |"));
	CHECK(tv_key(&v, TV_K_ESC) == 0 && v.v_box == TV_B_NONE &&
	    v.v_nreq == 0);
	tv_done(&v, 1, "", "");
	draw(80, 24);
	CHECK(is(row(23), "create redis: cancelled") && !v.v_go);

	/*
	 * TV50: b: the recipe builder's box, saying it is not plumbed, its
	 * bar; any key takes the list back, q and a page's digit doing
	 * nothing else
	 */
	fresh(shelf);
	(void) tv_key(&v, '2');
	for (i = 0; i < (int)(sizeof (keys) / sizeof (keys[0])); i++) {
		CHECK(tv_key(&v, 'b') == 0 && v.v_box == TV_B_BUILD);
		draw(80, 24);
		CHECK(is(row(3), "") && is(row(4), "          +-- recipe "
		    "builder ----------------------------------------+"));
		CHECK(is(row(5), "          | Not plumbed yet. This is "
		    "where a recipe will be put      |"));
		CHECK(is(row(6), "          | together by asking: its kind, "
		    "its foundation, its        |"));
		CHECK(is(row(7), "          | packages, its data, and what "
		    "it requires. How that       |"));
		CHECK(is(row(8), "          | works is still to be decided."
		    "                            |"));
		CHECK(is(row(9), "          +-------------------------------"
		    "---------------------------+") && is(row(10), "") &&
		    is(row(23), " any key back"));
		CHECK(tv_key(&v, keys[i]) == 0 && v.v_box == TV_B_NONE &&
		    v.v_page == TV_P_RECIPES && !v.v_go && v.v_text == NULL);
		draw(80, 24);
		CHECK(is(row(7), chead) && is(row(23), rbar));
	}

	/*
	 * TV48: more foundations than the box holds, 25 for 17: the band
	 * moved past the last shown scrolls them, its row in sight
	 */
	many(doc, sizeof (doc), "foundations", "f", "state = idle;", 25);
	t = doc + strlen(doc);
	(void) snprintf(t, sizeof (doc) - (size_t)(t - doc), "recipes [ { "
	    "name = x; kind = container; recipe = containers/x; } ]\n");
	facts(doc);
	(void) tv_key(&v, 'c');
	draw(80, 24);
	CHECK(is(row(5), "          | f00                                    "
	    "                  |") && starts(row(21), "          | f16 ") &&
	    starts(row(22), "          +---") && is(row(23), cbar));
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_fsel == 20 && starts(row(5), "          | f04 ") &&
	    starts(row(21), "          | f20 ") && at(21, 11) == TV_A_BAND);
	(void) tv_key(&v, TV_K_ESC);
}

/*
 * Page 3 (t-resources): the pools, their bars, FULL and disks; the
 * spaces and their pools; the datasets, their names, sizes, owners and
 * the houses that see them; a wider window; the datasets scrolled; and
 * the facts of a daemon older than page 3.
 */
static void
test_estate(void)
{
	static const char phead[] = "  POOL      HEALTH    USED"
	    "                                    DISKS";
	static const char shead[] =
	    "  SPACE     ROOT                          POOL";
	static const char dhead[] =
	    "  DATASET                        USED  REFER OWNER      SEEN BY";
	int i;

	/*
	 * TV51: the pools at the floor, in the facts' order: name, health,
	 * the share allocated as a bar of 12 cells in eighths, its percent,
	 * allocated of its size; a mirror's type and its disks, two lone
	 * disks each its path, cut at the edge; a pool that says no size,
	 * 0 percent and its bar empty
	 */
	fresh(estate);
	CHECK(tv_key(&v, '3') == 0 && v.v_page == TV_P_RESOURCES);
	draw(80, 24);
	CHECK(is(row(3), phead));
	CHECK(is(row(4), "  zroot     ONLINE    " FULL FULL FULL FULL FULL
	    "\xe2\x96\x8c" SHADE SHADE SHADE SHADE SHADE SHADE
	    "  45%        55G of 120G    mirror: /dev/ada0p"));
	CHECK(is(row(5), "  tank      DEGRADED  " FULL FULL FULL FULL FULL
	    FULL FULL FULL FULL FULL SHADE SHADE
	    "  84%  FULL  84G of 100G    /dev/da0; /dev/da1"));
	CHECK(is(row(6), "  cold      UNAVAIL   " SHADE SHADE SHADE SHADE
	    SHADE SHADE SHADE SHADE SHADE SHADE SHADE SHADE
	    "   0%        0B of 0B"));
	/*
	 * TV52: above 80 percent the bar yellow and a FULL badge in yellow;
	 * under, the bar in the terminal's own color; 80 percent itself
	 * not above, and 81 above
	 */
	CHECK(at(4, 22) == TV_A_TEXT && at(4, 27) == TV_A_TEXT &&
	    at(5, 22) == TV_A_FG_YELLOW && at(5, 31) == TV_A_FG_YELLOW &&
	    at(5, 32) == TV_A_TEXT && at(5, 40) == TV_A_YELLOW &&
	    at(5, 45) == TV_A_YELLOW && at(5, 46) == TV_A_TEXT);
	/*
	 * TV53: the spaces, in the facts' order, each its root and the
	 * pool that lists it
	 */
	CHECK(is(row(7), "") && is(row(8), shead) &&
	    is(row(9), "  lake      tank/shtetl/lake              tank") &&
	    is(row(10), "  config    zroot/shtetl/config           zroot") &&
	    is(row(11), "  build     cold/build                    cold") &&
	    is(row(12), "  run       zroot/shtetl/run              zroot"));
	/*
	 * TV54: the datasets: each by its space's name and the rest of it
	 * below the space's root, a root by its space's name; its middle
	 * cut out where it is longer than its column; used and referenced
	 * in 1024s, a decimal below 10, no AVAIL at the floor; its owner,
	 * or -; the houses but its owner that see it, read-only after one
	 * that sees it so; none where no other does
	 */
	CHECK(is(row(13), "") && is(row(14), dhead) &&
	    is(row(15), "  lake                           2.4G  104K  -") &&
	    is(row(17), "  config                         136K  136K  -") &&
	    is(row(18), "  run                            4.8G  96K   -") &&
	    is(row(20), "  run/container...6_16_23Z-nginx 1.2G  880M  nginx") &&
	    is(row(22), "  run/data/nginx                 3.1G  96K   nginx") &&
	    is(row(23), pbar));
	/*
	 * TV56: down shows the next dataset, the heads kept; held where
	 * the last is in sight; up back, held at the first
	 */
	CHECK(tv_key(&v, TV_K_DOWN) == 0);
	draw(80, 24);
	CHECK(is(row(14), dhead) &&
	    is(row(15), "  lake/containers                96K   96K   -"));
	for (i = 0; i < 9; i++)
		CHECK(tv_key(&v, TV_K_DOWN) == 0);
	draw(80, 24);
	CHECK(is(row(15), "  run/containers                 1.2G  96K   -") &&
	    is(row(19), "  run/data/nginx/www             3.1G  3.1G  "
	    "nginx      apache read-only, php") &&
	    is(row(20), "  run/data/apache                420M  96K   "
	    "apache") &&
	    is(row(21), "  run/data/apache/apache         420M  420M  "
	    "apache     nginx read-only") &&
	    is(row(22), "  elsewhere/x                    512B  512B  -"));
	CHECK(tv_key(&v, TV_K_UP) == 0);
	draw(80, 24);
	CHECK(is(row(15), "  run                            4.8G  96K   -"));
	for (i = 0; i < 9; i++)
		CHECK(tv_key(&v, TV_K_UP) == 0);
	draw(80, 24);
	CHECK(is(row(15), "  lake                           2.4G  104K  -"));
	/*
	 * TV55: wider than the floor: the datasets' names take the width
	 * beyond it, the rest of each row after them, AVAIL drawn from six
	 * columns beyond it; a pool's disks whole; every dataset in sight
	 */
	draw(85, 24);
	CHECK(is(row(14), "  DATASET                             USED  REFER "
	    "OWNER      SEEN BY"));
	draw(86, 24);
	CHECK(is(row(14), "  DATASET                        USED  REFER AVAIL "
	    "OWNER      SEEN BY") &&
	    is(row(15), "  lake                           2.4G  104K  16G   "
	    "-"));
	draw(100, 30);
	CHECK(is(row(4) + strlen(row(4)) - 32,
	    "mirror: /dev/ada0p3, /dev/ada1p3") &&
	    is(row(14), "  DATASET                                      USED  "
	    "REFER AVAIL OWNER      SEEN BY") &&
	    is(row(20), "  run/containers/15.1-...12-25T06_16_23Z-nginx 1.2G  "
	    "880M  65G   nginx") &&
	    is(row(23), "  run/data/nginx/www                           3.1G  "
	    "3.1G  65G   nginx      apache read-only, php") &&
	    is(row(26), "  elsewhere/x                                  512B  "
	    "512B  1.0K  -") && is(row(27), "") && is(row(29), pbar));
	/* TV52: 80 percent, then 81 */
	fresh("pools [ { name = p; health = ONLINE; size = 100;\n"
	    "allocated = 80; } ]\n");
	v.v_page = TV_P_RESOURCES;
	draw(80, 24);
	CHECK(is(row(4), "  p         ONLINE    " FULL FULL FULL FULL FULL
	    FULL FULL FULL FULL "\xe2\x96\x8c" SHADE SHADE
	    "  80%        80B of 100B") && at(4, 22) == TV_A_TEXT);
	fresh("pools [ { name = p; health = ONLINE; size = 100;\n"
	    "allocated = 81; } ]\n");
	v.v_page = TV_P_RESOURCES;
	draw(80, 24);
	CHECK(strstr(row(4), "  81%  FULL  81B of 100B") != NULL &&
	    at(4, 22) == TV_A_FG_YELLOW && at(4, 40) == TV_A_YELLOW);
	/* TV51: without UTF-8, # for a full cell of the bar, . for others */
	ascii = 1;
	fresh(estate);
	v.v_page = TV_P_RESOURCES;
	draw(80, 24);
	CHECK(starts(row(4), "  zroot     ONLINE    #####.......  45%"));
	ascii = 0;
	/*
	 * TV57: a daemon older than page 3: no pools, no datasets: the
	 * heads, and each space with no pool; spaces, pools and datasets
	 * of another type, none, and an element that is no object a row of
	 * blanks
	 */
	fresh(site);
	v.v_page = TV_P_RESOURCES;
	draw(80, 24);
	CHECK(is(row(3), phead) && is(row(4), "") && is(row(5), shead) &&
	    is(row(6), "  lake      tank/lake") &&
	    is(row(7), "  run       fast/run") && is(row(8), "") &&
	    starts(row(9), "  DATASET ") && is(row(10), ""));
	fresh("spaces = 1; pools = [ 7 ]; datasets = { x = 1; };\n");
	CHECK(v.v_f.t_nspace == 0 && v.v_f.t_npool == 1 &&
	    is(v.v_f.t_pool[0].pl_name, "") && v.v_f.t_pool[0].pl_nvdev == 0 &&
	    v.v_f.t_ndataset == 0);
}

/*
 * The graphs (t-graph): g on page 1, then pages 2 and 3, the toggle
 * held; each graph's lines at the floor, and page 3's wider; the keys
 * a graph takes and those it does not; its lines scrolled; the same
 * without UTF-8; and the graphs of no facts.
 */
static void
test_graph(void)
{
	char many[4096];
	size_t n;
	int i;

	/*
	 * TV58: page 1 as a graph: the foundations and the houses on them
	 * as the list has them, their marks and their tree's lines, no
	 * band; from each house an edge for each dataset of its own
	 * another house's jail sees, read-only or not, a line to each,
	 * cut at the window's edge; a house's own data none, and what a
	 * house not listed owns none; a name longer than its column cut
	 * before the edges
	 */
	fresh(web);
	CHECK(tv_key(&v, 'g') == 0 && v.v_graph);
	draw(80, 24);
	CHECK(is(row(3), "  BUILT ON     OWNS AND REQUIRES") &&
	    is(row(4), "  box") && at(4, 2) == TV_A_TEXT);
	CHECK(is(row(5), DIAMOND " " TEE " nginx      " OWNS " nginx:www "
	    LINE LINE " read-only at /usr/local/www " LINE LINE ARROW
	    " apache") && at(5, 0) == TV_A_FG_GREEN);
	CHECK(is(row(6), "               " OWNS " nginx:www " LINE LINE
	    " at /srv " LINE LINE ARROW " php"));
	CHECK(is(row(7), "               " OWNS " nginx:www/a-dataset-"
	    "longer-than-its-column " LINE LINE " read-on"));
	CHECK(is(row(8), DIAMOND " " TEE " apache") &&
	    is(row(9), "  " ELBOW " php") && is(row(10), "  lean"));
	CHECK(is(row(11), DIAMOND " " TEE " db         " OWNS " db:pgdata "
	    LINE LINE " read-only at /var/db/pg " LINE LINE ARROW
	    " apache"));
	CHECK(is(row(12), DIAMOND " " ELBOW " s2sys") &&
	    at(12, 0) == TV_A_FG_MAGENTA && is(row(13), "  stray-of-the") &&
	    is(row(14), "") && is(row(23), gbar));

	/*
	 * TV59, TV61: the toggle held on page 2, its graph: the recipes'
	 * layers as a tree, nearest last, those they begin with alike
	 * drawn once, a recipe's own file another imports with the other
	 * below it; below a layer that is the last of its siblings, no
	 * line passing, whether one recipe or four run below it; at each
	 * recipe's own file the state of what is made from it, as the
	 * list draws it; the recipe refused left out
	 */
	CHECK(tv_key(&v, '2') == 0 && v.v_graph);
	draw(80, 24);
	CHECK(is(row(3), "  LAYERS, NEAREST LAST                         "
	    "             STATE") && is(row(4), "  shtetl.conf") &&
	    is(row(5), "  " TEE LINE " container in shtetl.conf"));
	CHECK(is(row(6), "  " BAR "  " TEE LINE " containers/base.conf     "
	    "                            AVAILABLE") && at(6, 61) ==
	    TV_A_SLATE);
	CHECK(is(row(7), "  " BAR "  " BAR "  " ELBOW LINE " containers/"
	    "app.conf                               AVAILABLE"));
	CHECK(is(row(8), "  " BAR "  " ELBOW LINE " web/common/tls.conf"));
	CHECK(is(row(9), "  " BAR "     " TEE LINE " web/containers/"
	    "apache.conf                        CURRENT") && at(9, 61) ==
	    TV_A_GREEN);
	CHECK(is(row(10), "  " BAR "     " TEE LINE " web/containers/"
	    "nginx.conf                         CURRENT"));
	CHECK(is(row(11), "  " BAR "     " TEE LINE " web/containers/"
	    "php.conf                           CURRENT"));
	CHECK(is(row(12), "  " BAR "     " ELBOW LINE " web/containers/"
	    "redis.conf                         AVAILABLE"));
	CHECK(is(row(13), "  " TEE LINE " foundations/box.conf               "
	    "                     CURRENT"));
	CHECK(is(row(14), "  " TEE LINE " systems/s2sys.conf                 "
	    "                     BOOTED") && at(14, 61) == TV_A_MAGENTA);
	CHECK(is(row(15), "  " ELBOW LINE " web/common/base.conf") &&
	    is(row(16), "     " ELBOW LINE " web/foundations/lean.conf      "
	    "                      CURRENT") && is(row(17), "") &&
	    is(row(23), gbar));

	/*
	 * TV60, TV61: on page 3, its graph: each space after its pool, a
	 * space on no pool listed after none; below a space the datasets
	 * of it a house's jail sees, each its name as the list has it, a
	 * long one cut in the middle, its owner and every house that sees
	 * it, read-only where it does so; a dataset none sees left out;
	 * wider, the names take the width
	 */
	CHECK(tv_key(&v, '3') == 0 && v.v_graph);
	draw(80, 24);
	CHECK(is(row(3), "  POOL       SPACE, DATASET             OWNER      "
	    "MOUNTED IN") && is(row(4), "  zroot   " LINE LINE " run"));
	CHECK(is(row(5), "             " TEE LINE " run/data/nginx/www      "
	    "nginx      nginx, apache read-only, php"));
	CHECK(is(row(6), "             " TEE LINE " run/data/n...its-column "
	    "nginx      php read-only"));
	CHECK(is(row(7), "             " TEE LINE " run/data/apache/apache  "
	    "apache     apache"));
	CHECK(is(row(8), "             " ELBOW LINE " run/data/db/pgdata      "
	    "db         apache read-only, db"));
	CHECK(is(row(9), "  zroot   " LINE LINE " build") &&
	    is(row(10), "  tank    " LINE LINE " lake") &&
	    is(row(11), "          " LINE LINE " cold") && is(row(12), "") &&
	    is(row(23), gbar));
	draw(120, 30);
	CHECK(is(row(3), "  POOL       SPACE, DATASET                        "
	    "                             OWNER      MOUNTED IN"));
	CHECK(is(row(6), "             " TEE LINE " run/data/nginx/www/a-"
	    "dataset-longer-than-its-column             nginx      php "
	    "read-only"));

	/*
	 * TV61: g again, the list, each page's key bar naming g; with
	 * page 1's details open, the graph, and g again the details
	 */
	CHECK(tv_key(&v, 'g') == 0 && !v.v_graph);
	draw(80, 24);
	CHECK(starts(row(3), "  POOL      HEALTH") && is(row(23), pbar));
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(is(row(23), rbar));
	(void) tv_key(&v, '1');
	draw(80, 24);
	CHECK(is(row(23), hbar));
	CHECK(tv_key(&v, TV_K_ENTER) == 0 && v.v_detail &&
	    tv_key(&v, 'g') == 0);
	draw(80, 24);
	CHECK(is(row(4), "  box") && is(row(23), gbar));
	(void) tv_key(&v, 'g');
	draw(80, 24);
	CHECK(v.v_detail && is(row(23), dbar));
	(void) tv_key(&v, TV_K_ESC);

	/*
	 * TV62: a graph takes no act's key: u and enter on page 1; enter,
	 * c, a and b on page 2: nothing asked, opened or sent; q quits
	 */
	(void) tv_key(&v, 'g');
	CHECK(tv_key(&v, 'u') == 0 && is(v.v_ask, "") &&
	    tv_key(&v, TV_K_ENTER) == 0 && !v.v_detail);
	CHECK(tv_key(&v, '2') == 0 && tv_key(&v, TV_K_ENTER) == 0 &&
	    v.v_nreq == 0 && tv_key(&v, 'c') == 0 && tv_key(&v, 'a') == 0 &&
	    tv_key(&v, 'b') == 0 && v.v_box == TV_B_NONE && v.v_graph);
	CHECK(tv_key(&v, 'q') == 1);

	/*
	 * TV63: more lines than the window holds, 31 for 19: down
	 * scrolls them, the heads kept, held at the last; up back, held
	 * at the first; a page's digit starts its graph at its top
	 */
	n = (size_t)snprintf(many, sizeof (many), "foundations [ { name = "
	    "f; state = idle; } ]\nhouses [\n");
	for (i = 0; i < 30; i++)
		n += (size_t)snprintf(many + n, sizeof (many) - n,
		    "{ name = h%02d; kind = container; state = active; "
		    "foundation = f; },\n", i);
	(void) snprintf(many + n, sizeof (many) - n, "]\n");
	facts(many);
	(void) tv_key(&v, '1');
	draw(80, 24);
	CHECK(is(row(4), "  f") && is(row(22), "  " TEE " h17"));
	for (i = 0; i < 15; i++)
		(void) tv_key(&v, TV_K_DOWN);
	draw(80, 24);
	CHECK(v.v_gtop == 12 &&
	    is(row(3), "  BUILT ON     OWNS AND REQUIRES") &&
	    is(row(4), "  " TEE " h11") && is(row(22), "  " ELBOW " h29"));
	(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_gtop == 11 && is(row(4), "  " TEE " h10"));
	for (i = 0; i < 20; i++)
		(void) tv_key(&v, TV_K_UP);
	draw(80, 24);
	CHECK(v.v_gtop == 0 && is(row(4), "  f"));
	for (i = 0; i < 5; i++)
		(void) tv_key(&v, TV_K_DOWN);
	CHECK(tv_key(&v, '2') == 0 && v.v_gtop == 0);

	/* TV64: without UTF-8: the lines as -, | and `, the heads as > */
	ascii = 1;
	fresh(web);
	(void) tv_key(&v, 'g');
	draw(80, 24);
	CHECK(is(row(5), "* | nginx      -- owns --> nginx:www -- read-only "
	    "at /usr/local/www --> apache") && is(row(9), "  ` php"));
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(is(row(7), "  |  |  `- containers/app.conf                    "
	    "           AVAILABLE"));
	(void) tv_key(&v, '3');
	draw(80, 24);
	CHECK(is(row(8), "             `- run/data/db/pgdata      db         "
	    "apache read-only, db"));
	ascii = 0;

	/*
	 * TV65: the graphs of no facts, and of a document from a daemon
	 * older than t-graph or of another type, a recipe with no layers
	 * or layers that are no list: the heads, no line
	 */
	fresh("beam { state = converged; }\n");
	(void) tv_key(&v, 'g');
	for (i = '1'; i <= '3'; i++) {
		(void) tv_key(&v, i);
		draw(80, 24);
		CHECK(!is(row(3), "") && is(row(4), "") && is(row(23), gbar));
	}
	facts("recipes [ { name = a; kind = container; recipe = "
	    "containers/a; }, { name = b; kind = container; recipe = "
	    "containers/b; layers = x; } ]\n");
	(void) tv_key(&v, '2');
	draw(80, 24);
	CHECK(v.v_f.t_nrecipe == 2 && v.v_f.t_recipe[1].rc_nlayers == 0 &&
	    is(row(4), ""));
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
	    " 1 houses [2 recipes]  3 resources --+") &&
	    !starts(row(4), "  box ") && is(row(23), rbar));
	CHECK(tv_key(&v, TV_K_UP) == 0 && v.v_sel == 12);
	CHECK(tv_key(&v, '3') == 0 && v.v_page == TV_P_RESOURCES);
	draw(80, 24);
	CHECK(is(row(0), "+-- shtetl ------------------------------ "
	    " 1 houses  2 recipes [3 resources] --+") &&
	    starts(row(3), "  POOL") && is(row(4), "") && is(row(23), pbar));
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
	test_recipes();
	test_shelf();
	test_estate();
	test_graph();
	tv_facts_free(&v.v_f);
	free(v.v_text);
	tv_grid_free(&g);
	free(text);
	return (0);
}
