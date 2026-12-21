/* This file is in the public domain. */

/*
 * Device tree mode, for the *.dts, *.dtsi and *.dtso sources of the
 * device tree compiler.  Tags the buffer so that syntax highlighting
 * picks the dts rules, and sets it up as the kernel writes them:
 * indented with a tab, and RET keeps the indent.
 */

#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static struct KEYMAPE (1) dtsmodemap = {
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

static int
dtsmode(int f, int n)
{
	/* before the mode is added, see yamlmode() */
	if (!buf_hasmode(curbp, "dts") && ((f & FFARG) == 0 || n > 0)) {
		modetabw(8);
		(void)indentmode(FFARG, 1);
	}
	return (changemode(f, n, "dts"));
}

void
dtsmode_init(void)
{
	funmap_add(dtsmode, "dts-mode", 0);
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
