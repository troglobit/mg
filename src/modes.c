/*	$OpenBSD: modes.c,v 1.22 2023/04/17 09:49:04 op Exp $	*/

/* This file is in the public domain. */

/*
 * Commands to toggle modes.   Without an argument, these functions will
 * toggle the given mode.  A negative or zero argument will turn the mode
 * off.  A positive argument will turn the mode on.
 */

#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"

int	 defb_nmodes = 0;
struct maps_s	*defb_modes[PBMODES] = { &fundamental_mode };
int	 defb_flag = 0;

/*
 * True when the buffer has the named mode enabled.
 */
int
buf_hasmode(struct buffer *bp, const char *name)
{
	struct maps_s	*m;
	int	 i;

	if ((m = name_mode(name)) == NULL)
		return (FALSE);
	for (i = 0; i <= bp->b_nmodes; i++)
		if (bp->b_modes[i] == m)
			return (TRUE);
	return (FALSE);
}

/*
 * The mode that names the buffer: the last one that is not merely a
 * qualifier, or fundamental when there is no other.
 */
struct maps_s *
buf_major(struct buffer *bp)
{
	struct maps_s	*m = bp->b_modes[0];
	int		 i;

	for (i = 1; i <= bp->b_nmodes; i++)
		if (!bp->b_modes[i]->p_minor)
			m = bp->b_modes[i];
	return (m);
}

/*
 * Set, clear, or toggle a buffer flag, on the defaults while the
 * startup file is being read and on the current buffer otherwise.
 */
void
modeflag(int bit, int on)
{
	int	 flag = inrc ? defb_flag : curbp->b_flag;

	if (on < 0)
		flag ^= bit;
	else if (on)
		flag |= bit;
	else
		flag &= ~bit;

	if (inrc)
		defb_flag = flag;
	else
		curbp->b_flag = flag;
}

/*
 * Set the tab width a mode wants, on the defaults while the startup
 * file is being read and on the current buffer otherwise.
 */
void
modetabw(int n)
{
	if (inrc)
		defb_tabw = n;
	else
		curbp->b_tabw = n;
}

void
modefillcol(int n)
{
	if (inrc)
		defb_fillcol = n;
	else
		curbp->b_fillcol = n;
}

/*
 * A buffer has one major mode: take it off modes[1..nmodes], so that
 * another can take its place, the minor ones staying.  The number of
 * modes left.
 */
static int
dropmajor(struct maps_s **modes, int nmodes)
{
	int	 i, j;

	for (i = j = 1; i <= nmodes; i++)
		if (modes[i]->p_minor)
			modes[j++] = modes[i];
	return (j - 1);
}

/*
 * A mode named in the startup file is meant for the files opened
 * afterwards, not for *scratch*, which is the only buffer there is
 * at the time, so it goes on the defaults instead.
 */
int
changemode(int f, int n, char *newmode)
{
	int	 i, nmodes;
	struct maps_s	*m, **modes;
	struct mgwin	*wp;

	if ((m = name_mode(newmode)) == NULL) {
		dobeep();
		ewprintf("Can't find mode %s", newmode);
		return (FALSE);
	}
	if (inrc) {
		modes = defb_modes;
		nmodes = defb_nmodes;
	} else {
		modes = curbp->b_modes;
		nmodes = curbp->b_nmodes;
	}
	if (!(f & FFARG)) {
		for (i = 0; i <= nmodes; i++)
			if (modes[i] == m) {
				/* mode already set */
				n = 0;
				break;
			}
	}
	if (n > 0) {
		for (i = 0; i <= nmodes; i++)
			if (modes[i] == m)
				/* mode already set */
				return (TRUE);
		if (!m->p_minor)
			nmodes = dropmajor(modes, nmodes);
		if (nmodes >= PBMODES - 1) {
			dobeep();
			ewprintf("Too many modes");
			return (FALSE);
		}
		modes[++nmodes] = m;
	} else {
		/* fundamental is modes[0] and can't be unset */
		for (i = 1; i <= nmodes && m != modes[i]; i++)
			;
		if (i > nmodes)
			return (TRUE);	/* mode wasn't set */
		for (; i < nmodes; i++)
			modes[i] = modes[i + 1];
		nmodes--;
	}
	if (inrc)
		defb_nmodes = nmodes;
	else
		curbp->b_nmodes = nmodes;
	/* the modes decide the syntax highlighting, redraw */
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp->w_bufp == curbp)
			wp->w_rflag |= WFMODE | WFFULL;
	return (TRUE);
}

#ifndef ENABLE_COMPILE_GREP
/*
 * What a mode's build and test commands run into without grep.c.
 */
