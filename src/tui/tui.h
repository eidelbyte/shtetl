/*
 * shtetl-tui (sprint 2): the facts it holds, the grid a page is drawn
 * into, and its state. read.c is the one file of it that knows UCL,
 * screen.c the one that knows a terminal; page.c draws and answers keys
 * between them, and the mac tests it through grids (family TV).
 */

#ifndef	SH_TUI_H
#define	SH_TUI_H

#include <stddef.h>
#include <stdint.h>

/*
 * A foundation, a house and the beam, as shtetl facts says them, each
 * field "" where it says none. Zeroed, the facts are none: what the TUI
 * shows before the daemon first answers.
 */
struct tv_found {
	char	*f_name;
	char	*f_state;
	char	*f_step;
};

struct tv_house {
	char	*h_name;
	char	*h_kind;
	char	*h_state;
	char	*h_step;
	char	*h_stall;
	char	*h_by;
	size_t	h_nqueued;
};

struct tv_facts {
	struct tv_found	*t_found;
	size_t		t_nfound;
	struct tv_house	*t_house;
	size_t		t_nhouse;
	char		t_beam[16];	/* its state: "", no beam */
};

/*
 * DOC, shtetl facts' document, into *F: 0; or -1, ERR saying why, and
 * *F empty.
 */
int tv_read(const char *doc, struct tv_facts *f, char *err, size_t errlen);
void tv_facts_free(struct tv_facts *f);

/* What a cell is drawn in. */
enum tv_at {
	TV_A_TEXT,		/* the terminal's own colors */
	TV_A_BAR,		/* reversed, the key bar */
	TV_A_BAND,		/* the selected row, on bright black */
	TV_A_GREEN,		/* the badges: black on the color */
	TV_A_BLUE,
	TV_A_CYAN,
	TV_A_YELLOW,
	TV_A_SLATE,
	TV_A_RED,
	TV_A_N
};

/* A cell: a code point, and what it is drawn in. */
struct tv_cell {
	uint32_t	c_ch;
	unsigned char	c_at;
};

/* The grid a page is drawn into, W columns by H rows. */
struct tv_grid {
	int		g_w;
	int		g_h;
	struct tv_cell	*g_c;
};

void tv_grid_init(struct tv_grid *g, int w, int h);
void tv_grid_free(struct tv_grid *g);
/*
 * S at ROW and COL in AT, cut at the edge, each byte that is not
 * printable ASCII drawn as ?, so that no byte of the daemon's reaches
 * the terminal as a control: the column after.
 */
int tv_put(struct tv_grid *g, int row, int col, int at, const char *s);
/* Every cell of ROW in TV_A_TEXT given AT instead. */
void tv_row_at(struct tv_grid *g, int row, int at);
/*
 * G's text, a line for each row, its trailing blanks left out:
 * allocated, the caller's.
 */
char *tv_grid_text(const struct tv_grid *g);

/* The pages, and the keys the TUI answers beside ASCII. */
enum tv_page { TV_P_HOUSES, TV_P_RECIPES, TV_P_RESOURCES };
enum { TV_K_UP = 0x100, TV_K_DOWN, TV_K_NONE };

/* The TUI's state. */
struct tv {
	struct tv_facts	v_f;
	int		v_up;		/* the daemon answered the last ask */
	const char	*v_host;	/* the machine's name */
	enum tv_page	v_page;
	size_t		v_sel;		/* the band's row on page 1 */
	size_t		v_top;		/* the first of them shown */
	char		v_bar[256];	/* said in the key bar, or "" */
};

/*
 * The daemon's reply to shtetl facts, what it sent on standard output
 * and on standard error, taken into V: the daemon up where it sent a
 * document, its facts then V's; the first line on standard error, or
 * why the document could not be read, said in the key bar. Where there
 * is no document V's facts are kept, the last ones known.
 */
void tv_reply(struct tv *v, const char *out, const char *err);
/* V drawn into G, its size the terminal's. */
void tv_draw(struct tv *v, struct tv_grid *g);
/* KEY, one the person pressed, answered: 1 where the TUI quits. */
int tv_key(struct tv *v, int key);

/* The floor: a terminal smaller than this is refused (as the picker). */
#define	TV_MIN_W	80
#define	TV_MIN_H	24

/* A window of W by H below the floor: -1, ERR saying so; else 0. */
int tv_small(int w, int h, char *err, size_t len);

#endif	/* SH_TUI_H */
