/* This file is in the public domain. */

/*
 * JSON mode.  Tags the buffer so that syntax highlighting picks the
 * json rules, and sets it up the way the files are written: a two
 * column indent step in spaces, and TAB, RET and a closing bracket
 * indent by the brackets.
 */

#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static int	 json_close(int, int);
static int	 json_indent(int, int);
static int	 json_lfindent(int, int);
static int	 json_tab(int, int);

static PF jsonmode_ci[] = {
	json_tab,	/* ^I */
	rescan,		/* ^J */
	rescan,		/* ^K */
	rescan,		/* ^L */
	json_lfindent,	/* ^M */
};

static PF jsonmode_close[] = {
	json_close,	/* ] or } */
};

static struct KEYMAPE (3) jsonmodemap = {
	3,
	3,
	rescan,
	{
		{ CCHR('I'), CCHR('M'), jsonmode_ci, NULL },
		{ ']', ']', jsonmode_close, NULL },
		{ '}', '}', jsonmode_close, NULL }
	}
};

static int
json_indent(int f, int n)
{
	return (setindent(bracketindent("{[", "}]")));
}

/*
 * Indent the line, or all the lines in the region when the mark is
 * active.
 */
static int
json_tab(int f, int n)
{
	if (curwp->w_markact)
		return (regionlines(json_indent));
	return (json_indent(f, n));
}

static int
json_lfindent(int f, int n)
{
	return (n < 0 ? FALSE : indentnewline(json_indent));
}

static int
json_close(int f, int n)
{
	return (n < 0 ? FALSE : indentinsert(json_indent));
}

static int
jsonmode(int f, int n)
{
	/*
	 * Turn these on before the json mode is added, so a
	 * local-set-key in a json buffer lands in that mode's map and
	 * not in one they all share.
	 */
	if (!buf_hasmode(curbp, "json") && ((f & FFARG) == 0 || n > 0)) {
		modetabw(2);
		(void)notabmode(FFARG, 1);
	}
	return (changemode(f, n, "json"));
}

void
jsonmode_init(void)
{
	funmap_add(jsonmode, "json-mode", 0);
	funmap_add(json_close, "json-close-bracket", 0);
	funmap_add(json_indent, "json-indent", 0);
	funmap_add(json_tab, "json-tab-or-indent", 0);
	funmap_add(json_lfindent, "json-indent-and-newline", 0);
	delsel_add(json_close, FALSE);
	delsel_add(json_lfindent, FALSE);
	maps_add((KEYMAP *)&jsonmodemap, "json");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.json", "json-mode");
	(void)add_autoexec("*.jsonc", "json-mode");
#endif
}
