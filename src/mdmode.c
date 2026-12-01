/* This file is in the public domain. */

/*
 * Markdown mode.  Tags the buffer so that syntax highlighting picks
 * the markdown rules.  M-q in a table aligns its columns, and fills
 * the paragraph anywhere else.  Enabled automatically for *.md files.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

#define MD_MAXCOL	64	/* columns of a table */
#define MD_LEFT		1	/* colon to the left in the delimiter row */
#define MD_RIGHT	2	/* and to the right; both center */

struct mdcell {
	int	 beg;		/* offset past the pipe that opens it */
	int	 off;		/* offset of its text, blanks trimmed */
	int	 len;		/* bytes of text */
};

static int	 md_fill(int, int);

static PF mdmode_q[] = {
	md_fill,	/* M-q */
};

static struct KEYMAPE (1) mdmode_metamap = {
	1,
	1,
	rescan,
	{
		{ 'q', 'q', mdmode_q, NULL }
	}
};

static PF mdmode_esc[] = {
	NULL,		/* ^[ */
};

static struct KEYMAPE (1) mdmodemap = {
	1,
	1,
	rescan,
	{
		{ CCHR('['), CCHR('['), mdmode_esc,
		    (KEYMAP *)&mdmode_metamap }
	}
};

/*
 * A table row starts with a pipe, after the indent, outside a code
 * block.
 */
static int
md_tablerow(struct line *lp)
{
	int	 i;

	(void)lineindent(lp, &i);
	return (i < llength(lp) && lgetc(lp, i) == '|' &&
	    syn_class(curbp, lp, i) != SYN_STRING);
}

/*
 * Split a table row at its pipes, a \| is text.  Returns the number
 * of cells, or -1 when there are more than MD_MAXCOL.
 */
static int
md_cells(const struct line *lp, struct mdcell *cell)
{
	int	 beg, c, e, i, n = 0, o, len = llength(lp);

	for (i = 0; i < len && lgetc(lp, i) != '|'; i++)
		;
	for (beg = ++i; ; i++) {
		if (i < len && (c = lgetc(lp, i)) != '|') {
			if (c == '\\')
				i++;
			continue;
		}
		e = i < len ? i : len;
		for (o = beg; o < e && isblank(lgetc(lp, o)); o++)
			;
		/* blanks after the last pipe are no cell */
		if (i >= len && o == e)
			break;
		if (n == MD_MAXCOL)
			return (-1);
		/* dot goes past the blank that leads an empty cell */
		if (o == e && beg < e)
			o = beg + 1;
		while (e > o && isblank(lgetc(lp, e - 1)))
			e--;
		cell[n].beg = beg;
		cell[n].off = o;
		cell[n].len = e - o;
		n++;
		if (i >= len)
			break;
		beg = i + 1;
	}
	return (n);
}

/*
 * The alignment a cell of the delimiter row asks for, or -1 when
 * the cell is not one of that row: dashes, with a colon at either
 * end.
 */
static int
md_align(const struct line *lp, const struct mdcell *cp)
{
	int	 a = 0, i = cp->off, end = cp->off + cp->len;

	if (i < end && lgetc(lp, i) == ':') {
		a |= MD_LEFT;
		i++;
	}
	if (i < end && lgetc(lp, end - 1) == ':') {
		a |= MD_RIGHT;
		end--;
	}
	if (i >= end)
		return (-1);
	for (; i < end; i++)
		if (lgetc(lp, i) != '-')
			return (-1);
	return (a);
}

/*
 * Write the delimiter row of the aligned table to buf.  Returns the
 * bytes written.
 */
static int
md_delim(const int *width, const int *align, int ncol, char *buf)
{
	char	*p = buf;
	int	 i;

	*p++ = '|';
	for (i = 0; i < ncol; i++) {
		*p++ = (align[i] & MD_LEFT) ? ':' : '-';
		memset(p, '-', width[i]);
		p += width[i];
		*p++ = (align[i] & MD_RIGHT) ? ':' : '-';
		*p++ = '|';
	}
	return (p - buf);
}

/*
 * Write the row lp as it stands in the aligned table to buf.
 * Returns the bytes written.
 */
static int
md_row(const struct line *lp, const struct mdcell *cell, int n,
    const int *width, const int *align, int ncol, char *buf)
{
	const char	*s;
	char	*p = buf;
	int	 i, l, lpad, pad;

	*p++ = '|';
	for (i = 0; i < ncol; i++) {
		s = "";
		l = 0;
		if (i < n) {
			s = ltext(lp) + cell[i].off;
			l = cell[i].len;
		}
		pad = width[i] - bufcols(s, l);
		lpad = align[i] == MD_RIGHT ? pad :
		    align[i] == (MD_LEFT | MD_RIGHT) ? pad / 2 : 0;
		*p++ = ' ';
		memset(p, ' ', lpad);
		p += lpad;
		memcpy(p, s, l);
		p += l;
		memset(p, ' ', pad - lpad);
		p += pad - lpad;
		*p++ = ' ';
		*p++ = '|';
	}
	return (p - buf);
}

