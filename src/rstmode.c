/* This file is in the public domain. */

/*
 * reStructuredText mode.  Tags the buffer so that syntax
 * highlighting picks the rst rules.  C-c C-n and C-c C-p move by
 * section title, C-c C-t lists the titles, and C-c = makes the
 * adornment of a title as long as the title is.  Enabled
 * automatically for *.rst files.
 */

#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static int	 rst_adjust(int, int);
static int	 rst_nexthead(int, int);
static int	 rst_prevhead(int, int);
static int	 rst_toc(int, int);

static PF rstmode_cnp[] = {
	rst_nexthead,	/* C-c C-n */
	rescan,		/* C-c C-o */
	rst_prevhead,	/* C-c C-p */
};

static PF rstmode_ct[] = {
	rst_toc,	/* C-c C-t */
};

static PF rstmode_eq[] = {
	rst_adjust,	/* C-c = */
};

static struct KEYMAPE (3) rstmode_cmap = {
	3,
	3,
	rescan,
	{
		{ CCHR('N'), CCHR('P'), rstmode_cnp, NULL },
		{ CCHR('T'), CCHR('T'), rstmode_ct, NULL },
		{ '=', '=', rstmode_eq, NULL }
	}
};

static PF rstmode_cc[] = {
	NULL,		/* ^C */
};

static struct KEYMAPE (1) rstmodemap = {
	1,
	1,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), rstmode_cc, (KEYMAP *)&rstmode_cmap }
	}
};

/*
 * The character a line of section adornment is made of, when lp is
 * such a line, or 0: the row of = or - under a title, or over it.
 */
int
rst_adornment(const struct line *lp)
{
	int	 c, i, len = llength(lp);

	if (len < 2 || (c = lgetc(lp, 0)) == '\0' ||
	    strchr("=-~^\"'`#*+_", c) == NULL)
		return (0);
	for (i = 1; i < len && lgetc(lp, i) == c; i++)
		;
	return (i == len ? c : 0);
}

/*
 * True when the title on lp has a row of c over it as well: one
 * that is not the row under the title before.
 */
static int
rst_overline(const struct line *lp, int c)
{
	const struct line	*up = lback(lp);

	return (rst_adornment(up) == c && llength(lback(up)) == 0);
}

/*
 * The style of the title on lp, or 0, for outline_heads(): the
 * character of the adornment under it, and whether there is one over
 * it as well.  rst_heads() turns the styles into levels.
 */
static int
rst_style(const struct line *lp, int marked)
{
	int	 c;

	if (!marked || rst_adornment(lp) ||
	    (c = rst_adornment(lforw(lp))) == 0)
		return (0);
	return (c | (rst_overline(lp, c) ? 0x100 : 0));
}

/*
 * The titles of the buffer.  A style has the level of the order in
 * which the styles first appear.
 */
static int
rst_heads(struct outline **headp)
{
	struct outline	*head;
	int	 i, j, n, nstyle = 0, style[32];

	if ((n = outline_heads(&head, rst_style)) < 0)
		return (n);
	for (i = 0; i < n; i++) {
		for (j = 0; j < nstyle && style[j] != head[i].level; j++)
			;
		if (j == nstyle && nstyle < (int)NELEMS(style))
			style[nstyle++] = head[i].level;
		head[i].level = j + 1;
	}
	*headp = head;
	return (n);
}

static int
rst_nexthead(int f, int n)
{
	return (outline_go(n, rst_heads));
}

static int
rst_prevhead(int f, int n)
{
	return (outline_go(-n, rst_heads));
}

static int
rst_toc(int f, int n)
{
	return (outline_list(rst_heads));
}

/* Make the adornment on the line of dot w characters long. */
static int
rst_setrow(int c, int w)
{
	int	 s = TRUE;

	curwp->w_doto = 0;
	if (llength(curwp->w_dotp) > 0)
		s = ldelete(llength(curwp->w_dotp), KNONE);
	if (s == TRUE)
		s = linsert(w, c);
	return (s);
}

/*
 * Make the adornment of the title dot is on, or under, as long as
 * the title.  A line of text without one gets a row of the
 * character of the title before it, or of = for the first.
 */
static int
rst_adjust(int f, int n)
{
	struct line	*lp = curwp->w_dotp, *title;
	int	 bon, c, line = curwp->w_dotline, o = curwp->w_doto, s, w;

	if ((s = editable()) != TRUE)
		return (s);
	/* from the row under a title, or over it, to the title */
	title = lp;
	if (rst_adornment(lp) && lback(lp) != curbp->b_headp &&
	    llength(lback(lp)) > 0 && !rst_adornment(lback(lp)))
		title = lback(lp);
	else if (rst_adornment(lp) && lforw(lp) != curbp->b_headp)
		title = lforw(lp);
	if (llength(title) == 0 || rst_adornment(title))
		return (dobeep_msg("No title here"));
	w = linecols(title, curbp->b_tabw);

	bon = undo_boundary_enable(FFRAND, 0);
	curwp->w_dotp = title;
	if ((c = rst_adornment(lforw(title))) != 0 &&
	    lforw(title) != curbp->b_headp) {
		curwp->w_dotp = lforw(title);
		s = rst_setrow(c, w);
	} else {
		/* a new row, like that of the title before this one */
		for (lp = lback(title), c = '='; lp != curbp->b_headp;
		    lp = lback(lp))
			if (rst_adornment(lp) && lback(lp) != curbp->b_headp &&
			    llength(lback(lp)) > 0) {
				c = rst_adornment(lp);
				break;
			}
		curwp->w_doto = llength(title);
		if ((s = lnewline()) == TRUE)
			s = rst_setrow(c, w);
	}
	/* and the row over the title, when it has one */
	if (s == TRUE && lback(title) != curbp->b_headp &&
	    rst_overline(title, c)) {
		curwp->w_dotp = lback(title);
		s = rst_setrow(c, w);
	}
	undo_boundary_enable(FFRAND, bon);

	/* back to where dot was, on its line */
	(void)setlineno(line);
	curwp->w_doto = o > llength(curwp->w_dotp) ?
	    llength(curwp->w_dotp) : o;
	curwp->w_rflag |= WFFULL;
	return (s);
}

static int
rstmode(int f, int n)
{
	return (changemode(f, n, "rst"));
}

void
rstmode_init(void)
{
	funmap_add(rstmode, "rst-mode", 0);
	funmap_add(rst_adjust, "rst-adjust", 0);
	funmap_add(rst_nexthead, "rst-forward-section", 0);
	funmap_add(rst_prevhead, "rst-backward-section", 0);
	funmap_add(rst_toc, "rst-toc", 0);
	maps_add((KEYMAP *)&rstmodemap, "rst");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.rst", "rst-mode");
	(void)add_autoexec("*.rest", "rst-mode");
#endif
}
