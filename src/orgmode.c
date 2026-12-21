/* This file is in the public domain. */

/*
 * Org mode, for notes and task lists kept as an outline in plain
 * text.  Tags the buffer so that syntax highlighting picks the org
 * rules.  TAB on a heading folds the section under it, and S-TAB
 * all of them.  M-RET starts a new heading or list item, C-c C-t
 * steps a heading through TODO and DONE, C-c C-c ticks a check box,
 * and M-up and M-down move a subtree past its neighbor.  Enabled
 * automatically for *.org files.
 *
 * This covers the outline and the task list of Org.  It has no
 * agenda, tables, clocking or export.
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

static int	 org_cycle(int, int);
static int	 org_cycleall(int, int);
static int	 org_ctrlc(int, int);
static int	 org_goto(int, int);
static int	 org_nexthead(int, int);
static int	 org_prevhead(int, int);
static int	 org_todo(int, int);
static int	 org_return(int, int);
static int	 org_promote(int, int);
static int	 org_demote(int, int);
static int	 org_moveup(int, int);
static int	 org_movedown(int, int);

static PF orgmode_cc[] = {
	org_ctrlc,	/* C-c C-c */
};

static PF orgmode_cj[] = {
	org_goto,	/* C-c C-j */
};

static PF orgmode_cnp[] = {
	org_nexthead,	/* C-c C-n */
	rescan,		/* C-c C-o */
	org_prevhead,	/* C-c C-p */
};

static PF orgmode_ct[] = {
	org_todo,	/* C-c C-t */
};

static struct KEYMAPE (4) orgmode_cmap = {
	4,
	4,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), orgmode_cc, NULL },
		{ CCHR('J'), CCHR('J'), orgmode_cj, NULL },
		{ CCHR('N'), CCHR('P'), orgmode_cnp, NULL },
		{ CCHR('T'), CCHR('T'), orgmode_ct, NULL }
	}
};

static PF orgmode_ret[] = {
	org_return,	/* M-RET */
};

static struct KEYMAPE (1) orgmode_metamap = {
	1,
	1,
	rescan,
	{
		{ CCHR('M'), CCHR('M'), orgmode_ret, NULL }
	}
};

static PF orgmode_prefix[] = {
	NULL,		/* ^C and ^[ */
};

static PF orgmode_tab[] = {
	org_cycle,	/* TAB */
};

static struct KEYMAPE (3) orgmodemap = {
	3,
	3,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), orgmode_prefix,
		    (KEYMAP *)&orgmode_cmap },
		{ CCHR('I'), CCHR('I'), orgmode_tab, NULL },
		{ CCHR('['), CCHR('['), orgmode_prefix,
		    (KEYMAP *)&orgmode_metamap }
	}
};

/* True when lp has the word s at offset o, ending the line or not. */
static int
org_word(const struct line *lp, int o, const char *s)
{
	int	 n = strlen(s);

	return (o + n <= llength(lp) && memcmp(ltext(lp) + o, s, n) == 0 &&
	    (o + n == llength(lp) || lgetc(lp, o + n) == ' '));
}

/* The stars that open the heading on lp, or 0. */
int
org_stars(const struct line *lp)
{
	int	 n;

	for (n = 0; n < llength(lp) && lgetc(lp, n) == '*'; n++)
		;
	return (n > 0 && n < llength(lp) && lgetc(lp, n) == ' ' ? n : 0);
}

/* The level of the heading on lp, or 0, for outline_heads(). */
static int
org_level(const struct line *lp, int marked)
{
	return (marked ? org_stars(lp) : 0);
}

static int
org_heads(struct outline **headp)
{
	return (outline_heads(headp, org_level));
}

static int
org_nexthead(int f, int n)
{
	return (outline_go(n, org_heads));
}

static int
org_prevhead(int f, int n)
{
	return (outline_go(-n, org_heads));
}

static int
org_goto(int f, int n)
{
	return (outline_list(org_heads));
}

/*
 * On a heading, fold the section under it or show it again.
 * Anywhere else TAB is the key it was.
 */
static int
org_cycle(int f, int n)
{
	if (org_stars(curwp->w_dotp) == 0)
		return (selfinsert(f, n));
	return (outline_fold(org_heads));
}

