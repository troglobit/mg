/* This file is in the public domain. */

/*
 * xterm-mouse-mode: the mouse of the terminal moves dot, marks a
 * region and scrolls.  The terminal reports a button with the SGR
 * sequence ESC [ < button ; column ; row M, or m when it is let go;
 * the ESC [ < is bound to mouse-event, which reads the rest.
 */

#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"
#include "macro.h"
#include "ttydef.h"

#define MOUSE_WHEEL	64	/* button bits: a wheel, with 1 for down */
#define MOUSE_MOVE	32	/* the mouse moved, a button held */
#define MOUSE_FOLLOW	(8 | 16)	/* with meta or control held */
#define MOUSE_LINES	3	/* lines a notch of the wheel scrolls */

static int	 mouse_on;

/* Have the terminal report the mouse, or stop it, in xterm-mouse-mode. */
void
mouse_tty(int on)
{
	if (!mouse_on)
		return;
	putpad(on ? "\033[?1000h\033[?1006h" : "\033[?1006l\033[?1000l", 1);
	ttflush();
}

static int
mousemode(int f, int n)
{
	mouse_tty(FALSE);
	mouse_on = (f & FFARG) ? n > 0 : !mouse_on;
	mouse_tty(TRUE);
	ewprintf("Mouse mode %sabled", mouse_on ? "en" : "dis");
	return (TRUE);
}

/*
 * Read the rest of a mouse report: the three numbers into num, and
 * the M or m that ends it as the result.
 */
static int
mouse_read(int *num)
{
	int	 c, i = 0;

	num[0] = num[1] = num[2] = 0;
	while ((c = getkey(FALSE)) != 'M' && c != 'm') {
		if (c == ';')
			i++;
		else if (c >= '0' && c <= '9' && i < 3)
			num[i] = num[i] * 10 + c - '0';
		else if (c != ';')
			break;		/* not a report after all */
	}
	return (c);
}

/* Read a mouse report and drop it, at a prompt. */
void
mouse_skip(void)
{
	int	 num[3];

	(void)mouse_read(num);
}

/* Move dot of wp to the text drawn at row and col of the screen. */
static void
mouse_dot(struct mgwin *wp, int row, int col)
{
	struct line	*lp;

	wp->w_doto = winpos(wp, row, col, &wp->w_dotp);
	wp->w_dotline = 1;
	for (lp = bfirstlp(wp->w_bufp); lp != wp->w_dotp; lp = lforw(lp))
		wp->w_dotline++;
	wp->w_rflag |= WFMOVE;
}

/*
 * A button of the mouse.  The left one selects the window it is
 * pressed in and moves dot there; let go somewhere else in the window,
 * the text in between is the region.  The wheel scrolls the window
 * under it.
 */
int
mouseevent(int f, int n)
{
	static struct mgwin	*presswp;
	struct mgwin	*owp = curwp, *wp;
	int	 c, col, num[3], row, text;

	if (inmacro)
		return (TRUE);
	c = mouse_read(num);
	col = num[1] - 1;
	row = num[2] - 1;
#ifdef ENABLE_MENU
	if (menu_mouse(c == 'M', num[0], row, col))
		return (TRUE);
#endif
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (row >= wp->w_toprow && row <= wp->w_toprow + wp->w_ntrows &&
		    col >= wp->w_leftcol && col < wp->w_leftcol + wp->w_ntcols)
			break;
	if (wp == NULL || (c != 'M' && c != 'm'))
		return (TRUE);
	text = row < wp->w_toprow + wp->w_ntrows;	/* not the mode line */

	if (num[0] & MOUSE_WHEEL) {
		curwp = wp;
		curbp = wp->w_bufp;
		if (num[0] & 1)
			(void)forwpage(FFARG | FFRAND, MOUSE_LINES);
		else
			(void)backpage(FFARG | FFRAND, MOUSE_LINES);
		curwp = owp;
		curbp = owp->w_bufp;
		return (TRUE);
	}
	if ((num[0] & (3 | MOUSE_MOVE)) != 0)
		return (TRUE);		/* not the left button */

	if (c == 'M') {
		mark_deactivate(wp);
		/* before wp is current: lbound is of the window that is */
		if (text)
			mouse_dot(wp, row, col);
		curwp = wp;
		curbp = wp->w_bufp;
		presswp = NULL;
		if (text && (num[0] & MOUSE_FOLLOW))
			return (ffap(FFRAND, 1));
		if (text) {
			isetmark();
			presswp = wp;
		}
	} else if (wp == presswp && wp == curwp && text) {
		mouse_dot(wp, row, col);
		if (wp->w_dotp != wp->w_markp || wp->w_doto != wp->w_marko) {
			wp->w_markact = TRUE;
			wp->w_rflag |= WFFULL;
			thisflag |= CFMARK;
		}
	}
	return (TRUE);
}

void
mouse_init(void)
{
	mouse_on = !secure && !singlefile && !batch;
	funmap_add(mousemode, "xterm-mouse-mode", 0);
	funmap_add(mouseevent, "mouse-event", 0);
	dobindkey(fundamental_map, "mouse-event", "\\e[<");
}
