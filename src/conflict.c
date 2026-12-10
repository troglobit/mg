/* This file is in the public domain. */

/*
 * Merge conflicts, as git and diff3 leave them in a file:
 *
 *	<<<<<<< ours
 *	the upper text
 *	||||||| base, with diff3 only
 *	the text both come from
 *	=======
 *	the lower text
 *	>>>>>>> theirs
 *
 * The smerge commands go from one conflict to the next and keep a
 * part of the one dot is in.
 */

#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

#define MARKLEN	7

/*
 * The character of the conflict marker that lp is, '<', '|', '=' or
 * '>', else 0.
 */
int
conflict_marker(const struct line *lp)
{
	int	 c, i;

	if (llength(lp) < MARKLEN)
		return (0);
	c = lgetc(lp, 0);
	if (c != '<' && c != '|' && c != '=' && c != '>')
		return (0);
	for (i = 1; i < MARKLEN; i++)
		if (lgetc(lp, i) != c)
			return (0);
	if (llength(lp) > MARKLEN && (c == '=' || lgetc(lp, MARKLEN) != ' '))
		return (0);
	return (c);
}

/* Move dot to the start of lp, n lines from where it is. */
static void
conflict_goto(struct line *lp, int n)
{
	curwp->w_dotp = lp;
	curwp->w_doto = 0;
	curwp->w_dotline += n;
	curwp->w_rflag |= WFMOVE;
}

/* Go to the next conflict, or with dir -1 the one before dot. */
static int
conflict_move(int dir)
{
	struct line	*lp = curwp->w_dotp;
	int	 n = 0;

	do {
		lp = dir > 0 ? lforw(lp) : lback(lp);
		n += dir;
		if (lp == curbp->b_headp)
			return (dobeep_msg("No more conflicts"));
	} while (conflict_marker(lp) != '<');
	conflict_goto(lp, n);
	return (TRUE);
}

static int
smerge_next(int f, int n)
{
	return (conflict_move(1));
}

static int
smerge_prev(int f, int n)
{
	return (conflict_move(-1));
}

/*
 * At dot, drop n lines, or step over them to keep them.  A last line
 * without a newline loses only its text.
 */
static int
conflict_lines(int n, int keep)
{
	struct line	*lp = curwp->w_dotp;
	RSIZE	 size = 0;
	int	 i;

	if (keep) {
		for (i = 0; i < n; i++)
			lp = lforw(lp);
		conflict_goto(lp, n);
		return (TRUE);
	}
	for (i = 0; i < n; i++, lp = lforw(lp))
		size += llength(lp) + (lforw(lp) != curbp->b_headp);
	return (ldelete(size, KNONE));
}

/*
 * Resolve the conflict dot is in: keep its upper text, its lower
 * text, or with both all of it, and drop the markers.  The base of
 * a diff3 conflict is kept only with all of it.
 */
static int
conflict_keep(int upper, int lower)
{
	struct line	*above, *lp, *top;
	int	 back = 0, base = FALSE, bon, c, i, kept = 0, part = 0, s;
	int	 nline[3] = { 0, 0, 0 };	/* upper, base, lower */
	int	 keep[3] = { upper, upper && lower, lower };

	/* the <<<<<<< at or above dot, with no >>>>>>> in between */
	for (top = curwp->w_dotp; (c = conflict_marker(top)) != '<';
	    top = lback(top), back++)
		if (top == curbp->b_headp || (c == '>' && back > 0))
			return (dobeep_msg("Not in a conflict"));

	for (lp = lforw(top); ; lp = lforw(lp)) {
		c = conflict_marker(lp);
		if (lp == curbp->b_headp || c == '<')
			return (dobeep_msg("Conflict has no end"));
		if (c == '|' && part == 0)
			part = base = 1;
		else if (c == '=' && part < 2)
			part = 2;
		else if (c == '>' && part == 2)
			break;
		else
			nline[part]++;
	}

	/* each part is followed by a marker; no base, no ||||||| */
	above = lback(top);
	bon = undo_boundary_enable(FFRAND, 0);
	conflict_goto(top, -back);
	s = conflict_lines(1, FALSE);
	for (i = 0; s == TRUE && i < 3; i++) {
		if (i == 1 && !base)
			continue;
		if (keep[i])
			kept += nline[i];
		if ((s = conflict_lines(nline[i], keep[i])) == TRUE)
			s = conflict_lines(1, FALSE);
	}
	undo_boundary_enable(FFRAND, bon);
	if (s == TRUE)
		conflict_goto(lforw(above), -kept);
	return (s);
}

static int
smerge_keep_upper(int f, int n)
{
	return (conflict_keep(TRUE, FALSE));
}

static int
smerge_keep_lower(int f, int n)
{
	return (conflict_keep(FALSE, TRUE));
}

static int
smerge_keep_all(int f, int n)
{
	return (conflict_keep(TRUE, TRUE));
}

void
conflict_init(void)
{
	funmap_add(smerge_next, "smerge-next", 0);
	funmap_add(smerge_prev, "smerge-prev", 0);
	funmap_add(smerge_keep_upper, "smerge-keep-upper", 0);
	funmap_add(smerge_keep_lower, "smerge-keep-lower", 0);
	funmap_add(smerge_keep_all, "smerge-keep-all", 0);
	dobindkey(fundamental_map, "smerge-next", "^C\\^n");
	dobindkey(fundamental_map, "smerge-prev", "^C\\^p");
	dobindkey(fundamental_map, "smerge-keep-upper", "^C\\^u");
	dobindkey(fundamental_map, "smerge-keep-lower", "^C\\^l");
	dobindkey(fundamental_map, "smerge-keep-all", "^C\\^a");
}
