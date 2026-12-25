/*
 * The grid: a page as cells, before any terminal sees it.
 */

#include <stdio.h>
#include <stdlib.h>

#include "core/mem.h"
#include "tui/tui.h"

void
tv_grid_init(struct tv_grid *g, int w, int h)
{
	int i;

	g->g_w = w;
	g->g_h = h;
	g->g_c = sh_calloc((size_t)w * (size_t)h, sizeof (*g->g_c));
	for (i = 0; i < w * h; i++)
		g->g_c[i].c_ch = ' ';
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
		for (i = 0; i < end; i++)
			(void) fputc((int)c[i].c_ch, f);
		(void) fputc('\n', f);
	}
	(void) fclose(f);
	return (buf);
}