static int
org_cycleall(int f, int n)
{
	return (outline_foldall(org_heads));
}

/*
 * Replace the n bytes at offset o of the line of dot with s, as one
 * change to undo, and leave dot where it was in the text.
 */
static int
org_replace(int o, int n, const char *s)
{
	int	 bon, len = strlen(s), s2 = TRUE, was = curwp->w_doto;

	if ((s2 = editable()) != TRUE)
		return (s2);
	bon = undo_boundary_enable(FFRAND, 0);
	curwp->w_doto = o;
	if (n > 0)
		s2 = ldelete(n, KNONE);
	if (s2 == TRUE)
		s2 = insstr(s);
	if (was >= o + n)
		was += len - n;
	else if (was > o)
		was = o + len;
	curwp->w_doto = was > llength(curwp->w_dotp) ?
	    llength(curwp->w_dotp) : was;
	undo_boundary_enable(FFRAND, bon);
	return (s2);
}

/*
 * Step the heading dot is on from nothing to TODO, to DONE, and back
 * to nothing.
 */
static int
org_todo(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	int	 o;

	if ((o = org_stars(lp)) == 0)
		return (dobeep_msg("Not on a heading"));
	o++;
	if (org_word(lp, o, "TODO"))
		return (org_replace(o, 4, "DONE"));
	if (org_word(lp, o, "DONE"))
		return (org_replace(o, o + 4 < llength(lp) ? 5 : 4, ""));
	return (org_replace(o, 0, "TODO "));
}

/*
 * Where the text of the list item on lp starts, after its marker
 * and check box, or 0 when lp has no item.  *boxp gets the offset of
 * the character in the check box, or -1.
 */
static int
org_item(const struct line *lp, int *boxp)
{
	int	 i, len = llength(lp);

	*boxp = -1;
	for (i = 0; i < len && isblank(lgetc(lp, i)); i++)
		;
	if (i < len && (lgetc(lp, i) == '-' || lgetc(lp, i) == '+' ||
	    (lgetc(lp, i) == '*' && i > 0)))
		i++;
	else {
		if (i >= len || !isdigit(lgetc(lp, i)))
			return (0);
		for (; i < len && isdigit(lgetc(lp, i)); i++)
			;
		if (i >= len || (lgetc(lp, i) != '.' && lgetc(lp, i) != ')'))
			return (0);
		i++;
	}
	if (i >= len || lgetc(lp, i) != ' ')
		return (0);
	i++;
	if (i + 2 < len && lgetc(lp, i) == '[' && lgetc(lp, i + 2) == ']' &&
	    strchr(" xX-", lgetc(lp, i + 1)) != NULL) {
		*boxp = i + 1;
		i += 3;
		if (i < len && lgetc(lp, i) == ' ')
			i++;
	}
	return (i);
}

/*
 * C-c C-c does what fits the line: on a list item with a check box
 * it ticks the box, or unticks it.
 */
static int
org_ctrlc(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	int	 box;

	if (org_item(lp, &box) == 0 || box < 0)
		return (dobeep_msg("No check box on this line"));
	return (org_replace(box, 1, lgetc(lp, box) == ' ' ? "X" : " "));
}

/*
 * Start a new list item under the one dot is on, with its indent,
 * its marker and an empty check box if it has one.  On any other
 * line, start a new heading at the level of the section dot is in.
 * The text after dot goes along.
 */
