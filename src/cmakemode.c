/* This file is in the public domain. */

/*
 * CMake mode.  Tags the buffer so that syntax highlighting picks the
 * cmake rules, and RET keeps the indent.
 */

#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static struct KEYMAPE (1) cmakemodemap = {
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
cmakemode(int f, int n)
{
	/*
	 * RET keeps the indent, of the commands in an if() or a
	 * function().  Before the mode is added, see yamlmode().
	 */
	if (!buf_hasmode(curbp, "cmake") && ((f & FFARG) == 0 || n > 0))
		(void)indentmode(FFARG, 1);
	return (changemode(f, n, "cmake"));
}

void
cmakemode_init(void)
{
	funmap_add(cmakemode, "cmake-mode", 0);
	maps_add((KEYMAP *)&cmakemodemap, "cmake");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("CMakeLists.txt", "cmake-mode");
	(void)add_autoexec("*.cmake", "cmake-mode");
#endif
}
