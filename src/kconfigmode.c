/* This file is in the public domain. */

/*
 * Kconfig mode, for the Kconfig and Config.in files that the kernel,
 * Buildroot and BusyBox describe their options in.  Tags the buffer
 * so that syntax highlighting picks the kconfig rules, and sets it
 * up as those trees write them: indented with a tab, the help text
 * two columns further, and RET keeps the indent.
 */

#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static struct KEYMAPE (1) kconfigmodemap = {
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
kconfigmode(int f, int n)
{
	/* before the mode is added, see yamlmode() */
	if (!buf_hasmode(curbp, "kconfig") && ((f & FFARG) == 0 || n > 0)) {
		modetabw(8);
		(void)indentmode(FFARG, 1);
	}
	return (changemode(f, n, "kconfig"));
}

void
kconfigmode_init(void)
{
	funmap_add(kconfigmode, "kconfig-mode", 0);
	maps_add((KEYMAP *)&kconfigmodemap, "kconfig");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("Kconfig", "kconfig-mode");
	(void)add_autoexec("Kconfig.*", "kconfig-mode");
	(void)add_autoexec("*.kconfig", "kconfig-mode");
	/* Buildroot and BusyBox */
	(void)add_autoexec("Config.in", "kconfig-mode");
	(void)add_autoexec("Config.in.*", "kconfig-mode");
	(void)add_autoexec("Config.src", "kconfig-mode");
#endif
}
