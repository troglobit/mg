/* This file is in the public domain. */

/*
 * AWK mode.  Tags the buffer so that syntax highlighting picks the
 * awk rules.  An awk program is blocks in braces, so TAB, RET and }
 * indent as they do in c-mode, when that is built in; without it RET
 * keeps the indent of the line.
 */

#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

#ifdef ENABLE_CMODE
static PF awkmode_brace[] = {
	cc_brace,	/* } */
};

static PF awkmode_cc[] = {
	cc_tab,		/* ^I */
	rescan,		/* ^J */
	rescan,		/* ^K */
	rescan,		/* ^L */
	cc_lfindent,	/* ^M */
};

static struct KEYMAPE (2) awkmodemap = {
	2,
	2,
	rescan,
	{
		{ CCHR('I'), CCHR('M'), awkmode_cc, NULL },
		{ '}', '}', awkmode_brace, NULL }
	}
};
#else
static struct KEYMAPE (1) awkmodemap = {
	0,
	1,		/* 1 to avoid 0 sized array */
	rescan,
	{
		/* unused dummy entry, see keymap.c */
		{
			(KCHAR)0, (KCHAR)0, NULL, NULL
		}
	}
};
#endif

static int
awkmode(int f, int n)
{
#ifndef ENABLE_CMODE
	/* before the mode is added, see yamlmode() */
	if (!buf_hasmode(curbp, "awk") && ((f & FFARG) == 0 || n > 0))
		(void)indentmode(FFARG, 1);
#endif
	return (changemode(f, n, "awk"));
}

void
awkmode_init(void)
{
	funmap_add(awkmode, "awk-mode", 0);
	maps_add((KEYMAP *)&awkmodemap, "awk");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.awk", "awk-mode");
	(void)add_autoexec("*.gawk", "awk-mode");
#endif
}
