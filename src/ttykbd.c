/*	$OpenBSD: ttykbd.c,v 1.22 2023/03/30 19:00:02 op Exp $	*/

/* This file is in the public domain. */

/*
 * Name:	MG 2a
 *		Terminfo keyboard driver using key files
 * Created:	22-Nov-1987 Mic Kaczmarczik (mic@emx.cc.utexas.edu)
 */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

#include "ttydef.h"
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/*
 * Get keyboard character.  Very simple if you use keymaps and keys files.
 */

char	*keystrings[] = {NULL};

/*
 * Not available in termcap
 */
char	*key_cup    = "\e[1;5A";
char	*key_cdown  = "\e[1;5B";
char	*key_cright = "\e[1;5C";
char	*key_cleft  = "\e[1;5D";
char	*key_aup    = "\e[1;3A";
char	*key_adown  = "\e[1;3B";
char	*key_aright = "\e[1;3C";
char	*key_aleft  = "\e[1;3D";
char	*key_cpgup  = "\e[5;5~";
char	*key_cpgdn  = "\e[6;5~";
char	*key_chome  = "\e[1;5H";
char	*key_cend   = "\e[1;5F";
char	*key_shiftup    = "\e[1;2A";
char	*key_shiftdown  = "\e[1;2B";
char	*key_shiftright = "\e[1;2C";
char	*key_shiftleft  = "\e[1;2D";
char	*key_shifthome  = "\e[1;2H";
char	*key_shiftend   = "\e[1;2F";
char	*key_shiftpgup  = "\e[5;2~";
char	*key_shiftpgdn  = "\e[6;2~";
char	*key_asup       = "\e[1;4A";
char	*key_asdown     = "\e[1;4B";
char	*key_asright    = "\e[1;4C";
char	*key_asleft     = "\e[1;4D";
char	*key_csup       = "\e[1;6A";
char	*key_csdown     = "\e[1;6B";
char	*key_csright    = "\e[1;6C";
char	*key_csleft     = "\e[1;6D";
char	*key_cins       = "\e[2;5~";
char	*key_cdel       = "\e[3;5~";

/*
 * rxvt and urxvt send Shift as $ or a lower case arrow letter, Ctrl
 * as ^ or ESC O, and Alt as a leading ESC.
 */
static const struct {
	const char	*seq;
	const char	*func;
} rxvtkeys[] = {
	{ "\e[7~",  "beginning-of-line" },
	{ "\e[8~",  "end-of-line" },
	{ "\eOa",   "backward-paragraph" },
	{ "\eOb",   "forward-paragraph" },
	{ "\eOc",   "forward-word" },
	{ "\eOd",   "backward-word" },
	{ "\e\e[A", "windmove-up" },
	{ "\e\e[B", "windmove-down" },
	{ "\e\e[C", "windmove-right" },
	{ "\e\e[D", "windmove-left" },
	{ "\e\e[a", "resize-window-up" },
	{ "\e\e[b", "resize-window-down" },
	{ "\e\e[c", "resize-window-right" },
	{ "\e\e[d", "resize-window-left" },
	{ "\e[5^",  "beginning-of-buffer" },
	{ "\e[6^",  "end-of-buffer" },
	{ "\e[7^",  "beginning-of-buffer" },
	{ "\e[8^",  "end-of-buffer" },
	{ "\e[a",   "shift-previous-line" },
	{ "\e[b",   "shift-next-line" },
	{ "\e[c",   "shift-forward-char" },
	{ "\e[d",   "shift-backward-char" },
	{ "\e[7$",  "shift-beginning-of-line" },
	{ "\e[8$",  "shift-end-of-line" },
	{ "\e[5$",  "shift-scroll-down" },
	{ "\e[6$",  "shift-scroll-up" },
	{ "\e[2$",  "yank" },
	{ "\e[3$",  "kill-region" },
	{ "\e[2^",  "copy-region-as-kill" },
	{ "\e[3^",  "kill-word" },
};

/*
 * The name of the function key that sends the sequence keys begins
 * with, of at most n keys, or NULL.  *used gets its length.
 */
