/* This file is in the public domain. */

/*
 * YANG mode.  Tags the buffer so that syntax highlighting picks the
 * yang rules, and indents the way pyang writes a module: two columns
 * a level, in spaces.  TAB and RET indent the line by the braces
 * around it, an argument on a line of its own one step in, and the
 * lines of a string under its first.  M-q fills a paragraph of a
 * string.  Enabled automatically for *.yang files.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

#define YANG_STEP	2	/* columns a level indents */

static int	 yang_brace(int, int);
static int	 yang_fill(int, int);
static int	 yang_indent(int, int);
static int	 yang_lfindent(int, int);
static int	 yang_tab(int, int);

static PF yangmode_ci[] = {
	yang_tab,	/* ^I */
	rescan,		/* ^J */
	rescan,		/* ^K */
	rescan,		/* ^L */
	yang_lfindent,	/* ^M */
};

static PF yangmode_brace[] = {
	yang_brace,	/* } */
};

static PF yangmode_q[] = {
	yang_fill,	/* M-q */
};

static struct KEYMAPE (1) yangmode_metamap = {
	1,
	1,
	rescan,
	{
		{ 'q', 'q', yangmode_q, NULL }
	}
};

static PF yangmode_esc[] = {
	NULL,		/* ^[ */
};

static struct KEYMAPE (3) yangmodemap = {
	3,
	3,
	rescan,
	{
		{ CCHR('I'), CCHR('M'), yangmode_ci, NULL },
		{ CCHR('['), CCHR('['), yangmode_esc,
		    (KEYMAP *)&yangmode_metamap },
		{ '}', '}', yangmode_brace, NULL }
	}
};

/*
 * The yang rules, or NULL in a buffer that does not have them.
 */
static const struct syntax *
yang_syntax(void)
{
	return (buf_hasmode(curbp, "yang") ? syntax_lookup(curbp) : NULL);
}

/*
 * Run the yang rules over lp, from state st, for the class of each
 * byte and the state after the line; all of it is text in a buffer
 * without the rules.
 */
static int
yang_line(const struct syntax *sy, const struct line *lp, int st, char *attr)
{
	if (sy != NULL)
		return (syn_parse(sy, lp, st, attr));
	memset(attr, SYN_NONE, llength(lp));
	return (0);
}

/*
 * The state at the start of line stop.  *anchorp is set to the last
 * line before it that starts a statement, or NULL, and *openp and
 * *openop to the line and offset where the comment or string still
 * open at stop begins.
 */
static int
yang_scan(const struct syntax *sy, struct line *stop, struct line **anchorp,
    struct line **openp, int *openop)
{
	struct line	*lp, *anchor = NULL, *open = NULL;
	int	 cls, i, nst, openo = 0, st = 0;

	for (lp = bfirstlp(curbp); lp != stop && lp != curbp->b_headp;
	    lp = lforw(lp)) {
		char	 attr[llength(lp) + 1];

		(void)lineindent(lp, &i);
		if (st == 0 && i < llength(lp))
			anchor = lp;
		nst = yang_line(sy, lp, st, attr);
		if ((nst & YANG_LEX) != 0) {
			cls = (nst & YANG_LEX) == YANG_COMMENT ?
			    SYN_COMMENT : SYN_STRING;
			for (i = llength(lp); i > 0 && attr[i - 1] == cls; i--)
				;
			if (i > 0 || (st & YANG_LEX) == 0) {
				open = lp;
				openo = i;
			}
		}
		st = nst;
	}
	*anchorp = anchor;
	*openp = open;
	*openop = openo;
	return (st);
}

/*
 * The natural indent of the current line.  In a comment or a double
 * quoted string, where leading blanks are not part of the text, the
 * line goes under the first; in a single quoted string it is left
 * alone.  Otherwise it follows the line that starts the statement
 * before it: one level in after an open brace, one level out with a
 * closing brace.  The rest of a statement goes one level in as well,
 * or, once the statement has its argument, under that, with the +
 * that joins two strings before it.  *lexp, when given, is set to
 * the comment or string the line starts in.
 */
