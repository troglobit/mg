/* This file is in the public domain. */

/*
 * Visual line mode.  The buffer wraps its long lines at the blanks
 * between words, and the keys that work on a line work on a row of
 * the screen instead: a paragraph of prose is one line of the file
 * and edits like the lines it is shown as.  Enable per file type in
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
	return (funct);
}
