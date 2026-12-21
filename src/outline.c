/* This file is in the public domain. */

/*
 * What the modes for text with headings share: going from one
 * heading to the next, folding the section under a heading, and
 * listing the headings.  A mode says which lines are headings, and
 * of what level, through the function it gives outline_heads().
 */

#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include "def.h"
#include "kbd.h"

#if defined(MODE_MARKDOWN) || defined(MODE_ORG) || defined(MODE_RST)

/*
 * The headings of the buffer: the list through headp, to free, and
 * its length, or -1 when out of memory.  level() is asked about
 * every line, and returns the level of the heading on it, or 0.
 * Its second argument says if the highlighting has the line as a
 * heading, which leaves out those in code blocks, or is -1 when the
 * buffer has no highlighting to ask.
 */
int
outline_heads(struct outline **headp, int (*level)(const struct line *, int))
{
	const struct syntax	*sy = syntax_lookup(curbp);
	struct outline	*head = NULL, *newh;
	struct line	*lp;
	char	*attr = NULL, *newa;
	int	 attrsz = 0, line = 0, lvl, marked = -1, n = 0, size = 0;
	int	 state = 0;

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
			marked = llength(lp) > 0 && attr[0] == SYN_HEADING;
		}
		if ((lvl = level(lp, marked)) == 0)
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
		head[n++].level = lvl;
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
int
outline_go(int n, int (*heads)(struct outline **))
{
	struct outline	*head;
	int	 i, j, nhead;

	if ((nhead = heads(&head)) < 0)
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

/* Where the section of heading i ends: the next one of its level. */
static struct line *
sectend(const struct outline *head, int nhead, int i, int level)
{
	for (i++; i < nhead && head[i].level > level; i++)
		;
	return (i < nhead ? head[i].lp : curbp->b_headp);
}

/*
 * Fold the section dot is in, with its subsections, under its
 * heading, or show it again when any of it is folded.
 */
int
outline_fold(int (*heads)(struct outline **))
{
	struct outline	*head;
	struct line	*end;
	int	 i, nhead, s = TRUE;

	if ((nhead = heads(&head)) < 0)
		return (FALSE);
	for (i = nhead - 1; i >= 0 && head[i].line > curwp->w_dotline; i--)
		;
	if (i < 0)
		s = dobeep_msg("No heading");
	else {
		end = sectend(head, nhead, i, head[i].level);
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
int
outline_foldall(int (*heads)(struct outline **))
{
	struct outline	*head;
	int	 any = FALSE, i, nhead;

	if (foldrange(curbp, curbp->b_headp, curbp->b_headp, FALSE))
		return (TRUE);
	if ((nhead = heads(&head)) < 0)
		return (FALSE);
	for (i = 0; i < nhead; i++)
		if (foldrange(curbp, head[i].lp,
		    sectend(head, nhead, i, INT_MAX), TRUE))
			any = TRUE;
	free(head);
	return (any ? TRUE : dobeep_msg("Nothing to fold"));
}

/*
 * List the headings of the buffer in *outline*, as locations, so RET
 * on one goes to it and next-error steps through them.
 */
int
outline_list(int (*heads)(struct outline **))
{
	struct buffer	*bp;
	struct outline	*head;
	struct maps_s	*mode;
	int	 i, nhead;

	if (curbp->b_fname[0] == '\0')
		return (dobeep_msg("Buffer has no file"));
	if ((nhead = heads(&head)) <= 0)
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

#endif /* MODE_MARKDOWN || MODE_ORG || MODE_RST */