static int
yang_target(int *lexp)
{
	const struct syntax	*sy;
	struct line	*anchor, *dotp = curwp->w_dotp, *lp, *open;
	int	 arg, c, col, depth, first, i, kw, opencol, openo, sep, st;

	sy = yang_syntax();
	st = yang_scan(sy, dotp, &anchor, &open, &openo) & YANG_LEX;
	opencol = open != NULL ? bytecol(open, openo, curbp->b_tabw) : 0;
	col = lineindent(dotp, &i);
	first = i < llength(dotp) ? lgetc(dotp, i) : '\0';

	if (lexp != NULL)
		*lexp = st;
	switch (st) {
	case YANG_COMMENT:
		return (opencol + (first == '*' || first == '\0' ? 1 : 3));
	case YANG_DQUOTE:
		return (opencol + 1);
	case YANG_SQUOTE:
		return (col);
	}
	if (anchor == NULL)
		return (0);

	/*
	 * From the anchor to here: the braces left open, and where
	 * the argument of the last statement starts.
	 */
	arg = -1;
	depth = kw = 0;
	for (lp = anchor, st = 0; lp != dotp; lp = lforw(lp)) {
		char	 attr[llength(lp) + 1];

		st = yang_line(sy, lp, st, attr);
		sep = 1;
		for (i = 0; i < llength(lp); i++) {
			c = lgetc(lp, i);
			if (attr[i] == SYN_STRING) {
				if (i > 0 && attr[i - 1] == SYN_STRING)
					continue;
			} else if (attr[i] == SYN_COMMENT || isspace(c)) {
				sep = 1;
				continue;
			} else if (c == ';' || c == '{' || c == '}') {
				depth += c == '{' ? 1 : c == '}' ? -1 : 0;
				arg = -1;
				kw = 0;
				sep = 1;
				continue;
			}
			if (sep && !kw)
				kw = 1;
			else if (sep && arg < 0)
				arg = bytecol(lp, i, curbp->b_tabw);
			sep = 0;
		}
	}

	col = lineindent(anchor, NULL);
	if (sy != NULL && kw) {
		if (first == '{')
			return (col);
		if (arg < 0)
			return (col + YANG_STEP);
		if (first == '+')
			arg -= 2;
		return (arg < 0 ? 0 : arg);
	}
	if (depth > 0)
		col += YANG_STEP;
	if (first == '}')
		col -= YANG_STEP;
	return (col < 0 ? 0 : col);
}

static int
yang_indent(int f, int n)
{
	return (setindent(yang_target(NULL)));
}

/* How far the last line of the region outside a comment or string moved. */
static int	 yang_delta;
static int	 yang_moved;

/*
 * Indent a line of the region.  The blanks that lead a line of a
 * string past its first are text, so those lines move as far as the
 * first did, which keeps the string what it was; the same goes for
 * a comment, and its layout.  A blank line stays empty.
 */
static int
yang_indent_region(int f, int n)
{
	int	 col, i, lex, target;

	col = lineindent(curwp->w_dotp, &i);
	if (i == llength(curwp->w_dotp))
		return (TRUE);
	target = yang_target(&lex);
	if (lex == 0) {
		yang_delta = target - col;
		yang_moved = 1;
	} else if (yang_moved && lex != YANG_SQUOTE)
		target = col + yang_delta;
	return (setindent(target < 0 ? 0 : target));
}

/*
 * Indent the line, or all the lines in the region when the mark is
 * active.
 */
static int
yang_tab(int f, int n)
{
	if (!curwp->w_markact)
		return (yang_indent(f, n));
	yang_moved = 0;
	return (regionlines(yang_indent_region));
}

/*
 * Insert the brace and indent the line to it, unless the brace is
 * text, in a string or a comment.
 */
