/*
 * The terminal: curses started and ended as zfs_rebase's picker does it
 * (src/plugins/picker/screen.c there, ground rule 6), a grid copied to
 * the screen, and the keys read. The one file of the TUI that knows a
 * terminal.
 *
 * - Refused before the terminal is touched: standard input or output
 *   not a terminal, no TERM, a window below the floor where the
 *   terminal says its size, and a TERM terminfo does not know, which
 *   newterm answers with NULL. A terminal that does not say its size,
 *   as a serial console, is judged by the loop, at curses' size.
 * - The terminal's settings read once before curses starts, and put
 *   back on every way out: the end, an atexit hook, and the handler of
 *   every fatal signal, which puts them back, gives the signal its own
 *   disposition again and raises it, so that the TUI dies of what
 *   killed it. The settings go back first and unguarded, the alternate
 *   screen's exit next, and endwin last, the one call that may block.
 *   Each fatal signal is in each handler's mask, so a second waits for
 *   the first teardown. The handlers are installed before newterm,
 *   which leaves alone a signal it does not find at SIG_DFL.
 * - SIGWINCH is ncurses' own, which getch answers with KEY_RESIZE.
 * - An attended roll's picker has the terminal while the TUI touches
 *   nothing (t-handoff). It puts back the modes it found, curses', and
 *   as it ends it leaves the alternate screen for the normal one, the
 *   cursor put back where the TUI began, and prints its last lines
 *   there. curses is taken back as from a shell: the alternate screen
 *   entered again, which saves the cursor below those lines, so that
 *   endwin's exit of it puts the cursor back there and not where the
 *   TUI began (t-box); then the next refresh puts back curses' modes
 *   and its keypad, enters the alternate screen again and repaints it
 *   whole.
 * - Nothing is written to standard output or error while curses is
 *   up: the caller says what it has to say after tv_screen_end.
 * - The cells are written as wide characters, in the person's locale;
 *   where it is not UTF-8 the grid has drawn them as ASCII.
 */

/* curses' wide-character calls, which X/Open's extended curses names */
#define	_XOPEN_SOURCE_EXTENDED	1

#include <sys/types.h>
#include <sys/ioctl.h>

#include <curses.h>
#include <errno.h>
#include <langinfo.h>
#include <locale.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <term.h>
#include <termios.h>
#include <unistd.h>
#include <wchar.h>

#include "tui/screen.h"

/* The alternate screen, by hand, for an xterm kind terminfo gives none */
#define	ALT_ON	"\033[?1049h"
#define	ALT_OFF	"\033[?1049l"

static struct termios tio;
static volatile sig_atomic_t saved, up, alt, restored;
static SCREEN *sp;
static int colored, banded, scrolled;
static const char *enter;	/* the alternate screen's entry, or NULL */

static void
restore(void)
{
	if (saved)
		(void) tcsetattr(STDIN_FILENO, TCSANOW, &tio);
	if (alt) {
		alt = 0;
		(void) write(STDOUT_FILENO, ALT_OFF, sizeof (ALT_OFF) - 1);
	}
	if (restored)
		return;
	restored = 1;
	if (up) {
		up = 0;
		(void) endwin();
	}
}

static void
onsig(int sig)
{
	restore();
	(void) signal(sig, SIG_DFL);
	(void) raise(sig);
}

static void
atend(void)
{
	restore();
}

/*
 * The badges' pairs, black on each color, numbered by their at; the
 * marks' and the bar's, the color on the terminal's own background;
 * the band's, the terminal's own text on color 8, its bright black,
 * where there is one. -1 is the terminal's own color, which keeps the
 * TUI in the person's scheme; a curses without it gets white on black.
 */
static void
colors(void)
{
	static const short bg[TV_A_N] = {
		[TV_A_GREEN] = COLOR_GREEN, [TV_A_BLUE] = COLOR_BLUE,
		[TV_A_CYAN] = COLOR_CYAN, [TV_A_YELLOW] = COLOR_YELLOW,
		[TV_A_SLATE] = 8, [TV_A_RED] = COLOR_RED,
		[TV_A_WHITE] = COLOR_WHITE, [TV_A_MAGENTA] = COLOR_MAGENTA,
		[TV_A_FG_GREEN] = COLOR_GREEN,
		[TV_A_FG_MAGENTA] = COLOR_MAGENTA, [TV_A_FG_BLUE] = COLOR_BLUE,
		[TV_A_FG_YELLOW] = COLOR_YELLOW
	};
	short fg = -1, back = -1;
	int at;

	if (!has_colors() || start_color() != OK)
		return;
	if (use_default_colors() != OK) {
		fg = COLOR_WHITE;
		back = COLOR_BLACK;
	}
	for (at = TV_A_GREEN; at < TV_A_FG_GREEN; at++)
		(void) init_pair((short)at, COLOR_BLACK, bg[at] < COLORS ?
		    bg[at] : COLOR_WHITE);
	for (; at < TV_A_N; at++)
		(void) init_pair((short)at, bg[at], back);
	colored = 1;
	if (COLORS > 8) {
		(void) init_pair(TV_A_BAND, fg, 8);
		banded = 1;
	}
}