int
compile_command(int f, const char *command, const char *dir)
{
	return (dobeep_msg("Built without compile mode"));
}

int
compile_prompt(int f, const char *dir)
{
	return (dobeep_msg("Built without compile mode"));
}

int
compile_run(const char *name, const char *command, const char *dir)
{
	return (dobeep_msg("Built without compile mode"));
}
#endif

int
indentmode(int f, int n)
{
	return (changemode(f, n, "indent"));
}

int
fillmode(int f, int n)
{
	return (changemode(f, n, "fill"));
}

/* Frame and draw anew the windows that show the current buffer. */
static void
reframe(void)
{
	struct mgwin	*wp;

	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp->w_bufp == curbp)
			wp->w_rflag |= WFFRAME | WFFULL;
}

/*
 * Toggle a mode that changes how much text fits in a window, so the
 * windows showing the buffer must be framed again.
 */
static int
reframemode(int f, int n, char *name)
{
	if (changemode(f, n, name) != TRUE)
		return (FALSE);
	reframe();
	return (TRUE);
}

/*
 * Wrap a line too long for the window onto the lines below it,
 * rather than truncating it at the right edge.
 */
int
wrapmode(int f, int n)
{
	return (reframemode(f, n, "wrap"));
}

/*
 * Wrap the long lines at the blanks between words, and let the keys
 * for a line work on a row of the screen, see visual.c.
 */
int
visuallinemode(int f, int n)
{
	return (reframemode(f, n, "visual-line"));
}

/*
 * Break the rows of a wrapped line after a blank, where it has one,
 * and not in the middle of a word.  A setting of the buffer, for the
 * modes that wrap: line-wrap-mode leaves it off.
 */
int
wordwrap(int f, int n)
{
	modeflag(BFWORDWRAP, (f & FFARG) ? n > 0 : -1);
	if (inrc)
		return (TRUE);
	reframe();
	ewprintf("Word wrap %sabled", (curbp->b_flag & BFWORDWRAP) ?
	    "en" : "dis");
	return (TRUE);
}

/*
 * Show the number of each line in a gutter at the left of the text.
 */
int
linummode(int f, int n)
{
	return (reframemode(f, n, "linum"));
}

int
notabmode(int f, int n)
{
	if (changemode(f, n, "notab") == FALSE)
		return (FALSE);
	modeflag(BFNOTAB, (f & FFARG) ? n > 0 : -1);
	return (TRUE);
}

int
overwrite_mode(int f, int n)
{
	if (changemode(f, n, "overwrite") == FALSE)
		return (FALSE);
	modeflag(BFOVERWRITE, (f & FFARG) ? n > 0 : -1);
	return (TRUE);
}

int
set_default_mode(int f, int n)
{
	int	 i;
	struct maps_s	*m;
	char	 modebuf[32], *bufp;

	if ((bufp = eread("Set Default Mode: ", modebuf, sizeof(modebuf),
	    EFNEW)) == NULL)
		return (ABORT);
	else if (bufp[0] == '\0')
		return (FALSE);
	if ((m = name_mode(modebuf)) == NULL) {
		dobeep();
		ewprintf("can't find mode %s", modebuf);
		return (FALSE);
	}
	if (!(f & FFARG)) {
		for (i = 0; i <= defb_nmodes; i++)
			if (defb_modes[i] == m) {
				/* mode already set */
				n = 0;
				break;
			}
	}
	if (n > 0) {
		for (i = 0; i <= defb_nmodes; i++)
			if (defb_modes[i] == m)
				/* mode already set */
				return (TRUE);
		if (!m->p_minor)
			defb_nmodes = dropmajor(defb_modes, defb_nmodes);
		if (defb_nmodes >= PBMODES - 1) {
			dobeep();
			ewprintf("Too many modes");
			return (FALSE);
		}
		defb_modes[++defb_nmodes] = m;
	} else {
		/* fundamental is defb_modes[0] and can't be unset */
		for (i = 1; i <= defb_nmodes && m != defb_modes[i]; i++);
		if (i > defb_nmodes)
			/* mode was not set */
			return (TRUE);
		for (; i < defb_nmodes; i++)
			defb_modes[i] = defb_modes[i + 1];
		defb_nmodes--;
	}
	if (strcmp(modebuf, "overwrite") == 0) {
		if (n <= 0)
			defb_flag &= ~BFOVERWRITE;
		else
			defb_flag |= BFOVERWRITE;
	}
	if (strcmp(modebuf, "notab") == 0) {
		if (n <= 0)
			defb_flag &= ~BFNOTAB;
		else
			defb_flag |= BFNOTAB;
	}
	return (TRUE);
}