const char *
ttykeyname(const KCHAR *keys, int n, int *used)
{
	const struct {
		const char	*seq;
		const char	*name;
	} fkeys[] = {
		{ key_up, "up" }, { key_down, "down" },
		{ key_left, "left" }, { key_right, "right" },
		{ key_home, "Home" }, { key_end, "End" },
		{ key_ppage, "PgUp" }, { key_npage, "PgDn" },
		{ key_ic, "Insert" }, { key_dc, "Delete" },
		{ key_sic, "S-Insert" }, { key_sdc, "S-Delete" },
		{ key_cins, "C-Insert" }, { key_cdel, "C-Delete" },
		{ key_f1, "F1" }, { key_f2, "F2" }, { key_f3, "F3" },
		{ key_f4, "F4" }, { key_f5, "F5" }, { key_f6, "F6" },
		{ key_f7, "F7" }, { key_f8, "F8" }, { key_f9, "F9" },
		{ key_f10, "F10" }, { key_f11, "F11" }, { key_f12, "F12" },
		{ key_cup, "C-up" }, { key_cdown, "C-down" },
		{ key_cleft, "C-left" }, { key_cright, "C-right" },
		{ key_aup, "M-up" }, { key_adown, "M-down" },
		{ key_aleft, "M-left" }, { key_aright, "M-right" },
		{ key_shiftup, "S-up" }, { key_shiftdown, "S-down" },
		{ key_shiftleft, "S-left" }, { key_shiftright, "S-right" },
		{ key_asup, "M-S-up" }, { key_asdown, "M-S-down" },
		{ key_asleft, "M-S-left" }, { key_asright, "M-S-right" },
		{ key_csup, "C-S-up" }, { key_csdown, "C-S-down" },
		{ key_csleft, "C-S-left" }, { key_csright, "C-S-right" },
		{ key_chome, "C-Home" }, { key_cend, "C-End" },
		{ key_cpgup, "C-PgUp" }, { key_cpgdn, "C-PgDn" },
		{ key_shifthome, "S-Home" }, { key_shiftend, "S-End" },
		{ key_shiftpgup, "S-PgUp" }, { key_shiftpgdn, "S-PgDn" },
		{ "\033[Z", "S-TAB" },
	};
	const char	*name = NULL;
	int	 i, j, len;

	*used = 0;
	if (n < 2 || keys[0] != CCHR('['))
		return (NULL);
	for (i = 0; i < (int)NELEMS(fkeys); i++) {
		if (fkeys[i].seq == NULL)
			continue;
		len = strlen(fkeys[i].seq);
		if (len > n || len <= *used)
			continue;
		for (j = 0; j < len && keys[j] == CHARMASK(fkeys[i].seq[j]);
		    j++)
			;
		if (j == len) {
			name = fkeys[i].name;
			*used = len;
		}
	}
	return (name);
}

/*
 * Shifted movement, like shift-select-mode in GNU Emacs: activate
 * the mark at dot, move, and let the next unshifted command drop
 * the selection.  A mark the user set himself stays active.
 */
static int
shiftmove(int (*move)(int, int), int f, int n)
{
	if (!curwp->w_markact) {
		isetmark();
		curwp->w_markact = TRUE;
		thisflag |= CFSHIFT;
	} else if (lastflag & CFSHIFT)
		thisflag |= CFSHIFT;
	return (visualremap(move)(f, n));
}

static int
shiftleft(int f, int n)
{
	return (shiftmove(backchar, f, n));
}

static int
shiftright(int f, int n)
{
	return (shiftmove(forwchar, f, n));
}

static int
shiftup(int f, int n)
{
	return (shiftmove(backline, f, n));
}

static int
shiftdown(int f, int n)
{
	return (shiftmove(forwline, f, n));
}

static int
shifthome(int f, int n)
{
	return (shiftmove(gotobol, f, n));
}

static int
shiftend(int f, int n)
{
	return (shiftmove(gotoeol, f, n));
}

static int
shiftpgup(int f, int n)
{
	return (shiftmove(backpage, f, n));
}

static int
shiftpgdn(int f, int n)
{
	return (shiftmove(forwpage, f, n));
}

static int
shiftbword(int f, int n)
{
	return (shiftmove(backword, f, n));
}

static int
shiftfword(int f, int n)
{
	return (shiftmove(forwword, f, n));
}

static int
shiftbpara(int f, int n)
{
	return (shiftmove(gotobop, f, n));
}

static int
shiftfpara(int f, int n)
{
	return (shiftmove(gotoeop, f, n));
}

/*
 * Bind C-x followed by the key the terminal sends as seq.
 */
