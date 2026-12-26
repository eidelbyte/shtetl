/*
 * The grid: a page as cells, before any terminal sees it.
 */

#include <stdio.h>
#include <stdlib.h>

#include "core/mem.h"
#include "tui/tui.h"

void
tv_grid_init(struct tv_grid *g, int w, int h, int ascii)
{
	int i;

	g->g_w = w;
	g->g_h = h;
	g->g_ascii = ascii;
	g->g_c = sh_calloc((size_t)w * (size_t)h, sizeof (*g->g_c));
	for (i = 0; i < w * h; i++)
		g->g_c[i].c_ch = ' ';
}

int
tv_grid_row(struct tv_grid *g)
{
	struct tv_cell *c;
	int i;

	g->g_c = sh_realloc(g->g_c, (size_t)g->g_w * (size_t)(g->g_h + 1) *
	    sizeof (*g->g_c));
	for (i = 0, c = &g->g_c[g->g_h * g->g_w]; i < g->g_w; i++) {
		c[i].c_ch = ' ';
		c[i].c_at = TV_A_TEXT;
	}
	return (g->g_h++);
}

void
tv_grid_free(struct tv_grid *g)
{
	free(g->g_c);
	g->g_c = NULL;
}

int
tv_put(struct tv_grid *g, int row, int col, int at, const char *s)
{
	struct tv_cell *c;

	for (; *s != '\0' && col < g->g_w; s++, col++) {
		c = &g->g_c[row * g->g_w + col];
		c->c_ch = *s >= ' ' && *s <= '~' ? (unsigned char)*s : '?';
		c->c_at = (unsigned char)at;
	}
	return (col);
}

void
tv_putc(struct tv_grid *g, int row, int col, int at, uint32_t ch)
{
	struct tv_cell *c;

	if (col >= g->g_w)
		return;
	if (g->g_ascii)
		ch = ch == TV_CH_EIGHTHS(8) ? '#' : ch == TV_CH_LINE ? '-' :
		    ch == TV_CH_BAR || ch == TV_CH_TEE ? '|' :
		    ch == TV_CH_ELBOW ? '`' : ch == TV_CH_ARROW ? '>' :
		    ch == TV_CH_DIAMOND ? '*' : '.';
	c = &g->g_c[row * g->g_w + col];
	c->c_ch = ch;
	c->c_at = (unsigned char)at;
}

void
tv_row_at(struct tv_grid *g, int row, int at)
{
	struct tv_cell *c = &g->g_c[row * g->g_w];
	int i;

	for (i = 0; i < g->g_w; i++) {
		if (c[i].c_at == TV_A_TEXT)
			c[i].c_at = (unsigned char)at;
	}
}

char *
tv_grid_text(const struct tv_grid *g)
{
	const struct tv_cell *c;
	char *buf = NULL;
	size_t len = 0;
	int r, i, end;
	FILE *f;

	f = sh_memstream(&buf, &len);
	for (r = 0; r < g->g_h; r++) {
		c = &g->g_c[r * g->g_w];
		for (end = g->g_w; end > 0 && c[end - 1].c_ch == ' '; end--)
			;
		/* ASCII, and the blocks, lines and arrow, U+2192 on: 3 bytes */
		for (i = 0; i < end; i++) {
			if (c[i].c_ch < 0x80) {
				(void) fputc((int)c[i].c_ch, f);
				continue;
			}
			(void) fputc(0xe0 | (int)(c[i].c_ch >> 12), f);
			(void) fputc(0x80 | (int)((c[i].c_ch >> 6) & 0x3f), f);
			(void) fputc(0x80 | (int)(c[i].c_ch & 0x3f), f);
		}
		(void) fputc('\n', f);
	}
	(void) fclose(f);
	return (buf);
}
