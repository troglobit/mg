/* This file is in the public domain. */

/*
 * Markdown mode.  Tags the buffer so that syntax highlighting picks
 * the markdown rules.  M-q in a table aligns its columns, and fills
 * the paragraph anywhere else.  M-RET starts a new list item.  Enabled
 * automatically for *.md files.
 */

#include <ctype.h>
#include <limits.h>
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
static int	 md_item(int, int);
static int	 md_nexthead(int, int);
static int	 md_prevhead(int, int);
static int	 md_outline(int, int);
static int	 md_checkbox(int, int);
static int	md_fold(int, int);
static int	md_foldall(int, int);

static PF mdmode_cnp[] = {
	md_nexthead,	/* C-c C-n */
	rescan,		/* C-c C-o */
	md_prevhead,	/* C-c C-p */
};

static PF mdmode_ct[] = {
	md_outline,	/* C-c C-t */
};

static PF mdmode_cx[] = {
	md_checkbox,	/* C-c C-x */
};

static PF mdmode_ca[] = {
	md_foldall,	/* C-c C-a */
};

static PF mdmode_cf[] = {
	md_fold,	/* C-c C-f */
};

static struct KEYMAPE (5) mdmode_cmap = {
	5,
	5,
	rescan,
	{
		{ CCHR('A'), CCHR('A'), mdmode_ca, NULL },
		{ CCHR('F'), CCHR('F'), mdmode_cf, NULL },
		{ CCHR('N'), CCHR('P'), mdmode_cnp, NULL },
		{ CCHR('T'), CCHR('T'), mdmode_ct, NULL },
		{ CCHR('X'), CCHR('X'), mdmode_cx, NULL }
	}
};

static PF mdmode_cc[] = {
	NULL,		/* ^C */
};

static PF mdmode_ret[] = {
	md_item,	/* M-RET */
};

static PF mdmode_q[] = {
	md_fill,	/* M-q */
};

static struct KEYMAPE (2) mdmode_metamap = {
	2,
	2,
	rescan,
	{
		{ CCHR('M'), CCHR('M'), mdmode_ret, NULL },
		{ 'q', 'q', mdmode_q, NULL }
	}
};

static PF mdmode_esc[] = {
	NULL,		/* ^[ */
};

static struct KEYMAPE (2) mdmodemap = {
	2,
	2,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), mdmode_cc,
		    (KEYMAP *)&mdmode_cmap },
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

/*
 * The marker for the list item after the one lp starts: its indent,
 * then the same -, + or *, or the number counted up, and the blanks
 * that follow.  Returns the length, zero when lp starts no item, and
 * in endp where the text of the item on lp starts.
 */
static int
md_next(const struct line *lp, char *buf, size_t size, int *endp)
{
	int	 i, j, k, len = llength(lp), num = 0;
	size_t	 n;

	for (i = 0; i < len && (lgetc(lp, i) == ' ' || lgetc(lp, i) == '\t');
	    i++)
		;
	/* room for ten digits, the delimiter and four blanks */
	if (i >= len || (size_t)i + 16 > size)
		return (0);
	memcpy(buf, ltext(lp), i);
	n = j = i;
	if (lgetc(lp, j) == '-' || lgetc(lp, j) == '+' || lgetc(lp, j) == '*')
		buf[n++] = lgetc(lp, j++);
	else {
		for (; j < len && j - i < 9 && isdigit(lgetc(lp, j)); j++)
			num = num * 10 + lgetc(lp, j) - '0';
		if (j == i || j >= len ||
		    (lgetc(lp, j) != '.' && lgetc(lp, j) != ')'))
			return (0);
		n += snprintf(buf + n, size - n, "%d%c", num + 1,
		    lgetc(lp, j++));
	}
	if (j >= len || lgetc(lp, j) != ' ')
		return (0);
	for (k = 0; k < 4 && j < len && lgetc(lp, j) == ' '; k++, j++)
		buf[n++] = ' ';
	*endp = j;
	return (n);
}

/*
 * Start a new list item under the one dot is in, with the same indent
 * and marker.  The text after dot goes to the new item.  Outside a
 * list it starts one, on the line itself when that is blank.
 */