/*
 * Align the table around dot: every column as wide as its widest
 * cell, the text to the side the delimiter row gives, and the table
 * at the indent of its first row.  Dot stays in its cell.
 */
static int
md_table(void)
{
	struct mdcell	 cell[MD_MAXCOL];
	struct line	*above, *lp;
	char	*buf;
	int	 align[MD_MAXCOL] = { 0 }, width[MD_MAXCOL];
	int	 bon, dcell = -1, delim = 0, doff = 0, doto, drow = 0;
	int	 i, indent, len, maxlen = 0, n, ncol = 0, nrow, s = TRUE, w;

	for (lp = curwp->w_dotp; lback(lp) != curbp->b_headp &&
	    md_tablerow(lback(lp)); lp = lback(lp))
		drow++;
	above = lback(lp);
	(void)lineindent(lp, &indent);

	for (i = 0; i < MD_MAXCOL; i++)
		width[i] = 1;
	for (nrow = 0; lp != curbp->b_headp && md_tablerow(lp);
	    lp = lforw(lp), nrow++) {
		if ((n = md_cells(lp, cell)) < 0)
			return (dobeep_msg("Too many columns in table"));
		if (n > ncol)
			ncol = n;
		if (llength(lp) > maxlen)
			maxlen = llength(lp);
		if (lp == curwp->w_dotp) {
			for (i = 0; i < n && curwp->w_doto >= cell[i].beg; i++)
				;
			if ((dcell = i - 1) >= 0) {
				doff = curwp->w_doto - cell[dcell].off;
				if (doff < 0)
					doff = 0;
			}
		}
		/* the delimiter row is the one under the header */
		if (nrow == 1 && n > 0) {
			for (i = 0; i < n && (align[i] = md_align(lp,
			    &cell[i])) >= 0; i++)
				;
			if (i == n) {
				delim = 1;
				continue;
			}
			memset(align, 0, sizeof(align));
		}
		for (i = 0; i < n; i++) {
			w = bufcols(ltext(lp) + cell[i].off, cell[i].len);
			if (w > width[i])
				width[i] = w;
		}
	}
	if (ncol == 0)
		return (TRUE);

	len = indent + maxlen + 2;
	for (i = 0; i < ncol; i++)
		len += width[i] + 3;
	if ((buf = malloc(len)) == NULL)
		return (dobeep_msg("Out of memory"));
	memcpy(buf, ltext(lforw(above)), indent);

	bon = undo_boundary_enable(FFRAND, 0);
	doto = curwp->w_doto;
	curwp->w_dotp = lforw(above);
	for (i = 0; i < nrow; i++) {
		lp = curwp->w_dotp;
		n = md_cells(lp, cell);
		if (delim && i == 1)
			len = md_delim(width, align, ncol, buf + indent);
		else
			len = md_row(lp, cell, n, width, align, ncol,
			    buf + indent);
		len += indent;
		if (len != llength(lp) || memcmp(buf, ltext(lp), len) != 0) {
			curwp->w_doto = 0;
			if (ldelete((RSIZE)llength(lp), KNONE) != TRUE ||
			    insbytes(buf, len) != TRUE) {
				s = FALSE;
				break;
			}
		}
		curwp->w_dotp = lforw(curwp->w_dotp);
	}
	free(buf);
	undo_boundary_enable(FFRAND, bon);

	for (lp = lforw(above), i = 0; i < drow; i++)
		lp = lforw(lp);
	curwp->w_dotp = lp;
	n = md_cells(lp, cell);
	if (dcell >= 0 && dcell < n)
		doto = cell[dcell].off +
		    (doff < cell[dcell].len ? doff : cell[dcell].len);
	curwp->w_doto = doto < llength(lp) ? doto : llength(lp);
	curwp->w_rflag |= WFMOVE;
	return (s);
}

/*
 * Align the table dot is in, or fill the paragraph around it.
 */
static int
md_fill(int f, int n)
{
	if (md_tablerow(curwp->w_dotp))
		return (md_table());
	return (fillpara(f, n));
}

static int
mdmode(int f, int n)
{
	return (changemode(f, n, "markdown"));
}

void
mdmode_init(void)
{
	funmap_add(mdmode, "markdown-mode", 0);
	funmap_add(md_fill, "markdown-fill-paragraph", 0);
	maps_add((KEYMAP *)&mdmodemap, "markdown");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.md", "markdown-mode");
	(void)add_autoexec("*.markdown", "markdown-mode");
#endif
}
