/* This file is in the public domain. */

/*
 * Visual line mode.  The buffer wraps its long lines at the blanks
 * between words, and the keys that work on a line work on a row of
 * the screen instead, moving up and down among them: a paragraph of
 * prose is one line of the file and edits like the lines it is shown
 * as.  Enable per file type in
 * ~/.mg with, e.g.:
 *
 *	auto-execute *.md visual-line-mode
 */

#include <limits.h>
#include <signal.h>
#include <stdio.h>

#include "def.h"

/*
 * Go to the beginning of the row dot is on.
 */
int
visbol(int f, int n)
{
	if (n == 0)
		return (TRUE);

	curwp->w_doto = rowstart(curwp->w_dotp, curwp, curwp->w_doto);
	return (TRUE);
}

/*
 * Go to the end of the row dot is on: its last character, as dot
 * past that is drawn on the next row.
 */
int
viseol(int f, int n)
{
	struct line	*lp = curwp->w_dotp;

	if (n == 0)
		return (TRUE);

	curwp->w_doto = rowbyte(lp, curwp,
	    rowstart(lp, curwp, curwp->w_doto), INT_MAX);
	return (TRUE);
}

/*
 * Kill to the end of the row dot is on, with the blank it ends in.
 * On the last row of a line, and with an argument, this is kill-line.
 */
int
viskill(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	int	 end;

	end = rowend(lp, curwp, rowstart(lp, curwp, curwp->w_doto));
	if ((f & FFARG) || end == llength(lp))
		return (killline(f, n));

	/* clear kill buffer if last wasn't a kill */
	if ((lastflag & CFKILL) == 0)
		kdelete();
	thisflag |= CFKILL;
	return (ldelete(end - curwp->w_doto, KFORW));
}

/* The column of its row that dot aims for when moved up or down. */
static int	 visgoal;

/*
 * Move down by rows of the screen: to the next row of a line that
 * continues, then on to the line below.  The last command controls
 * how the goal column is set, as in next-line, with a flag of its
 * own since that goal is a column of the line.
 */
int
visforw(int f, int n)
{
	struct line	*lp = curwp->w_dotp, *next;
	int	 end, skip, start;

	if (n < 0)
		return (visback(f | FFRAND, -n));
	if (lp == curbp->b_headp) {
		if (!(f & FFRAND))
			(void)dobeep_msg("End of buffer");
		return (TRUE);
	}
	start = rowstart(lp, curwp, curwp->w_doto);
	if ((lastflag & CFVISCN) == 0)
		visgoal = rowcol(lp, curwp, start, curwp->w_doto);
	thisflag |= CFVISCN;
	while (n-- > 0) {
		if ((end = rowend(lp, curwp, start)) < llength(lp)) {
			start = end;
			continue;
		}
		/* over the lines folded away under this one */
		for (next = lforw(lp), skip = 1; lhidden(next);
		    next = lforw(next))
			skip++;
		if (next == curbp->b_headp) {
			curwp->w_dotp = lp;
			curwp->w_doto = llength(lp);
			curwp->w_rflag |= WFMOVE;
			if (!(f & FFRAND))
				(void)dobeep_msg("End of buffer");
			return (TRUE);
		}
		lp = next;
		start = 0;
		curwp->w_dotline += skip;
	}
	curwp->w_dotp = lp;
	curwp->w_doto = rowbyte(lp, curwp, start, visgoal);
	curwp->w_rflag |= WFMOVE;
	return (TRUE);
}

/*
 * Move up by rows of the screen, the other way of visforw().
 */
int
visback(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	int	 start;

	if (n < 0)
		return (visforw(f | FFRAND, -n));
	start = rowstart(lp, curwp, curwp->w_doto);
	if ((lastflag & CFVISCN) == 0)
		visgoal = rowcol(lp, curwp, start, curwp->w_doto);
	thisflag |= CFVISCN;
	while (n-- > 0) {
		if (start > 0) {
			start = rowstart(lp, curwp, start - 1);
			continue;
		}
		if (lback(lp) == curbp->b_headp) {
			if (!(f & FFRAND))
				(void)dobeep_msg("Beginning of buffer");
			break;
		}
		do {
			lp = lback(lp);
			curwp->w_dotline--;
		} while (lhidden(lp) && lback(lp) != curbp->b_headp);
		start = rowstart(lp, curwp, llength(lp));
	}
	curwp->w_dotp = lp;
	curwp->w_doto = rowbyte(lp, curwp, start, visgoal);
	curwp->w_rflag |= WFMOVE;
	return (TRUE);
}

/*
 * What a key bound to funct runs in the current buffer: in visual
 * line mode the commands for a line give way to the ones for a row.
 * That covers every key they are on, the arrow keys with them.
 */
PF
visualremap(PF funct)
{
	if (!buf_hasmode(curbp, "visual-line"))
		return (funct);
	if (funct == gotobol)
		return (visbol);
	if (funct == gotoeol)
		return (viseol);
	if (funct == killline)
		return (viskill);
	if (funct == forwline)
		return (visforw);
	if (funct == backline)
		return (visback);
	return (funct);
}