static int
org_return(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	char	 buf[128];
	int	 bon, box, end, i = 0, len = 0, num, s;

	if (n < 0)
		return (FALSE);
	if ((end = org_item(lp, &box)) > 0 && end < (int)sizeof(buf) - 16) {
		for (; isblank(lgetc(lp, len)); len++)
			buf[len] = lgetc(lp, len);
		if (isdigit(lgetc(lp, len))) {
			num = atoi(ltext(lp) + len);
			for (i = len; isdigit(lgetc(lp, i)); i++)
				;
			len += snprintf(buf + len, sizeof(buf) - len, "%d%c ",
			    num + 1, lgetc(lp, i));
		} else {
			buf[len] = lgetc(lp, len);
			buf[len + 1] = ' ';
			len += 2;
		}
		if (box >= 0) {
			memcpy(buf + len, "[ ] ", 4);
			len += 4;
		}
		if (curwp->w_doto < end)
			curwp->w_doto = llength(lp);
	} else {
		/* the stars of the nearest heading above, or one */
		for (; lp != curbp->b_headp && (len = org_stars(lp)) == 0;
		    lp = lback(lp))
			;
		if (len == 0 || len > (int)sizeof(buf) - 2)
			len = 1;
		memset(buf, '*', len);
		buf[len++] = ' ';
		if (curwp->w_doto <= org_stars(curwp->w_dotp))
			curwp->w_doto = llength(curwp->w_dotp);
	}

	bon = undo_boundary_enable(FFRAND, 0);
	/* a blank line takes the marker itself */
	s = llength(curwp->w_dotp) == 0 ? TRUE : enewline(FFRAND, 1);
	if (s == TRUE)
		s = insbytes(buf, len);
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

/* Take a star off the heading dot is on, or add one to it. */
static int
org_shift(int add)
{
	int	 n = org_stars(curwp->w_dotp);

	if (n == 0)
		return (dobeep_msg("Not on a heading"));
	if (add)
		return (org_replace(0, 0, "*"));
	if (n == 1)
		return (dobeep_msg("Already a top heading"));
	return (org_replace(0, 1, ""));
}

static int
org_promote(int f, int n)
{
	return (org_shift(FALSE));
}

static int
org_demote(int f, int n)
{
	return (org_shift(TRUE));
}

/* Line n of the buffer, counting from 1, or its head past the end. */
static struct line *
org_lineat(int n)
{
	struct line	*lp = bfirstlp(curbp);

	while (--n > 0 && lp != curbp->b_headp)
		lp = lforw(lp);
	return (lp);
}

/*
 * Swap the na lines from line with the nb lines after them: the
 * first block is cut out and put back after the second.  Deleting
 * frees lines, so nothing here holds on to one across it.
 */
static int
org_swap(int line, int na, int nb)
{
	struct region	 r;
	struct line	*lp;
	char	*nl, *text;
	int	 i, len = 0, n, s = TRUE;

	r.r_linep = org_lineat(line);
	r.r_offset = 0;
	for (lp = r.r_linep, n = 0; n < na; n++, lp = lforw(lp))
		len += llength(lp) + 1;
	if ((text = malloc(len + 1)) == NULL)
		return (dobeep_msg("Out of memory"));
	len = region_get_data(&r, text, len);

	curwp->w_dotp = r.r_linep;
	curwp->w_doto = 0;
	if (ldelete(len, KNONE) != TRUE) {
		free(text);
		return (FALSE);
	}
	lp = org_lineat(line + nb);
	if (lp != curbp->b_headp) {
		curwp->w_dotp = lp;
		curwp->w_doto = 0;
	} else {
		/* at the end, after a last line that has no newline */
		curwp->w_dotp = blastlp(curbp);
		curwp->w_doto = llength(curwp->w_dotp);
		if (curwp->w_doto > 0) {
			s = lnewline();
			len--;
		}
	}
	/* a line at a time: the undo record of one is not cheap */
	for (i = 0; s == TRUE && i < len; i += n + 1) {
		nl = memchr(text + i, *curbp->b_nlchr, len - i);
		n = nl != NULL ? nl - (text + i) : len - i;
		if ((s = insbytes(text + i, n)) == TRUE && nl != NULL)
			s = lnewline();
	}
	free(text);
	return (s);
}

/*
 * Move the subtree dot is in, its heading and all under it, past
 * the one after it at the same level, or back past the one before.
 * A subtree that was folded stays folded.
 */
static int
org_move(int down)
{
	struct outline	*head;
	struct line	*lp;
	int	 bon, end, fold = FALSE, i, j, k, line, na, nb, nhead;
	int	 dot = curwp->w_dotline, o = curwp->w_doto, s;

	if ((s = editable()) != TRUE)
		return (s);
	if ((nhead = org_heads(&head)) < 0)
		return (FALSE);
	for (i = nhead - 1; i >= 0 && head[i].line > dot; i--)
		;
	if (i < 0) {
		free(head);
		return (dobeep_msg("Not in a subtree"));
	}
	/* j: the heading that ends this subtree; k: its sibling before */
	for (j = i + 1; j < nhead && head[j].level > head[i].level; j++)
		;
	for (k = i - 1; k >= 0 && head[k].level > head[i].level; k--)
		;
	if (down ? j == nhead || head[j].level < head[i].level :
	    k < 0 || head[k].level < head[i].level) {
		free(head);
		return (dobeep_msg("No subtree to move past"));
	}
	end = curbp->b_lines + 1;
	if (down) {
		/* this one goes after the next */
		line = head[i].line;
		na = head[j].line - line;
		for (k = j + 1; k < nhead && head[k].level > head[j].level;
		    k++)
			;
		nb = (k < nhead ? head[k].line : end) - head[j].line;
		dot += nb;
	} else {
		/* the one before goes after this */
		line = head[k].line;
		na = head[i].line - line;
		nb = (j < nhead ? head[j].line : end) - head[i].line;
		dot -= na;
	}
	free(head);
	for (lp = org_lineat(line + 1), i = 1; i < na; i++, lp = lforw(lp))
		if (lhidden(lp))
			fold = TRUE;

	bon = undo_boundary_enable(FFRAND, 0);
	s = org_swap(line, na, nb);
	undo_boundary_enable(FFRAND, bon);
	if (s == TRUE && fold)
		(void)foldrange(curbp, org_lineat(line + nb),
		    org_lineat(line + nb + na), TRUE);
	if (s == TRUE) {
		(void)setlineno(dot);
		curwp->w_doto = o > llength(curwp->w_dotp) ?
		    llength(curwp->w_dotp) : o;
	}
	curwp->w_rflag |= WFFULL;
	return (s);
}

static int
org_moveup(int f, int n)
{
	return (org_move(FALSE));
}

static int
org_movedown(int f, int n)
{
	return (org_move(TRUE));
}

static int
orgmode(int f, int n)
{
	return (changemode(f, n, "org"));
}

void
orgmode_init(void)
{
	KEYMAP	*map;

	funmap_add(orgmode, "org-mode", 0);
	funmap_add(org_cycle, "org-cycle", 0);
	funmap_add(org_cycleall, "org-global-cycle", 0);
	funmap_add(org_ctrlc, "org-ctrl-c-ctrl-c", 0);
	funmap_add(org_goto, "org-goto", 0);
	funmap_add(org_nexthead, "org-next-visible-heading", 0);
	funmap_add(org_prevhead, "org-previous-visible-heading", 0);
	funmap_add(org_todo, "org-todo", 0);
	funmap_add(org_return, "org-meta-return", 0);
	funmap_add(org_promote, "org-do-promote", 0);
	funmap_add(org_demote, "org-do-demote", 0);
	funmap_add(org_moveup, "org-move-subtree-up", 0);
	funmap_add(org_movedown, "org-move-subtree-down", 0);
	maps_add((KEYMAP *)&orgmodemap, "org");
	/*
	 * S-TAB, and M- with the arrow keys: as xterm sends them, and
	 * as ESC before the arrow key, for a terminal that keeps M-up
	 * and the like to itself.
	 */
	if ((map = name_map("org")) != NULL) {
		static const struct {
			const char	*func;
			char	 key;
		} arrows[] = {
			{ "org-move-subtree-up", 'A' },
			{ "org-move-subtree-down", 'B' },
			{ "org-do-demote", 'C' },
			{ "org-do-promote", 'D' },
		};
		static const char *const forms[] = {
			"\033[1;3%c", "\033\033[%c", "\033\033O%c",
		};
		char	 seq[8];
		size_t	 i, j;

		(void)dobindkey(map, "org-global-cycle", "\033[Z");
		for (i = 0; i < NELEMS(arrows); i++)
			for (j = 0; j < NELEMS(forms); j++) {
				(void)snprintf(seq, sizeof(seq), forms[j],
				    arrows[i].key);
				(void)dobindkey(map, arrows[i].func, seq);
			}
	}
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.org", "org-mode");
#endif
}
