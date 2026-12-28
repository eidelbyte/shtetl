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
 * string "" where it says none, each number and flag 0. Zeroed, the
 * facts are none: what the TUI shows before the daemon first answers.
 */
struct tv_found {
	char	*f_name;
	char	*f_state;
	char	*f_step;
	char	*f_version;
	char	*f_stall;
	int64_t	f_made;		/* its newest version's creation */
	char	**f_sched;	/* its schedules, as written */
	size_t	f_nsched;
};

/* A version of a house, as the spaces keep it. */
struct tv_ver {
	char	*vr_name;
	int64_t	vr_made;
	int64_t	vr_snaps;
	int	vr_run;
	int	vr_lake;
};

/* A dataset a house's jail sees. */
struct tv_seen {
	char	*se_ds;		/* its name */
	char	*se_house;
	char	*se_data;
	char	*se_at;
	char	*se_in;
	int	se_ro;
};

struct tv_house {
	char		*h_name;
	char		*h_kind;
	char		*h_state;
	char		*h_step;
	char		*h_stall;
	char		*h_by;
	char		*h_version;
	char		*h_foundation;	/* what its version is a clone of */
	char		*h_on;
	char		*h_booted;	/* the version of it the host runs */
	char		**h_queued;
	size_t		h_nqueued;
	int		h_frozen;
	int		h_jail;
	int64_t		h_made;
	int64_t		h_left;		/* snapshots the lake lacks */
	struct tv_ver	*h_ver;
	size_t		h_nver;
	char		**h_saves;	/* it can go back to */
	size_t		h_nsaves;
	struct tv_seen	*h_sees;
	size_t		h_nsees;
	char		**h_layers;
	size_t		h_nlayers;
};

/* A recipe repository, as remotes.recipes names it. */
struct tv_repo {
	char	*rp_name;
	char	*rp_remote;
	int	rp_cloned;
};

/* A recipe of zconfig. */
struct tv_recipe {
	char	*rc_name;
	char	*rc_kind;
	char	*rc_recipe;	/* as shtetl show takes it */
	char	*rc_in;		/* its repository; "" for zconfig's top */
	char	**rc_layers;	/* its files, nearest last; none, refused */
	size_t	rc_nlayers;
};

/* A space, and its root. */
struct tv_space {
	char	*sp_name;
	char	*sp_root;
};

/* A top-level vdev of a pool: its type, and its disks' paths. */
struct tv_vdev {
	char	*vd_type;
	char	**vd_disks;
	size_t	vd_ndisks;
};

/* A pool a space is on, its sizes in bytes. */
struct tv_pool {
	char		*pl_name;
	char		*pl_health;
	int64_t		pl_size;
	int64_t		pl_alloc;
	char		**pl_spaces;	/* the names of those on it */
	size_t		pl_nspaces;
	struct tv_vdev	*pl_vdev;
	size_t		pl_nvdev;
};

/* A dataset of a space, its sizes in bytes. */
struct tv_dataset {
	char	*ds_name;
	char	*ds_space;
	char	*ds_house;	/* its owner, or "" */
	int64_t	ds_used;
	int64_t	ds_avail;
	int64_t	ds_refer;
};

struct tv_facts {
	struct tv_found		*t_found;
	size_t			t_nfound;
	struct tv_house		*t_house;
	size_t			t_nhouse;
	struct tv_repo		*t_repo;
	size_t			t_nrepo;
	struct tv_recipe	*t_recipe;
	size_t			t_nrecipe;
	struct tv_space		*t_space;
	size_t			t_nspace;
	struct tv_pool		*t_pool;
	size_t			t_npool;
	struct tv_dataset	*t_dataset;
	size_t			t_ndataset;
	char			t_beam[16];	/* its state: "", no beam */
	int			t_outer;	/* the host in outer space */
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
	TV_A_WHITE,
	TV_A_MAGENTA,
	TV_A_FG_GREEN,		/* the marks and the bar: the color on */
	TV_A_FG_MAGENTA,	/* the terminal's own background */
	TV_A_FG_BLUE,
	TV_A_FG_YELLOW,		/* a pool's bar above 80 percent */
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
	int		g_ascii;	/* the terminal has no UTF-8 */
	struct tv_cell	*g_c;
};

/*
 * The characters beyond ASCII the pages draw (plan 2), as code points,
 * so that the source stays ASCII; on a terminal without UTF-8 the grid
 * draws them as ASCII: #, a cell of the bar full; ., a part of one or
 * none; -, |, |, `, >, *.
 */
#define	TV_CH_LINE	0x2500		/* the graph's lines, - */
#define	TV_CH_BAR	0x2502		/* a tree's line passing, | */
#define	TV_CH_TEE	0x251c		/* a house on its foundation */
#define	TV_CH_ELBOW	0x2514		/* the last house on it */
#define	TV_CH_ARROW	0x2192		/* an edge's head, > */
#define	TV_CH_EIGHTHS(k) (0x2590 - (k))	/* K eighths of a cell, 1 to 8 */
#define	TV_CH_SHADE	0x2591		/* a cell of the bar empty */
#define	TV_CH_DIAMOND	0x25c6		/* a mark */

