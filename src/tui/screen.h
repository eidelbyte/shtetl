/*
 * The terminal, as screen.c handles it: the one part of the TUI that
 * knows one, and the part the mac's tests leave to the box.
 */

#ifndef	SH_TUI_SCREEN_H
#define	SH_TUI_SCREEN_H

#include <stddef.h>

#include "tui/tui.h"

/*
 * curses started on the terminal, the alternate screen taken, the
 * terminal put back on every way out from here on, and *ASCII 1 where
 * the person's locale is not UTF-8: 0; or -1, ERR saying why, the
 * terminal as it was found and never written to.
 */
int tv_screen_start(int *ascii, char *err, size_t len);
/* curses ended and the terminal put back as it was found. */
void tv_screen_end(void);
/*
 * The terminal taken back from a program that had it, the picker,
 * which leaves it on the normal screen below its last lines: the
 * alternate screen entered again and curses left as for a shell, so
 * that the cursor is kept below those lines and the next show comes
 * back as from a shell and draws it whole.
 */
void tv_screen_back(void);
/* The window's size now. */
void tv_screen_size(int *w, int *h);
/* G drawn on the screen. */
void tv_screen_show(const struct tv_grid *g);
/*
 * The next key, waiting MS milliseconds at most: an ASCII key, TV_K_UP,
 * TV_K_DOWN, TV_K_ENTER, TV_K_ESC, or TV_K_NONE where none came, or the
 * window was resized.
 */
int tv_screen_key(int ms);

#endif	/* SH_TUI_SCREEN_H */