static void
bindcx(const char *func, const char *seq)
{
	char	 buf[32];

	if (seq != NULL) {
		(void)snprintf(buf, sizeof(buf), "^X%s", seq);
		dobindkey(fundamental_map, func, buf);
	}
}

/* Bind func to ESC followed by the sequence the key sends. */
static void
bindesc(const char *func, const char *key)
{
	char	 seq[16];

	if (key != NULL && (size_t)snprintf(seq, sizeof(seq), "\033%s",
	    key) < sizeof(seq))
		dobindkey(fundamental_map, func, seq);
}

/*
 * Turn on function keys using keypad_xmit, then load a keys file, if
 * available.  The keys file is located in the same manner as the startup
 * file is, depending on what startupfile() does on your system.
 */
void
ttykeymapinit(void)
{
	char	*cp, file[NFILEN];
	FILE	*ffp;
	size_t	 i;

	/* Bind keypad function keys. */
	if (key_left)
		dobindkey(fundamental_map, "backward-char", key_left);
	if (key_right)
		dobindkey(fundamental_map, "forward-char", key_right);
	if (key_up)
		dobindkey(fundamental_map, "previous-line", key_up);
	if (key_down)
		dobindkey(fundamental_map, "next-line", key_down);
	if (key_beg)
		dobindkey(fundamental_map, "beginning-of-line", key_beg);
	if (key_home)
		dobindkey(fundamental_map, "beginning-of-line", key_home);
	if (key_eol)
		dobindkey(fundamental_map, "end-of-line", key_eol);
	if (key_end)
		dobindkey(fundamental_map, "end-of-line", key_end);
	if (key_npage)
		dobindkey(fundamental_map, "scroll-up", key_npage);
	if (key_ppage)
		dobindkey(fundamental_map, "scroll-down", key_ppage);
	if (key_ic)
		dobindkey(fundamental_map, "overwrite-mode", key_ic);
	if (key_dc)
		dobindkey(fundamental_map, "delete-char", key_dc);
	/* IBM CUA cut and paste, from the Borland DOS editors */
	if (key_sdc)
		dobindkey(fundamental_map, "kill-region", key_sdc);
	if (key_sic)
		dobindkey(fundamental_map, "yank", key_sic);

	/* Bind function keys */
#ifdef ENABLE_HELP
	if (key_f1)
		dobindkey(fundamental_map, "quick-help", key_f1);
#endif
	if (key_f2)
		dobindkey(fundamental_map, "save-buffer", key_f2);
	if (key_f3)
		dobindkey(fundamental_map, "start-kbd-macro", key_f3);
	if (key_f4)
		dobindkey(fundamental_map, "end-or-call-last-kbd-macro", key_f4);
#ifdef ENABLE_MENU
	if (key_f10)
		dobindkey(fundamental_map, "menu-bar-open", key_f10);
#endif

	/* Local extensions, not available in termcap */
	if (key_cup)
		dobindkey(fundamental_map, "backward-paragraph", key_cup);
	if (key_cdown)
		dobindkey(fundamental_map, "forward-paragraph", key_cdown);
	if (key_cright)
		dobindkey(fundamental_map, "forward-word", key_cright);
	if (key_cleft)
		dobindkey(fundamental_map, "backward-word", key_cleft);

	if (key_asup)
		dobindkey(fundamental_map, "resize-window-up", key_asup);
	if (key_asdown)
		dobindkey(fundamental_map, "resize-window-down", key_asdown);
	if (key_asright)
		dobindkey(fundamental_map, "resize-window-right", key_asright);
	if (key_asleft)
		dobindkey(fundamental_map, "resize-window-left", key_asleft);
	if (key_aup)
		dobindkey(fundamental_map, "windmove-up", key_aup);
	if (key_adown)
		dobindkey(fundamental_map, "windmove-down", key_adown);
	if (key_aright)
		dobindkey(fundamental_map, "windmove-right", key_aright);
	if (key_aleft)
		dobindkey(fundamental_map, "windmove-left", key_aleft);
	/* ESC and then the arrow key, where the terminal keeps M-up */
	bindesc("windmove-up", key_up);
	bindesc("windmove-down", key_down);
	bindesc("windmove-right", key_right);
	bindesc("windmove-left", key_left);

	if (key_cpgup)
		dobindkey(fundamental_map, "beginning-of-buffer", key_cpgup);
	if (key_cpgdn)
		dobindkey(fundamental_map, "end-of-buffer", key_cpgdn);
	if (key_chome)
		dobindkey(fundamental_map, "beginning-of-buffer", key_chome);
	if (key_cend)
		dobindkey(fundamental_map, "end-of-buffer", key_cend);

	/* C-x and an arrow key, or C-arrow, cycle through the buffers */
	bindcx("previous-buffer", key_left);
	bindcx("previous-buffer", key_cleft);
	bindcx("previous-buffer", "\eOd");
	bindcx("next-buffer", key_right);
	bindcx("next-buffer", key_cright);
	bindcx("next-buffer", "\eOc");
	/* The M-g prefix from newer GNU Emacs; C-x g remains for goto-line */
	dobindkey(fundamental_map, "goto-line", "\egg");
	dobindkey(fundamental_map, "goto-line", "\eg\eg");
	dobindkey(fundamental_map, "goto-char", "\egc");
	dobindkey(fundamental_map, "move-to-column", "\eg\t");
#ifdef ENABLE_COMPILE_GREP
	dobindkey(fundamental_map, "next-error", "\egn");
	dobindkey(fundamental_map, "next-error", "\eg\en");
	dobindkey(fundamental_map, "previous-error", "\egp");
	dobindkey(fundamental_map, "previous-error", "\eg\ep");
#endif

	/* Shift and an arrow key mark text, like in GNU Emacs */
	funmap_add(shiftleft, "shift-backward-char", 0);
	funmap_add(shiftright, "shift-forward-char", 0);
	funmap_add(shiftup, "shift-previous-line", 0);
	funmap_add(shiftdown, "shift-next-line", 0);
	funmap_add(shifthome, "shift-beginning-of-line", 0);
	funmap_add(shiftend, "shift-end-of-line", 0);
	funmap_add(shiftpgup, "shift-scroll-down", 0);
	funmap_add(shiftpgdn, "shift-scroll-up", 0);
	funmap_add(shiftbword, "shift-backward-word", 0);
	funmap_add(shiftfword, "shift-forward-word", 0);
	funmap_add(shiftbpara, "shift-backward-paragraph", 0);
	funmap_add(shiftfpara, "shift-forward-paragraph", 0);
	dobindkey(fundamental_map, "shift-backward-char", key_shiftleft);
	dobindkey(fundamental_map, "shift-forward-char", key_shiftright);
	dobindkey(fundamental_map, "shift-previous-line", key_shiftup);
	dobindkey(fundamental_map, "shift-next-line", key_shiftdown);
	dobindkey(fundamental_map, "shift-beginning-of-line", key_shifthome);
	dobindkey(fundamental_map, "shift-end-of-line", key_shiftend);
	dobindkey(fundamental_map, "shift-scroll-down", key_shiftpgup);
	dobindkey(fundamental_map, "shift-scroll-up", key_shiftpgdn);
	dobindkey(fundamental_map, "shift-backward-word", key_csleft);
	dobindkey(fundamental_map, "shift-forward-word", key_csright);
	dobindkey(fundamental_map, "shift-backward-paragraph", key_csup);
	dobindkey(fundamental_map, "shift-forward-paragraph", key_csdown);

	/* IBM CUA copy, and C-Delete as kill-word */
	dobindkey(fundamental_map, "copy-region-as-kill", key_cins);
	dobindkey(fundamental_map, "kill-word", key_cdel);

	/* rxvt and urxvt */
	for (i = 0; i < NELEMS(rxvtkeys); i++)
		dobindkey(fundamental_map, rxvtkeys[i].func, rxvtkeys[i].seq);

	/* Check for $TERM specific .mg startup file */
	if ((cp = getenv("TERM")) != NULL &&
	    (ffp = startupfile(cp, NULL, file, sizeof(file))) != NULL) {
		if (load(ffp, file) != TRUE)
			ewprintf("Error reading key initialization file");
		(void)ffclose(ffp, NULL);
	}
	if (keypad_xmit)
		/* turn on keypad */
		putpad(keypad_xmit, 1);
}

/*
 * Clean up the keyboard -- called by tttidy()
 */
void
ttykeymaptidy(void)
{
	if (keypad_local)
		/* turn off keypad */
		putpad(keypad_local, 1);
}
