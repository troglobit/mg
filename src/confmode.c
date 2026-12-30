/* This file is in the public domain. */

/*
 * Configuration file mode.  Tags the buffer so that syntax
 * highlighting picks the conf rules, which cover the shapes the
 * ini and rc dialects share: [section] headers, keys, comments
 * started by # or ;, and quoted strings and numbers in values.  RET
 * keeps the indent.
 */

#include <signal.h>
#include <stdio.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

static struct KEYMAPE (1) confmodemap = {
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
confmode(int f, int n)
{
	/*
	 * /etc is written for the traditional tab stop, and RET
	 * keeps the indent, for the dialects that have one.  Before
	 * the mode is added, see yamlmode().
	 */
	if (!buf_hasmode(curbp, "conf") && ((f & FFARG) == 0 || n > 0)) {
		modetabw(8);
		(void)indentmode(FFARG, 1);
	}
	return (changemode(f, n, "conf"));
}

void
confmode_init(void)
{
	funmap_add(confmode, "conf-mode", 0);
	maps_add((KEYMAP *)&confmodemap, "conf");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.conf", "conf-mode");
	(void)add_autoexec("*.cf", "conf-mode");
	(void)add_autoexec("*.cfg", "conf-mode");
	(void)add_autoexec("*.ini", "conf-mode");
	(void)add_autoexec("*.toml", "conf-mode");
	/* systemd units and freedesktop entries */
	(void)add_autoexec("*.desktop", "conf-mode");
	(void)add_autoexec("*.mount", "conf-mode");
	(void)add_autoexec("*.service", "conf-mode");
	(void)add_autoexec("*.socket", "conf-mode");
	(void)add_autoexec("*.target", "conf-mode");
	(void)add_autoexec("*.timer", "conf-mode");
	(void)add_autoexec(".editorconfig", "conf-mode");
	(void)add_autoexec(".gitconfig", "conf-mode");
	(void)add_autoexec(".gitmodules", "conf-mode");
	(void)add_autoexec("*/.git/config", "conf-mode");
	(void)add_autoexec("fstab", "conf-mode");
	(void)add_autoexec("ssh_config", "conf-mode");
	(void)add_autoexec("sshd_config", "conf-mode");
	(void)add_autoexec("*/.ssh/config", "conf-mode");
	(void)add_autoexec(".Xresources", "conf-mode");
	(void)add_autoexec(".Xdefaults", "conf-mode");
	/* kconfig output, as used by the kernel and buildroot */
	(void)add_autoexec(".config", "conf-mode");
	(void)add_autoexec("*defconfig", "conf-mode");
#endif
}