/* G, W by H, every cell a blank; ASCII where the terminal has no UTF-8. */
void tv_grid_init(struct tv_grid *g, int w, int h, int ascii);
/* A row of blanks added below G's last: its number. */
int tv_grid_row(struct tv_grid *g);
void tv_grid_free(struct tv_grid *g);
/*
 * S at ROW and COL in AT, cut at the edge, each byte that is not
 * printable ASCII drawn as ?, so that no byte of the daemon's reaches
 * the terminal as a control: the column after.
 */
int tv_put(struct tv_grid *g, int row, int col, int at, const char *s);
/* CH, a TV_CH_ character, at ROW and COL in AT, where there is the column. */
void tv_putc(struct tv_grid *g, int row, int col, int at, uint32_t ch);
/* Every cell of ROW in TV_A_TEXT given AT instead. */
void tv_row_at(struct tv_grid *g, int row, int at);
/*
 * G's text in UTF-8, a line for each row, its trailing blanks left
 * out: allocated, the caller's.
 */
char *tv_grid_text(const struct tv_grid *g);

/* The pages, and the keys the TUI answers beside ASCII. */
enum tv_page { TV_P_HOUSES, TV_P_RECIPES, TV_P_RESOURCES };
enum { TV_K_UP = 0x100, TV_K_DOWN, TV_K_ENTER, TV_K_ESC, TV_K_BACK,
	TV_K_NONE };

/*
 * Page 2's boxes: none, the repository's to add, the house's to create,
 * a question of its quiz, the recipe builder's.
 */
enum tv_box { TV_B_NONE, TV_B_ADD, TV_B_CREATE, TV_B_QUIZ, TV_B_BUILD };

/* The TUI's state. */
struct tv {
	struct tv_facts	v_f;
	int		v_up;		/* the daemon answered the last ask */
	const char	*v_host;	/* the machine's name */
	int64_t		v_now;		/* the time ages are told from */
	enum tv_page	v_page;
	size_t		v_sel;		/* the band's foundation or house */
	size_t		v_top;		/* page 1's first line shown */
	int		v_detail;	/* the details pane open */
	size_t		v_vsel;		/* the version or save chosen */
	size_t		v_rsel;		/* page 2's band: its recipe */
	size_t		v_rtop;		/* page 2's first recipe shown */
	enum tv_box	v_box;		/* page 2's box open */
	int		v_field;	/* the add box's: v_req's 2 or 1 */
	size_t		v_fsel;		/* the create box's foundation */
	const char	*v_words;	/* the quiz box's question */
	int		v_hide;		/* its answer not to be shown */
	char		v_ans[1024];	/* its answer, as typed */
	char		*v_text;	/* show's reply shown, or NULL */
	size_t		v_ttop;		/* its first line shown */
	size_t		v_dtop;		/* page 3's first dataset shown */
	int		v_graph;	/* the pages drawn as graphs */
	size_t		v_gtop;		/* the graph's first line shown */
	char		v_bar[256];	/* what the facts' reply said, or "" */
	char		v_said[256];	/* what an act's reply said, or "" */
	char		v_ask[512];	/* the question in the key bar, or "" */
	char		v_req[4][256];	/* the request asked, then sent */
	int		v_nreq;		/* its words, 0 for none */
	int		v_go;		/* answered yes: main sends it */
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
/*
 * KEY, one the person pressed, answered: 1 where the TUI quits. An act
 * is asked in the key bar first, or in a box of page 2; y answers it,
 * or enter there, and V_GO says to send V_REQ, as the shtetl command
 * would; any other key lets it go, esc there. g draws the pages as
 * graphs, and again as lists (t-graph).
 */
int tv_key(struct tv *v, int key);
/*
 * A question of the quiz of the create V sent opened in its box, WORDS,
 * the caller's until the box is closed: by enter, the answer in V_ANS,
 * or by esc, V_NREQ then 0.
 */
void tv_quiz(struct tv *v, const char *words, int hide);
/* STEP of V's roll under way begun, said in the key bar (t-handoff). */
void tv_step(struct tv *v, const char *step);
/*
 * The reply to V's request taken: its exit status RC, and what it sent
 * on standard output and on standard error; said in the key bar until
 * the next key: the first line it sent, or, where it sent none, that it
 * was done, refused or, its quiz closed, cancelled. shtetl show's text,
 * where it sent one, is shown on page 2 instead, until esc.
 */
void tv_done(struct tv *v, int rc, const char *out, const char *err);

/* The floor: a terminal smaller than this is refused (as the picker). */
#define	TV_MIN_W	80
#define	TV_MIN_H	24

/* A window of W by H below the floor: -1, ERR saying so; else 0. */
int tv_small(int w, int h, char *err, size_t len);

#endif	/* SH_TUI_H */
