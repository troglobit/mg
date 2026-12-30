/* This file is in the public domain. */

/*
 * Device tree mode, for the *.dts, *.dtsi and *.dtso sources of the
 * device tree compiler.  Tags the buffer so that syntax highlighting
 * picks the dts rules, and sets it up as the kernel writes them:
 * indented with a tab a level, by the braces, and the lines a value
 * goes on over under where it began.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static int	 dts_brace(int, int);
static int	 dts_indent(int, int);
static int	 dts_lfindent(int, int);
static int	 dts_tab(int, int);

static PF dtsmode_ci[] = {
	dts_tab,	/* ^I */
	rescan,		/* ^J */
	rescan,		/* ^K */
	rescan,		/* ^L */
	dts_lfindent,	/* ^M */
};

static PF dtsmode_brace[] = {
	dts_brace,	/* } */
};

static struct KEYMAPE (2) dtsmodemap = {
	2,
	2,
	rescan,
	{
		{ CCHR('I'), CCHR('M'), dtsmode_ci, NULL },
		{ '}', '}', dtsmode_brace, NULL }
	}
};

/* Whether lp is a line for the C preprocessor. */
static int
dts_cpp(struct line *lp)
{
	char	 code[llength(lp) + 1];
	int	 i;

	(void)lineindent(lp, &i);
	if (i == llength(lp) || lgetc(lp, i) != '#')
		return (FALSE);
	/* the # of a property, as #address-cells, has no color */
	linecode(lp, code);
	return (code[i] == '"');
}

/*
 * The line before lp that is not blank and not for the C
 * preprocessor, or the buffer head line.
 */
static struct line *
dts_prev(struct line *lp)
{
	int	 i;

	for (lp = lback(lp); lp != curbp->b_headp; lp = lback(lp)) {
		(void)lineindent(lp, &i);
		if (i < llength(lp) && !dts_cpp(lp))
			break;
	}
	return (lp);
}

/*
 * The last character of code on lp, 0 on a line that has none, and
 * in *eq the offset of its first equals sign, -1 without one.
 */
static int
dts_last(struct line *lp, int *eq)
{
	char	 code[llength(lp) + 1];
	int	 i, last = 0;

	*eq = -1;
	linecode(lp, code);
	for (i = 0; i < llength(lp); i++) {
		if (code[i] == '=' && *eq < 0)
			*eq = i;
		if (!isspace((unsigned char)code[i]))
			last = code[i];
	}
	return (last);
}

/*
 * The natural indent of the current line.  After a line that ends in
 * a comma the value of a property goes on: the line goes under the
 * first cell or string of the value.  Else the indent is that of the
 * line the statement before began on, a level in when it opens a
 * node, and a level out when this line closes one.  A line for the
 * C preprocessor has none.
 */
static int
dts_target(void)
{
	struct line	*lp, *pp;
	int	 col, eq, i, lead;

	if (dts_cpp(curwp->w_dotp) ||
	    (lp = dts_prev(curwp->w_dotp)) == curbp->b_headp)
		return (0);
	if (dts_last(lp, &eq) == ',') {
		if (eq < 0)
			return (lineindent(lp, NULL));
		for (i = eq + 1; i < llength(lp) && (lgetc(lp, i) == ' ' ||
		    lgetc(lp, i) == '\t'); i++)
			;
		return (bytecol(lp, i, curbp->b_tabw));
	}
	col = bracketnet(lp, "{", "}", NULL) * curbp->b_tabw;
	while ((pp = dts_prev(lp)) != curbp->b_headp &&
	    dts_last(pp, &eq) == ',')
		lp = pp;
	col += lineindent(lp, NULL);
	(void)bracketnet(curwp->w_dotp, "{", "}", &lead);
	if (lead)
		col -= curbp->b_tabw;
	return (col < 0 ? 0 : col);
}

static int
dts_indent(int f, int n)
{
	return (setindent(dts_target()));
}

/*
 * Indent the line, or all the lines in the region when the mark is
 * active.
 */
static int
dts_tab(int f, int n)
{
	if (curwp->w_markact)
		return (regionlines(dts_indent));
	return (dts_indent(f, n));
}

static int
dts_lfindent(int f, int n)
{
	return (n < 0 ? FALSE : indentnewline(dts_indent));
}

static int
dts_brace(int f, int n)
{
	return (n < 0 ? FALSE : indentinsert(dts_indent));
}

static int
dtsmode(int f, int n)
{
	/* before the mode is added, see yamlmode() */
	if (!buf_hasmode(curbp, "dts") && ((f & FFARG) == 0 || n > 0))
		modetabw(8);
	return (changemode(f, n, "dts"));
}

void
dtsmode_init(void)
{
	funmap_add(dtsmode, "dts-mode", 0);
	funmap_add(dts_brace, "dts-brace", 0);
	funmap_add(dts_indent, "dts-indent", 0);
	funmap_add(dts_lfindent, "dts-indent-and-newline", 0);
	funmap_add(dts_tab, "dts-tab-or-indent", 0);
	delsel_add(dts_brace, FALSE);
	delsel_add(dts_lfindent, FALSE);
	maps_add((KEYMAP *)&dtsmodemap, "dts");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.dts", "dts-mode");
	(void)add_autoexec("*.dtsi", "dts-mode");
	(void)add_autoexec("*.dtso", "dts-mode");
	/* Zephyr overlays, and the image trees of U-Boot */
	(void)add_autoexec("*.overlay", "dts-mode");
	(void)add_autoexec("*.its", "dts-mode");
#endif
}