static int
md_item(int f, int n)
{
	struct line	*lp;
	char	 buf[128] = "- ";
	int	 bon, end = 0, i, len = 2, s, w = 0;

	if (n < 0)
		return (FALSE);
	for (lp = curwp->w_dotp; lp != curbp->b_headp; lp = lback(lp)) {
		if (blankline(lp))
			break;
		if ((w = md_next(lp, buf, sizeof(buf), &end)) > 0) {
			len = w;
			break;
		}
	}

	bon = undo_boundary_enable(FFRAND, 0);
	/* dot in the marker: the new item goes under the whole line */
	if (w > 0 && lp == curwp->w_dotp && curwp->w_doto <= end)
		curwp->w_doto = llength(lp);
	else
		(void)delwhite(FFRAND, 1);
	/* a blank line takes the marker itself */
	s = w == 0 && lp == curwp->w_dotp ? TRUE : enewline(FFRAND, 1);
	for (i = 0; s == TRUE && i < len; i++)
		s = linsert(1, buf[i]);
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

struct mdhead {
	struct line	*lp;
	int	 line;
	int	 level;
};

/* Whether lp is the row of = or - under a heading, no heading itself. */
static int
md_underrow(const struct line *lp)
{
	int	 c = lgetc(lp, 0), i;

	if (c != '=' && c != '-')
		return (FALSE);
	for (i = 1; i < llength(lp) && lgetc(lp, i) == c; i++)
		;
	return (i == llength(lp));
}

/*
 * The headings of the buffer, as the highlighting has them, so those
 * in code blocks are left out: the list through headp, to free, and
 * its length, or -1 when out of memory.
 */
static int
md_heads(struct mdhead **headp)
{
	const struct syntax	*sy = syntax_lookup(curbp);
	struct mdhead	*head = NULL, *newh;
	struct line	*lp;
	char	*attr = NULL, *newa;
	int	 attrsz = 0, i, is, line = 0, n = 0, size = 0, state = 0;

	for (lp = bfirstlp(curbp); lp != curbp->b_headp; lp = lforw(lp)) {
		line++;
		if (llength(lp) > attrsz) {
			if ((newa = realloc(attr, 2 * llength(lp))) == NULL)
				goto nomem;
			attr = newa;
			attrsz = 2 * llength(lp);
		}
		if (sy != NULL) {
			state = syn_parse(sy, lp, state, attr);
			is = llength(lp) > 0 && attr[0] == SYN_HEADING &&
			    !md_underrow(lp);
		} else
			is = llength(lp) > 1 && lgetc(lp, 0) == '#';
		if (!is)
			continue;
		if (n == size) {
			size = size ? 2 * size : 32;
			if ((newh = reallocarray(head, size,
			    sizeof(*head))) == NULL)
				goto nomem;
			head = newh;
		}
		head[n].lp = lp;
		head[n].line = line;
		for (i = 0; i < llength(lp) && isblank(lgetc(lp, i)); i++)
			;
		for (is = 0; i < llength(lp) && lgetc(lp, i) == '#'; i++)
			is++;
		if (is == 0)
			is = llength(lforw(lp)) > 0 &&
			    lgetc(lforw(lp), 0) == '=' ? 1 : 2;
		head[n++].level = is;
	}
	free(attr);
	*headp = head;
	return (n);
nomem:
	free(attr);
	free(head);
	(void)dobeep_msg("Out of memory");
	return (-1);
}

/* Go n headings on from dot, or back for a negative n. */
static int
md_gohead(int n)
{
	struct mdhead	*head;
	int	 i, j, nhead;

	if ((nhead = md_heads(&head)) < 0)
		return (FALSE);
	/* not to the headings folded away */
	for (i = j = 0; i < nhead; i++)
		if (!lhidden(head[i].lp))
			head[j++] = head[i];
	nhead = j;
	/* i: the first heading after dot, or the last one before it */
	for (i = 0; i < nhead && head[i].line <= curwp->w_dotline; i++)
		;
	if (n < 0)
		for (i--; i >= 0 && head[i].line >= curwp->w_dotline; i--)
			;
	i += n < 0 ? n + 1 : n - 1;
	if (n == 0 || i < 0 || i >= nhead) {
		free(head);
		return (dobeep_msg("No more headings"));
	}
	curwp->w_dotp = head[i].lp;
	curwp->w_doto = 0;
	curwp->w_dotline = head[i].line;
	curwp->w_rflag |= WFMOVE;
	free(head);
	return (TRUE);
}

static int
md_nexthead(int f, int n)
{
	return (md_gohead(n));
}

static int
md_prevhead(int f, int n)
{
	return (md_gohead(-n));
}

/* Where the section of heading i ends: the next one of its level. */
static struct line *
md_sectend(const struct mdhead *head, int nhead, int i, int level)
{
	for (i++; i < nhead && head[i].level > level; i++)
		;
	return (i < nhead ? head[i].lp : curbp->b_headp);
}

/*
 * Fold the section dot is in, with its subsections, under its
 * heading, or show it again when any of it is folded.
 */
static int
md_fold(int f, int n)
{
	struct mdhead	*head;
	struct line	*end;
	int	 i, nhead, s = TRUE;

	if ((nhead = md_heads(&head)) < 0)
		return (FALSE);
	for (i = nhead - 1; i >= 0 && head[i].line > curwp->w_dotline; i--)
		;
	if (i < 0)
		s = dobeep_msg("No heading");
	else {
		end = md_sectend(head, nhead, i, head[i].level);
		if (!foldrange(curbp, head[i].lp, end, FALSE) &&
		    !foldrange(curbp, head[i].lp, end, TRUE))
			s = dobeep_msg("Nothing to fold");
	}
	free(head);
	return (s);
}

/*
 * Fold every section, leaving the headings, or show them all when
 * one is folded.
 */
static int
md_foldall(int f, int n)
{
	struct mdhead	*head;
	int	 any = FALSE, i, nhead;

	if (foldrange(curbp, curbp->b_headp, curbp->b_headp, FALSE))
		return (TRUE);
	if ((nhead = md_heads(&head)) < 0)
		return (FALSE);
	for (i = 0; i < nhead; i++)
		if (foldrange(curbp, head[i].lp,
		    md_sectend(head, nhead, i, INT_MAX), TRUE))
			any = TRUE;
	free(head);
	return (any ? TRUE : dobeep_msg("Nothing to fold"));
}

/*
 * List the headings of the buffer in *outline*, as locations, so RET
 * on one goes to it and next-error steps through them.
 */
static int
md_outline(int f, int n)
{
	struct buffer	*bp;
	struct mdhead	*head;
	struct maps_s	*mode;
	int	 i, nhead;

	if (curbp->b_fname[0] == '\0')
		return (dobeep_msg("Buffer has no file"));
	if ((nhead = md_heads(&head)) <= 0)
		return (nhead == 0 ? dobeep_msg("No headings") : FALSE);
	if ((mode = name_mode("compile")) == NULL)
		mode = popmode("view");
	if ((bp = popbuffer("*outline*", mode)) == NULL) {
		free(head);
		return (FALSE);
	}
	/* the lines compile has before its output */
	addline(bp, "Headings");
	addline(bp, "");
	addline(bp, "");
	for (i = 0; i < nhead; i++)
		addlinef(bp, "%s:%d: %.*s", curbp->b_fname, head[i].line,
		    llength(head[i].lp), ltext(head[i].lp));
	addline(bp, "");
	free(head);
#ifdef ENABLE_COMPILE_GREP
	next_error_buf(bp);
#endif
	return (popselect(bp));
}

/* Tick the task list item on the line of dot, - [ ], or untick it. */
static int
md_checkbox(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	char	 marker[64];
	int	 c, i, o = curwp->w_doto, s;

	if (md_next(lp, marker, sizeof(marker), &i) == 0 ||
	    i + 2 >= llength(lp) || lgetc(lp, i) != '[' ||
	    lgetc(lp, i + 2) != ']' ||
	    strchr(" xX", c = lgetc(lp, i + 1)) == NULL)
		return (dobeep_msg("No task on this line"));
	if (curbp->b_flag & BFREADONLY)
		return (dobeep_msg("Buffer is read-only"));
	undo_boundary_enable(FFRAND, 0);
	curwp->w_doto = i + 1;
	if ((s = ldelete(1, KNONE)) == TRUE)
		s = linsert(1, c == ' ' ? 'x' : ' ');
	curwp->w_doto = o;
	undo_boundary_enable(FFRAND, 1);
	return (s);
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
	funmap_add(md_item, "markdown-insert-list-item", 0);
	funmap_add(md_nexthead, "markdown-next-heading", 0);
	funmap_add(md_prevhead, "markdown-previous-heading", 0);
	funmap_add(md_outline, "markdown-outline", 0);
	funmap_add(md_checkbox, "markdown-toggle-checkbox", 0);
	funmap_add(md_fold, "markdown-toggle-fold", 0);
	funmap_add(md_foldall, "markdown-fold-all", 0);
	maps_add((KEYMAP *)&mdmodemap, "markdown");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.md", "markdown-mode");
	(void)add_autoexec("*.markdown", "markdown-mode");
#endif
}