int
tv_screen_start(int *ascii, char *err, size_t len)
{
	static const int fatal[] = { SIGINT, SIGQUIT, SIGTERM, SIGHUP,
		SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGFPE };
	static const char *const kinds[] = { "xterm", "screen", "tmux",
		"rxvt" };
	char *t = getenv("TERM"), *s;
	struct sigaction sa;
	struct winsize ws;
	size_t i;

	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
		(void) snprintf(err, len, "not a terminal");
		return (-1);
	}
	if (t == NULL || *t == '\0') {
		(void) snprintf(err, len, "no TERM");
		return (-1);
	}
	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 &&
	    ws.ws_row > 0 && tv_small(ws.ws_col, ws.ws_row, err, len) != 0)
		return (-1);
	if (tcgetattr(STDIN_FILENO, &tio) != 0) {
		(void) snprintf(err, len, "the terminal's settings: %s",
		    strerror(errno));
		return (-1);
	}
	saved = 1;
	(void) memset(&sa, 0, sizeof (sa));
	(void) sigemptyset(&sa.sa_mask);
	for (i = 0; i < sizeof (fatal) / sizeof (fatal[0]); i++)
		(void) sigaddset(&sa.sa_mask, fatal[i]);
	sa.sa_handler = onsig;
	for (i = 0; i < sizeof (fatal) / sizeof (fatal[0]); i++)
		(void) sigaction(fatal[i], &sa, NULL);
	(void) atexit(atend);
	(void) setlocale(LC_CTYPE, "");
	*ascii = strcmp(nl_langinfo(CODESET), "UTF-8") != 0;
	/* newterm, not initscr, which prints and exits where it fails */
	if ((sp = newterm(t, stdout, stdin)) == NULL) {
		restore();
		(void) snprintf(err, len, "%s: no such terminal", t);
		return (-1);
	}
	up = 1;
	/*
	 * An xterm kind whose entry has no alternate screen, as FreeBSD's
	 * termcap gives xterm, switched to it by hand, the flag before
	 * the write; a terminal with none at all keeps the last screen in
	 * its scrollback, and the end moves what follows under it
	 */
	s = tigetstr("smcup");
	scrolled = s == NULL || s == (char *)-1;
	enter = scrolled ? NULL : s;
	for (i = 0; scrolled && i < sizeof (kinds) / sizeof (kinds[0]); i++) {
		if (strncmp(t, kinds[i], strlen(kinds[i])) != 0)
			continue;
		alt = 1;
		scrolled = 0;
		enter = ALT_ON;
		(void) write(STDOUT_FILENO, ALT_ON, sizeof (ALT_ON) - 1);
	}
	(void) cbreak();
	(void) noecho();
	(void) nonl();
	(void) keypad(stdscr, TRUE);
	/* a lone esc answered as the picker answers it */
	(void) set_escdelay(60);
	(void) curs_set(0);
	colors();
	return (0);
}

void
tv_screen_end(void)
{
	/* endwin first, so that its last bytes land on the TUI's screen */
	if (!restored) {
		restored = 1;
		if (up) {
			up = 0;
			(void) endwin();
		}
	}
	restore();
	(void) delscreen(sp);
	if (scrolled)
		(void) fputc('\n', stderr);
}

void
tv_screen_back(void)
{
	/* putp writes through stdio, curses through its own buffer */
	if (enter != NULL) {
		(void) putp(enter);
		(void) fflush(stdout);
	}
	(void) endwin();
}

void
tv_screen_size(int *w, int *h)
{
	getmaxyx(stdscr, *h, *w);
}

/*
 * What AT is drawn in on this terminal, into the cell CC with CH: a
 * badge reversed and bold where there are no colors, a mark and the
 * bar bold.
 */
static void
cell(cchar_t *cc, uint32_t ch, int at)
{
	wchar_t w[2] = { (wchar_t)ch, L'\0' };
	attr_t a = A_NORMAL;
	short pair = 0;

	if (at == TV_A_BAR || (at == TV_A_BAND && !banded))
		a = A_REVERSE;
	else if (at != TV_A_TEXT && colored)
		pair = (short)at;
	else if (at >= TV_A_FG_GREEN)
		a = A_BOLD;
	else if (at != TV_A_TEXT)
		a = A_REVERSE | A_BOLD;
	(void) setcchar(cc, w, a, pair, NULL);
}

void
tv_screen_show(const struct tv_grid *g)
{
	const struct tv_cell *c = g->g_c;
	cchar_t cc;
	int r, i;

	for (r = 0; r < g->g_h; r++) {
		for (i = 0; i < g->g_w; i++, c++) {
			cell(&cc, c->c_ch, c->c_at);
			(void) mvadd_wch(r, i, &cc);
		}
	}
	(void) refresh();
}

int
tv_screen_key(int ms)
{
	struct pollfd p = { STDIN_FILENO, POLLIN, 0 };
	int k;

	timeout(ms);
	switch (k = getch()) {
	case ERR:
		/* the clock, or the terminal hung up: answered as q */
		return (poll(&p, 1, 0) == 1 && (p.revents & POLLHUP) != 0 ?
		    'q' : TV_K_NONE);
	case KEY_RESIZE:
		return (TV_K_NONE);
	case KEY_UP:
		return (TV_K_UP);
	case KEY_DOWN:
		return (TV_K_DOWN);
	case KEY_ENTER:
	case '\r':
	case '\n':
		return (TV_K_ENTER);
	case '\033':
		return (TV_K_ESC);
	case KEY_BACKSPACE:
	case '\b':
	case 0x7f:
		return (TV_K_BACK);
	}
	return (k);
}