static int
yang_brace(int f, int n)
{
	int	 bon, c, s;

	if (n < 0)
		return (FALSE);
	bon = undo_boundary_enable(FFRAND, 0);
	if ((s = showmatch(FFRAND, 1)) != FALSE) {
		c = syn_class(curbp, curwp->w_dotp, curwp->w_doto - 1);
		if (c != SYN_STRING && c != SYN_COMMENT)
			s = yang_indent(FFRAND, n);
	}
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

/*
 * Newline and indent.  The trailing blanks of the line left behind
 * go, except in a single quoted string, where they are text.
 */
static int
yang_lfindent(int f, int n)
{
	const struct syntax	*sy = yang_syntax();
	int	 bon, s, st;

	if (n < 0)
		return (FALSE);
	st = sy != NULL ? syn_state(sy, curbp, lforw(curwp->w_dotp)) : 0;
	bon = undo_boundary_enable(FFRAND, 0);
	if ((st & YANG_LEX) != YANG_SQUOTE)
		deltrailwhite(FFRAND, 1);
	if ((s = enewline(FFRAND, 1)) != FALSE)
		s = yang_indent(FFRAND, n);
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

/*
 * Fill the paragraph around dot of a double quoted string, the text
 * of a description.  Its first paragraph is filled from the quote,
 * with the lines under the first; a later one keeps the indent of
 * its first line.  What stands before the quote is left alone, and
 * so is everything outside a string, where a line break is layout.
 */
static int
yang_fill(int f, int n)
{
	const struct syntax	*sy = yang_syntax();
	struct line	*anchor, *last, *lp, *open, *top;
	char	 pref[128];
	int	 bon, col, i, lastline, o, openo, s, st, topline;

	if (sy == NULL)
		return (fillpara(f, n));

	top = curwp->w_dotp;
	st = yang_scan(sy, top, &anchor, &open, &openo);
	if ((st & YANG_LEX) != YANG_DQUOTE) {
		char	 attr[llength(top) + 1];

		/* the last string that starts on this line */
		(void)yang_line(sy, top, st, attr);
		for (i = llength(top) - 1; i >= 0; i--)
			if (lgetc(top, i) == '"' && attr[i] == SYN_STRING &&
			    (i == 0 || attr[i - 1] != SYN_STRING))
				break;
		if (i < 0)
			return (dobeep_msg("No string to fill here"));
		open = top;
		openo = i;
	} else if (blankline(top))
		return (TRUE);

	/* down to the end of the paragraph, or of the string */
	lastline = topline = curwp->w_dotline;
	for (last = top; ; last = lp, lastline++) {
		st = syn_parse(sy, last, st, NULL);
		lp = lforw(last);
		if ((st & YANG_LEX) != YANG_DQUOTE ||
		    lp == curbp->b_headp || blankline(lp))
			break;
	}

	/* and up to its start */
	while (top != open) {
		lp = lback(top);
		if (lp != open && blankline(lp))
			break;
		top = lp;
		topline--;
	}
	if (top == open) {
		o = openo;
		col = bytecol(open, openo, curbp->b_tabw) + 1;
	} else
		col = lineindent(top, &o);
	if (col > (int)sizeof(pref))
		col = sizeof(pref);
	memset(pref, ' ', col);

	bon = undo_boundary_enable(FFRAND, 0);
	if (lforw(last) == curbp->b_headp) {
		/* the string runs to the end of the buffer */
		curwp->w_dotp = last;
		curwp->w_doto = llength(last);
		curwp->w_dotline = lastline;
		(void)lnewline();
	}
	curwp->w_dotp = top;
	curwp->w_doto = o;
	curwp->w_dotline = topline;
	s = fillto(lforw(last), pref, col);
	undo_boundary_enable(FFRAND, bon);
	curwp->w_rflag |= WFMOVE;
	return (s);
}

static int
yangmode(int f, int n)
{
	/*
	 * A tab is eight columns to YANG, and has no place in a
	 * module.  Set the buffer up before the yang map is added,
	 * so its indenting TAB binding stays in front of the plain
	 * one the notab mode brings.
	 */
	if (!buf_hasmode(curbp, "yang") && ((f & FFARG) == 0 || n > 0)) {
		modetabw(8);
		(void)notabmode(FFARG, 1);
	}
	return (changemode(f, n, "yang"));
}

void
yangmode_init(void)
{
	funmap_add(yangmode, "yang-mode", 0);
	funmap_add(yang_brace, "yang-brace", 0);
	funmap_add(yang_fill, "yang-fill-paragraph", 0);
	funmap_add(yang_indent, "yang-indent", 0);
	funmap_add(yang_lfindent, "yang-indent-and-newline", 0);
	funmap_add(yang_tab, "yang-tab-or-indent", 0);
	delsel_add(yang_brace, FALSE);
	delsel_add(yang_lfindent, FALSE);
	maps_add((KEYMAP *)&yangmodemap, "yang");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.yang", "yang-mode");
#endif
}
