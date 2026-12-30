/*	$OpenBSD: display.c,v 1.52 2023/04/21 13:39:37 op Exp $	*/

/* This file is in the public domain. */

/*
 * The functions in this file handle redisplay. The
 * redisplay system knows almost nothing about the editing
 * process; the editing functions do, however, set some
 * hints to eliminate a lot of the grinding. There is more
 * that can be done; the "vtputc" interface is a real
 * pig.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ttydef.h"
#include "def.h"
#include "kbd.h"

/*
 * A video structure always holds
 * an array of display cells whose length is equal to
 * the longest line possible. v_text is allocated
 * dynamically to fit the screen width.  A cell holds one
 * column: a byte in single-byte locales, a codepoint in
 * UTF-8 locales, or VCONT after a double-width codepoint.
 */
struct video {
	short	v_hash;		/* Hash code, for compares.	 */
	short	v_flag;		/* Flag word.			 */
	short	v_color;	/* Color of the line.		 */
	int	v_cost;		/* Cost of display.		 */
	int	*v_text;	/* The actual display cells.	 */
};

#define VFCHG	0x0001			/* Changed.			 */
#define VFHBAD	0x0002			/* Hash and cost are bad.	 */
#define VFEXT	0x0004			/* extended line (beyond ncol)	 */

/*
 * Cell attributes, riding above the at most 21 bit codepoints in
 * the same int: a syntax class in the VSYN bits, and VREV on cells
 * inside the region between mark and dot, drawn in reverse video.
 */
#define VSYNSHIFT	24
#define VSYNMASK	0x0f000000
#define VREV		0x40000000
#define VLINKBIT	0x20000000	/* in a URL, see ulink() */
#define VATTRMASK	(VSYNMASK | VREV | VLINKBIT)
/* Zero codepoint payload is reserved: vtputc() escapes control bytes.
 * Strip VATTRMASK before testing for a continuation cell. */
#define VCONT		0

/*
 * SCORE structures hold the optimal
 * trace trajectory, and the cost of redisplay, when
 * the dynamic programming redisplay code is used.
 */
struct score {
	int	s_itrace;	/* "i" index for track back.	 */
	int	s_jtrace;	/* "j" index for trace back.	 */
	int	s_cost;		/* Display cost.		 */
};

void	vtmove(int, int);
void	vtputc(int, struct mgwin *);
void	vtpute(int, struct mgwin *);
void	vtputl(struct line *, struct mgwin *, int, int);
void	vtputel(struct line *, struct mgwin *, int, int);
int	vtputs(const char *, struct mgwin *);
void	vteeol(void);
void	updext(int, int);
void	modeline(struct mgwin *, int);
void	setscores(int, int);
void	traceback(int, int, int, int);
void	ucopy(struct video *, struct video *);
void	uline(int, struct video *, struct video *);
void	hash(struct video *);


int	sgarbf = TRUE;		/* TRUE if screen is garbage.	 */
int	vtrow = HUGE;		/* Virtual cursor row.		 */
int	vtcol = HUGE;		/* Virtual cursor column.	 */
int	tthue = CNONE;		/* Current color.		 */
int	ttrow = HUGE;		/* Physical cursor row.		 */
int	ttcol = HUGE;		/* Physical cursor column.	 */
int	tttop = HUGE;		/* Top of scroll region.	 */
int	ttbot = HUGE;		/* Bottom of scroll region.	 */
int	lbound = 0;		/* leftmost bound of the current */
				/* line being displayed		 */

struct video	**vscreen;		/* Edge vector, virtual.	 */
struct video	**pscreen;		/* Edge vector, physical.	 */
struct video	 *video;		/* Actual screen data.		 */
struct video	  blanks;		/* Blank line image.		 */

/*
 * This matrix is written as an array because
 * we do funny things in the "setscores" routine, which
 * is very compute intensive, to make the subscripts go away.
 * It would be "SCORE	score[NROW][NROW]" in old speak.
 * Look at "setscores" to understand what is up.
 */
struct score *score;			/* [NROW * NROW] */

static int	 linenos = TRUE;
static int	 colnos  = TRUE;
int		 timesh  = FALSE;

static int	 visual_mark = TRUE;	/* draw region after set-mark	*/
static int	 font_lock = TRUE;	/* syntax highlighting		*/
static int	 search_hl = TRUE;	/* highlight search matches	*/

static int	 vtattr = 0;		/* attributes of current byte	*/

/*
 * Column bounds of the window being rendered.  Windows can sit side
 * by side, so the virtual display writers must stay inside
 * [vtleft, vtright) and leave the neighbor's cells alone.
 */
static int	 vtleft = 0;
static int	 vtright = 0;

/*
 * Whether the window being rendered wraps a line too long for it onto
 * the rows below, and the last row it may spill into.
 */
static int	 vtwrap = 0;
static int	 vtbot = 0;

/*
 * The offset vtputl() starts a line at: past zero for the top line of
 * a window that begins partway into it, see topoff().
 */
static int	 vtskip = 0;

/*
 * The gutter of line numbers the window being rendered has left of
 * vtleft, and the number of the line on its top row.
 */
static int	 vtgut = 0;
static int	 vttopln = 1;

/*
 * The window owning the extended line, if any.  The VFEXT row flag
 * is shared between side by side windows, so only the strip that
 * drew the extension may de-extend it.
 */
static struct mgwin *extwp = NULL;

/*
 * True when the buffer shown in wp is in the mode called name.  The
 * mode is looked up once, into m; b_modes is a handful of pointers
 * to walk.
 */
static int
inmode(struct mgwin *wp, struct maps_s **m, const char *name)
{
	struct buffer	*bp = wp->w_bufp;
	int		 i;

	if (*m == NULL && (*m = name_mode(name)) == NULL)
		return (0);
	for (i = 0; i <= bp->b_nmodes; i++)
		if (bp->b_modes[i] == *m)
			return (1);
	return (0);
}

/* Whether the buffer shown in wp is in visual line mode. */
static int
visual(struct mgwin *wp)
{
	static struct maps_s	*visualmode = NULL;

	return (inmode(wp, &visualmode, "visual-line"));
}

/*
 * Whether wp wraps a line too long for it onto the rows below, as
 * line wrap mode and visual line mode both do.
 */
static int
wrapped(struct mgwin *wp)
{
	static struct maps_s	*wrapmode = NULL;

	return (inmode(wp, &wrapmode, "wrap") || visual(wp));
}

/*
 * Whether a wrapping window breaks its rows after a blank, where
 * there is one, and not in the middle of a word.
 */
static int
wordwrapped(struct mgwin *wp)
{
	return ((wp->w_bufp->b_flag & BFWORDWRAP) != 0 || visual(wp));
}

/*
 * Columns the line numbers take at the left of wp, two digits and a
 * space at least: none when the buffer is not in linum mode, or the
 * window is too narrow to keep any text beside them.
 */
static int
gutterwidth(struct mgwin *wp)
{
	static struct maps_s	*linummode = NULL;
	int			 n, w;

	if (!inmode(wp, &linummode, "linum"))
		return (0);
	for (w = 3, n = wp->w_bufp->b_lines; n >= 100; n /= 10)
		w++;
	return (w + 1 < wp->w_ntcols ? w : 0);
}

/*
 * The columns of wp that hold text: the gutter takes the rest.
 */
static int
textcols(struct mgwin *wp)
{
	return (wp->w_ntcols - gutterwidth(wp));
}

/*
 * Only valid once the window is framed, since the line number of its
 * top row is found by walking dot back to it.
 */
static void
vtbounds(struct mgwin *wp)
{
	struct line	*lp;

	vtgut = gutterwidth(wp);
	vtleft = wp->w_leftcol + vtgut;
	vtright = wp->w_leftcol + wp->w_ntcols;
	vtwrap = wrapped(wp);
	vtbot = wp->w_toprow + wp->w_ntrows - 1;
	vttopln = wp->w_dotline;
	for (lp = wp->w_dotp; lp != wp->w_linep; lp = lback(lp))
		vttopln--;
}

/*
 * Put line number ln in the gutter of row, or clear it for 0: a row
 * a line wrapped onto, or one past the end of the buffer.
 */
static void
vtgutter(int row, int ln)
{
	int	*cells = vscreen[row]->v_text;
	int	 i;

	for (i = vtleft - vtgut; i < vtleft; i++)
		cells[i] = ' ';
	for (i = vtleft - 2; i >= vtleft - vtgut && ln > 0; i--, ln /= 10)
		cells[i] = '0' + ln % 10;
}

/*
 * The columns a wrapping window has for text: the last one carries the
 * marker that says the line goes on below.
 */
static int
vtusable(int ntcols)
{
	return (ntcols > 1 ? ntcols - 1 : 1);
}

/*
 * The column text stops at.  A wrapping window keeps the last one for
 * the continuation marker.
 */
static int
vtedge(void)
{
	if (vtwrap && vtright - vtleft > 1)
		return (vtright - 1);
	return (vtright);
}

/*
 * Where the row of lp that starts at offset start ends in wp: the
 * offset the next row starts at, or the length of the line when the
 * row holds the rest of it.  A character that does not fit moves to
 * the next row whole, the way the writers place it; dividing the
 * width would put double-width text a row out.  With word wrap the
 * row ends after its last blank, when it has one: a word longer than
 * the row is cut at the edge all the same.
 */
int
rowend(struct line *lp, struct mgwin *wp, int start)
{
	int	 brk = start, c = 0, i, len, usable, w, word;

	if (!wrapped(wp))
		return (llength(lp));
	usable = vtusable(textcols(wp));
	word = wordwrapped(wp);
	for (i = start; i < llength(lp); i += len) {
		w = charcols(lp, i, c, wp->w_bufp->b_tabw, &len);
		/* a character wider than the row has it to itself */
		if (c + w > usable && i > start)
			return (brk > start ? brk : i);
		c += w;
		if (word && (lgetc(lp, i) == ' ' || lgetc(lp, i) == '\t'))
			brk = i + len;
	}
	return (llength(lp));
}

/*
 * The offset the row of lp that shows offset o starts at.  Dot
 * sitting where a row ran out belongs at the start of the next one,
 * where the character it precedes is drawn.
 */
int
rowstart(struct line *lp, struct mgwin *wp, int o)
{
	int	 end, start = 0;

	while ((end = rowend(lp, wp, start)) < llength(lp) && end <= o)
		start = end;
	return (start);
}

/*
 * The column offset o is drawn at in the row that starts at start.
 */
int
rowcol(struct line *lp, struct mgwin *wp, int start, int o)
{
	int	 c = 0, i, len;

	for (i = start; i < o && i < llength(lp); i += len)
		c += charcols(lp, i, c, wp->w_bufp->b_tabw, &len);
	return (c);
}

/*
 * The offset drawn at column col of the row that starts at start.
 * Past the text of the row that is its last character, or the end
 * of the line on the last row.
 */
int
rowbyte(struct line *lp, struct mgwin *wp, int start, int col)
{
	int	 c = 0, end, i, len, off = start;

	end = rowend(lp, wp, start);
	for (i = start; i < end; i += len) {
		c += charcols(lp, i, c, wp->w_bufp->b_tabw, &len);
		if (c > col)
			return (i);
		off = i;
	}
	return (end < llength(lp) ? off : end);
}

/*
 * Where offset o of lp falls once wrapped in wp, its column through
 * col.  Returns the row, counting from one, so the length of the line
 * gives the rows it takes.  At the end of a line the column kept for
 * the marker is free, since the last row carries none.
 */
static int
wraprows(struct line *lp, struct mgwin *wp, int o, int *col)
{
	int	 end, rows = 1, start = 0;

	while ((end = rowend(lp, wp, start)) < llength(lp) && end <= o) {
		start = end;
		rows++;
	}
	if (col != NULL)
		*col = rowcol(lp, wp, start, o);
	return (rows);
}

/*
 * The offset into the top line of wp that the first row of the
 * window starts at.  It is past zero when that line has more rows
 * than fit above dot: the window then starts partway into the line,
 * at one of its rows.  The offset goes with the line it was set for,
 * and is fitted to the rows the line has now, after an edit.
 */
int
topoff(struct mgwin *wp)
{
	struct line	*lp = wp->w_linep;
	int	 o = wp->w_wrapo;

	if (wp->w_wrapline != lp || o <= 0 || !wrapped(wp))
		return (0);
	return (rowstart(lp, wp, o < llength(lp) ? o : llength(lp)));
}

/*
 * The rows of the top line of wp that are above the window.
 */
int
toprows(struct mgwin *wp)
{
	struct line	*lp = wp->w_linep;
	int	 o = wp->w_wrapo;

	if (wp->w_wrapline != lp || o <= 0 || !wrapped(wp))
		return (0);
	return (wraprows(lp, wp, o < llength(lp) ? o : llength(lp), NULL) - 1);
}

/*
 * Make lp the top line of wp, with the first rows of it above the
 * window.
 */
void
settop(struct mgwin *wp, struct line *lp, int rows)
{
	int	 end, off = 0;

	while (rows-- > 0 && (end = rowend(lp, wp, off)) < llength(lp))
		off = end;
	wp->w_linep = wp->w_wrapline = lp;
	wp->w_wrapo = off;
}

/*
 * Whether dot is on one of the rows of wp, as framed now.
 */
int
dotshown(struct mgwin *wp)
{
	struct line	*lp;
	int	 row;

	row = -toprows(wp);
	for (lp = wp->w_linep; lp != wp->w_dotp; lp = lforw(lp)) {
		if (lp == wp->w_bufp->b_headp || row >= wp->w_ntrows)
			return (0);
		row += linerows(lp, wp);
	}
	if (wrapped(wp))
		row += wraprows(lp, wp, wp->w_doto, NULL) - 1;
	return (row >= 0 && row < wp->w_ntrows);
}

/*
 * The rows a line takes in wp: one, unless the window wraps and the
 * line is wider than it is, and none when it is folded away.
 */
int
linerows(struct line *lp, struct mgwin *wp)
{
	if (lhidden(lp))
		return (0);
	if (!wrapped(wp))
		return (1);
	return (wraprows(lp, wp, llength(lp), NULL));
}

/*
 * The text drawn at row and col of the screen, a spot in wp: the line
 * through lpp and its offset as the result.  Below the text that is
 * the end of the last line.
 */
int
winpos(struct mgwin *wp, int row, int col, struct line **lpp)
{
	struct line	*lp = wp->w_linep;
	int	 i, off, r;

	row -= wp->w_toprow - toprows(wp);
	while (lforw(lp) != wp->w_bufp->b_headp &&
	    row >= (r = linerows(lp, wp))) {
		row -= r;
		lp = lforw(lp);
	}
	*lpp = lp;
	if ((col -= wp->w_leftcol + gutterwidth(wp)) < 0)
		col = 0;
	if (!wrapped(wp)) {
		/* the line dot is on may be scrolled sideways */
		if (wp == curwp && lp == wp->w_dotp)
			col += lbound;
		return (row > 0 ? llength(lp) :
		    colbyte(lp, col, wp->w_bufp->b_tabw, NULL));
	}
	/* the row of the line that was hit, its last one when below it */
	for (off = 0; row > 0 && (i = rowend(lp, wp, off)) < llength(lp);
	    row--)
		off = i;
	return (row > 0 ? llength(lp) : rowbyte(lp, wp, off, col));
}

/*
 * The column between side by side windows, drawn by the one on its
 * left whenever it finishes a row.
 */
static void
vtdivider(void)
{
	if (vtright < ncol)
		vscreen[vtrow]->v_text[vtright] = '|';
}

/*
 * At the right edge with more to write: mark the row as continued and
 * step to the next when the window wraps and there is one left.
 */
static int
vtnextrow(void)
{
	if (!vtwrap || vtrow >= vtbot || vtright - vtleft < 2)
		return (0);
	vscreen[vtrow]->v_text[vtright - 1] = utf8_mode ? 0x21B5 : '\\';
	vtdivider();
	vtrow++;
	vtcol = vtleft;
	vtgutter(vtrow, 0);
	return (1);
}

/*
 * Syntax parser state for the window being rendered.  Lines fed to
 * vtputl()/vtputel() in buffer order thread the multiline comment
 * state from line to line; a line rendered out of order gets its
 * state by a scan from the top of the buffer.
 */
static struct {
	const struct syntax	*sy;
	struct buffer	*bp;
	struct line	*nextlp;
	int		 incom;
	char		*attr;
	int		 attrsz;
} vsyn;

/*
 * Region shown in the window being rendered, in line number and
 * byte offset pairs, start before end, or as a rectangle between
 * two columns on those lines.  Set up by hlsetup() and queried per
 * line with hlrange().
 */
static struct {
	int	 active;
	int	 sline, soff;
	int	 eline, eoff;
	int	 rect, c1, c2, tabw;
} hl;

/*
 * Search matches shown while isearch or query-replace runs, in the
 * window searched: the current match, on lp between so and eo, and
 * the others in view.  find() gives the next match on a line at or
 * after a byte offset.  Set with searchhl().
 */
#define MATCH_OTHER	1
#define MATCH_CUR	2
static struct {
	matchfn		 find;
	struct mgwin	*wp;
	struct line	*lp;
	int		 so, eo;
	char		*attr;
	int		 attrsz;
} vmatch;

/* Is macro recording enabled? */
extern int macrodef;

/*
 * Since we don't have variables (we probably should) these are command
 * processors for changing the values of mode flags.
 */
int
linenotoggle(int f, int n)
{
	if (f & FFARG)
		linenos = n > 0;
	else
		linenos = !linenos;

	sgarbf = TRUE;

	return (TRUE);
}

int
colnotoggle(int f, int n)
{
	if (f & FFARG)
		colnos = n > 0;
	else
		colnos = !colnos;

	sgarbf = TRUE;

	return (TRUE);
}

int
visualmark(int f, int n)
{
	if (f & FFARG)
		visual_mark = n > 0;
	else
		visual_mark = !visual_mark;
	ewprintf("Visual mark mode %sabled", visual_mark ? "en" : "dis");

	sgarbf = TRUE;

	return (TRUE);
}

/* Whether syntax highlighting is on, for its mark in the menu. */
int
fontlocked(void)
{
	return (font_lock);
}

#ifdef ENABLE_SYNTAX
int
fontlock(int f, int n)
{
	if (f & FFARG)
		font_lock = n > 0;
	else
		font_lock = !font_lock;
	ewprintf("Font lock mode %sabled", font_lock ? "en" : "dis");

	sgarbf = TRUE;

	return (TRUE);
}
#endif

int
searchhltoggle(int f, int n)
{
	if (f & FFARG)
		search_hl = n > 0;
	else
		search_hl = !search_hl;
	ewprintf("Search highlight mode %sabled", search_hl ? "en" : "dis");

	sgarbf = TRUE;

	return (TRUE);
}

/*
 * Show the matches find() gives in the current window, the one on
 * lp between so and eo as the current match, if lp is not NULL.  A
 * NULL find clears them; the main loop does so before each command.
 */
void
searchhl(matchfn find, struct line *lp, int so, int eo)
{
	struct mgwin	*wp;

	if (!search_hl)
		find = NULL;
	if (find == NULL && vmatch.find == NULL)
		return;
	/* vmatch.wp may be gone, only touch the windows still shown */
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp == vmatch.wp || (find != NULL && wp == curwp))
			wp->w_rflag |= WFFULL;
	vmatch.find = find;
	vmatch.wp = find != NULL ? curwp : NULL;
	vmatch.lp = lp;
	vmatch.so = so;
	vmatch.eo = eo;
}

/*
 * Mark the search matches on lp, when wp shows them: MATCH_OTHER on
 * the bytes of each match, MATCH_CUR on the current one.  Returns
 * the array, or NULL when the line has none.
 */
static char *
matchline(struct line *lp, struct mgwin *wp)
{
	char	*attr;
	int	 any, o, so, eo;

	if (vmatch.find == NULL || wp != vmatch.wp || llength(lp) == 0)
		return (NULL);
	if (llength(lp) > vmatch.attrsz) {
		if ((attr = realloc(vmatch.attr, llength(lp))) == NULL)
			return (NULL);
		vmatch.attr = attr;
		vmatch.attrsz = llength(lp);
	}
	attr = vmatch.attr;
	memset(attr, 0, llength(lp));
	any = 0;
	for (o = 0; o < llength(lp) && vmatch.find(lp, o, &so, &eo);
	    o = eo > so ? eo : so + 1) {
		if (eo > so) {
			memset(attr + so, MATCH_OTHER, eo - so);
			any = 1;
		}
	}
	if (lp == vmatch.lp && vmatch.so < vmatch.eo &&
	    vmatch.eo <= llength(lp)) {
		memset(attr + vmatch.so, MATCH_CUR, vmatch.eo - vmatch.so);
		any = 1;
	}
	return (any ? attr : NULL);
}

/*
 * The cell attributes of byte i of a line: reverse video alone for
 * the current search match, the match colours for the others, else
 * the syntax class, with reverse video inside the region [s, e).
 */
static int
cellattr(int i, int s, int e, const char *syn, const char *match)
{
	int	 a = (i >= s && i < e) ? VREV : 0;
	int	 link = syn != NULL && syn[i] == SYN_LINK ? VLINKBIT : 0;

	if (match != NULL && match[i] == MATCH_CUR)
		return (VREV | link);
	if (match != NULL && match[i] == MATCH_OTHER)
		return (a | link | SYN_MATCH << VSYNSHIFT);
	return (a | link | (syn != NULL ? syn[i] << VSYNSHIFT : 0));
}

/*
 * Prepare syntax highlighting for the window being rendered.
 */
static void
synsetup(struct mgwin *wp)
{
	vsyn.sy = font_lock ? syntax_lookup(wp->w_bufp) : NULL;
	vsyn.bp = wp->w_bufp;
	vsyn.nextlp = NULL;
}

/*
 * Mark the URLs on lp in attr, for uline() to make links of on a
 * terminal that has them, each ending where find-file-at-point ends
 * it.  The first one clears attr when clear is set.  Returns TRUE
 * when there is one.
 */
static int
synlinks(const struct line *lp, char *attr, int clear)
{
	const char	*s = ltext(lp);
	int	 beg, end, found = FALSE, len = llength(lp), text;

	for (beg = 0; beg + 8 < len; beg = end + 1) {
		end = beg;
		if (s[beg] != 'h' ||
		    (beg > 0 && isalnum((unsigned char)s[beg - 1])))
			continue;
		if (strncmp(s + beg, "http://", 7) == 0)
			text = beg + 7;
		else if (strncmp(s + beg, "https://", 8) == 0)
			text = beg + 8;
		else
			continue;
		while (end < len && (unsigned char)s[end] > ' ' &&
		    (unsigned char)s[end] < 0x7f &&
		    strchr(LINK_STOP, s[end]) == NULL)
			end++;
		while (end > text && strchr(LINK_TRIM, s[end - 1]) != NULL)
			end--;
		if (end == text)
			continue;
		if (clear && !found)
			memset(attr, SYN_NONE, len);
		memset(attr + beg, SYN_LINK, end - beg);
		found = TRUE;
	}
	return (found);
}

/*
 * Classify the bytes of lp for the display, threading the multiline
 * comment state when lines arrive in buffer order.  Returns the
 * attribute array, or NULL when the line has nothing to show.
 */
static char *
synline(struct line *lp)
{
	char	*attr;

	if (!font_lock)
		return (NULL);
	if (llength(lp) > vsyn.attrsz) {
		if ((attr = realloc(vsyn.attr, llength(lp))) == NULL) {
			vsyn.sy = NULL;
			return (NULL);
		}
		vsyn.attr = attr;
		vsyn.attrsz = llength(lp);
	}
	/* no rules for the buffer: only its links */
	if (vsyn.sy == NULL)
		return (synlinks(lp, vsyn.attr, TRUE) ? vsyn.attr : NULL);
	if (lp != vsyn.nextlp)
		vsyn.incom = syn_state(vsyn.sy, vsyn.bp, lp);
	vsyn.incom = syn_parse(vsyn.sy, lp, vsyn.incom, vsyn.attr);
	/* a merge conflict marker stands out in any language */
	if (conflict_marker(lp))
		memset(vsyn.attr, SYN_HEADING, llength(lp));
	(void)synlinks(lp, vsyn.attr, FALSE);
	vsyn.nextlp = lforw(lp);
	return (vsyn.attr);
}

/*
 * True when the region between mark and dot should be shown in
 * the given window.
 */
static int
hlactive(struct mgwin *wp)
{
	return (visual_mark && wp->w_markact && wp->w_markp != NULL);
}

/*
 * Prepare region drawing for the window being rendered: order the
 * mark and dot endpoints by line number and byte offset.
 */
static void
hlsetup(struct mgwin *wp)
{
	hl.active = hlactive(wp);
	if (!hl.active)
		return;
	if (wp->w_markline < wp->w_dotline ||
	    (wp->w_markline == wp->w_dotline &&
	     wp->w_marko <= wp->w_doto)) {
		hl.sline = wp->w_markline;
		hl.soff = wp->w_marko;
		hl.eline = wp->w_dotline;
		hl.eoff = wp->w_doto;
	} else {
		hl.sline = wp->w_dotline;
		hl.soff = wp->w_doto;
		hl.eline = wp->w_markline;
		hl.eoff = wp->w_marko;
	}
	hl.rect = wp->w_rect;
	if (hl.rect) {
		int	 cd, cm;

		hl.tabw = wp->w_bufp->b_tabw;
		cd = bytecol(wp->w_dotp, wp->w_doto, hl.tabw);
		cm = bytecol(wp->w_markp, wp->w_marko, hl.tabw);
		hl.c1 = cd < cm ? cd : cm;
		hl.c2 = cd < cm ? cm : cd;
	}
}

/*
 * Byte range [s, e) of the region on line lp, number ln.  Empty
 * unless the line is inside the region set up by hlsetup().
 */
static void
hlrange(struct line *lp, int ln, int *s, int *e)
{
	*s = *e = 0;
	if (!hl.active || ln < hl.sline || ln > hl.eline)
		return;
	if (hl.rect) {
		*s = colbyte(lp, hl.c1, hl.tabw, NULL);
		*e = colbyte(lp, hl.c2, hl.tabw, NULL);
		return;
	}
	*s = (ln == hl.sline) ? hl.soff : 0;
	*e = (ln == hl.eline) ? hl.eoff : llength(lp);
}

int
timetoggle(int f, int n)
{
	if (f & FFARG)
		timesh = n > 0;
	else
		timesh = !timesh;

	sgarbf = TRUE;

	return (TRUE);
}

/*
 * Mark the modelines for redraw once the clock reaches the next
 * minute, called while waiting for a key.  Returns TRUE if it did.
 */
int
timeupdate(void)
{
	static time_t	 last;
	time_t		 now;

	if (!timesh)
		return (FALSE);
	now = time(NULL) / 60;
	if (now == last)
		return (FALSE);
	last = now;
	upmodes(NULL);

	return (TRUE);
}

/*
 * Reinit the display data structures, this is called when the terminal
 * size changes.
 */
int
vtresize(int force, int newrow, int newcol)
{
	int	 i;
	int	 rowchanged, colchanged;
	static	 int first_run = 1;
	struct video	*vp;

	if (newrow < 1 || newcol < 1)
		return (FALSE);

	rowchanged = (newrow != nrow);
	colchanged = (newcol != ncol);

#define TRYREALLOCARRAY(a, n, m) do {				\
		void *tmp;					\
		if ((tmp = reallocarray((a), (n), (m))) == NULL) {\
			panic("out of memory in display code");	\
		}						\
		(a) = tmp;					\
	} while (0)

	/* No update needed */
	if (!first_run && !force && !rowchanged && !colchanged)
		return (TRUE);

	if (first_run)
		memset(&blanks, 0, sizeof(blanks));

	if (rowchanged || first_run) {
		int vidstart;

		/*
		 * This is not pretty.
		 */
		if (nrow == 0)
			vidstart = 0;
		else
			vidstart = 2 * (nrow - 1);

		/*
		 * We're shrinking, free some internal data.
		 */
		if (newrow < nrow) {
			for (i = 2 * (newrow - 1); i < 2 * (nrow - 1); i++) {
				free(video[i].v_text);
				video[i].v_text = NULL;
			}
		}

		TRYREALLOCARRAY(score, newrow, newrow * sizeof(struct score));
		TRYREALLOCARRAY(vscreen, (newrow - 1), sizeof(struct video *));
		TRYREALLOCARRAY(pscreen, (newrow - 1), sizeof(struct video *));
		TRYREALLOCARRAY(video, (newrow - 1), 2 * sizeof(struct video));

		/*
		 * Zero-out the entries we just allocated.
		 */
		for (i = vidstart; i < 2 * (newrow - 1); i++)
			memset(&video[i], 0, sizeof(struct video));

		/*
		 * Reinitialize vscreen and pscreen arrays completely.
		 */
		vp = &video[0];
		for (i = 0; i < newrow - 1; ++i) {
			vscreen[i] = vp;
			++vp;
			pscreen[i] = vp;
			++vp;
		}
	}
	if (rowchanged || colchanged || first_run) {
		for (i = 0; i < 2 * (newrow - 1); i++)
			TRYREALLOCARRAY(video[i].v_text, newcol,
			    sizeof(*video[i].v_text));
		TRYREALLOCARRAY(blanks.v_text, newcol,
		    sizeof(*blanks.v_text));
	}

	nrow = newrow;
	ncol = newcol;

	if (ttrow > nrow)
		ttrow = nrow;
	if (ttcol > ncol)
		ttcol = ncol;

	first_run = 0;
	return (TRUE);
}

#undef TRYREALLOCARRAY

/*
 * Initialize the data structures used
 * by the display code. The edge vectors used
 * to access the screens are set up. The operating
 * system's terminal I/O channel is set up. Fill the
 * "blanks" array with ASCII blanks. The rest is done
 * at compile time. The original window is marked
 * as needing full update, and the physical screen
 * is marked as garbage, so all the right stuff happens
 * on the first call to redisplay.
 */
void
vtinit(void)
{
	int	i;

	ttopen();
	ttinit();

	/*
	 * ttinit called ttresize(), which called vtresize(), so our data
	 * structures are setup correctly.
	 */

	blanks.v_color = CTEXT;
	for (i = 0; i < ncol; ++i)
		blanks.v_text[i] = ' ';
}

/*
 * Tidy up the virtual display system
 * in anticipation of a return back to the host
 * operating system. Right now all we do is position
 * the cursor to the last line, erase the line, and
 * close the terminal channel.
 */
void
vttidy(void)
{
	ttcolor(CTEXT);
	ttnowindow();		/* No scroll window.	 */
	ttmove(nrow - 1, 0);	/* Echo line.		 */
	tteeol();
	tttidy();
	ttflush();
	ttclose();
}

/*
 * Move the virtual cursor to an origin
 * 0 spot on the virtual display screen. I could
 * store the column as a character pointer to the spot
 * on the line, which would make "vtputc" a little bit
 * more efficient. No checking for errors.
 */
void
vtmove(int row, int col)
{
	vtrow = row;
	vtcol = col;
}

/* Replacing either half of a wide character must clear the other half. */
static void
vtmark(int col)
{
	int *cells = vscreen[vtrow]->v_text;
	int cp = cells[col] & ~VATTRMASK;

	if (utf8_mode) {
		if (cp == VCONT && col > vtleft &&
		    utf8_width(cells[col - 1] & ~VATTRMASK) == 2)
			cells[col - 1] = ' ' | (cells[col - 1] & VATTRMASK);
		else if (utf8_width(cp) == 2 && col + 1 < vtright)
			cells[col + 1] = ' ' | (cells[col + 1] & VATTRMASK);
	}
	cells[col] = '$';
}

/*
 * Write a character to the virtual display,
 * dealing with long lines and the display of unprintable
 * things like control characters. Also expand tabs every 8
 * columns. This code only puts printing characters into
 * the virtual display image. Special care must be taken when
 * expanding tabs. On a screen whose width is not a multiple
 * of 8, it is possible for the virtual cursor to hit the
 * right margin before the next tab stop is reached. This
 * makes the tab code loop if you are not careful.
 * Three guesses how we found this.
 */
void
vtputc(int c, struct mgwin *wp)
{
	struct video	*vp;
	int		 target;

	c &= 0xff;

	if (vtcol >= vtright)
		(void)vtnextrow();
	if (vtcol >= vtedge())
		(void)vtnextrow();
	vp = vscreen[vtrow];
	if (vtcol >= vtedge())
		vtmark(vtright - 1);
	else if (c == '\t') {
		target = vtleft + ntabstop(vtcol - vtleft,
		    wp->w_bufp->b_tabw);
		do {
			vtputc(' ', wp);
		} while (vtcol < vtedge() && vtcol < target);
	} else if (ISCTRL(c)) {
		vtputc('^', wp);
		vtputc(CCHR(c), wp);
	} else if (isprint(c))
		vp->v_text[vtcol++] = c | vtattr;
	else {
		char bf[5];

		snprintf(bf, sizeof(bf), "\\%o", c);
		vtputs(bf, wp);
	}
}

/*
 * Put the codepoint of a decoded UTF-8 sequence on the virtual
 * display.  Positions left of the display,
 * possible in extended lines, are tracked but not stored.
 */
static void
vtputcp(int cp)
{
	struct video	*vp;
	int		 i, width;

	width = utf8_width(cp);
	if (vtcol + width > vtedge())
		(void)vtnextrow();
	vp = vscreen[vtrow];
	if (vtcol + width > vtedge()) {
		if (vtcol < vtright)
			vp->v_text[vtright - 1] = ' ';
		vtmark(vtright - 1);
		vtcol = vtright;
	} else {
		if (vtcol >= vtleft) {
			vp->v_text[vtcol] = cp | vtattr;
			for (i = 1; i < width; i++)
				vp->v_text[vtcol + i] = VCONT | vtattr;
		} else if (vtcol + width > vtleft)
			vp->v_text[vtleft] = ' ' | vtattr;
		vtcol += width;
	}
}

#ifdef ENABLE_MENU
/*
 * Put the len bytes at s on the virtual display at row and col, over
 * what the windows drew there, in reverse video with rev and in the
 * syntax class cls.  Returns the column after them.  For the menu.
 */
int
vtover(int row, int col, const char *s, int len, int rev, int cls)
{
	struct video	*vp;
	int	*cells, a, cp, i, n, w;

	if (row < 0 || row >= nrow - 1 || col < 0)
		return (col);
	vp = vscreen[row];
	cells = vp->v_text;
	/* a mode line gives its standout to its cells, as modeline() */
	if (vp->v_color != CTEXT) {
		for (i = 0; i < ncol; i++)
			cells[i] |= VREV;
		vp->v_color = CTEXT;
	}
	a = (rev ? VREV : 0) | cls << VSYNSHIFT;
	for (i = 0; i < len; i += n, col += w) {
		n = w = 1;
		if (utf8_mode && (cp = utf8_decode(s + i, len - i, &n)) >= 0)
			w = utf8_width(cp);
		else
			cp = CHARMASK(s[i]);
		if (w < 1 || col + w > ncol)
			break;
		/* the half of a wide character left behind is blanked */
		if (col > 0 && (cells[col] & ~VATTRMASK) == VCONT)
			cells[col - 1] = ' ' | (cells[col - 1] & VATTRMASK);
		cells[col] = cp | a;
		if (w == 2)
			cells[col + 1] = VCONT | a;
	}
	if (col < ncol && (cells[col] & ~VATTRMASK) == VCONT)
		cells[col] = ' ' | (cells[col] & VATTRMASK);
	vp->v_flag |= VFCHG | VFHBAD;
	return (col);
}
#endif

/*
 * Write an entire line to the virtual display.  UTF-8 sequences
 * occupy one or two cells each; all other bytes go through
 * vtputc() as before.  Cells in the byte range [s, e) are marked
 * with the region attribute; pass s == e for no region.
 */
void
vtputl(struct line *lp, struct mgwin *wp, int s, int e)
{
	char	*attr, *match;
	int	 c, cp, i, len, next;

	attr = synline(lp);
	match = matchline(lp, wp);
	/* with word wrap a row ends before the edge, where rowend() says */
	next = vtwrap && wordwrapped(wp) ? rowend(lp, wp, vtskip) :
	    llength(lp);
	for (i = vtskip; i < llength(lp); ++i) {
		if (i == next) {
			vtattr = 0;
			while (vtcol < vtedge())
				vscreen[vtrow]->v_text[vtcol++] = ' ';
			if (!vtnextrow())
				vtcol = vtright;
			next = rowend(lp, wp, i);
		}
		vtattr = cellattr(i, s, e, attr, match);
		c = lgetc(lp, i);
		if (c >= 0x80 && (cp = utf8_get(lp, i, &len)) != -1) {
			vtputcp(cp);
			i += len - 1;
		} else
			vtputc(c, wp);
	}
	/* lines are folded away under it, when the mark fits the row */
	if (lhidden(lforw(lp)) && vtcol + 4 < vtright - 1) {
		vtattr = SYN_COMMENT << VSYNSHIFT;
		(void)vtputs(" ...", wp);
	}
	vtattr = 0;
}

/*
 * Put a character to the virtual screen in an extended line.  If we are not
 * yet on left edge, don't print it yet.  Check for overflow on the right
 * margin.
 */
void
vtpute(int c, struct mgwin *wp)
{
	struct video *vp;
	int target;

	c &= 0xff;

	if (vtcol >= vtright)
		(void)vtnextrow();
	if (vtcol >= vtedge())
		(void)vtnextrow();
	vp = vscreen[vtrow];
	if (vtcol >= vtedge())
		vtmark(vtright - 1);
	else if (c == '\t') {
		target = vtleft - lbound +
		    ntabstop(vtcol - vtleft + lbound, wp->w_bufp->b_tabw);
		do {
			vtpute(' ', wp);
		} while (vtcol < target && vtcol < vtright);
	} else if (ISCTRL(c) != FALSE) {
		vtpute('^', wp);
		vtpute(CCHR(c), wp);
	} else if (isprint(c)) {
		if (vtcol >= vtleft)
			vp->v_text[vtcol] = c | vtattr;
		++vtcol;
	} else {
		char bf[5], *cp;

		snprintf(bf, sizeof(bf), "\\%o", c);
		for (cp = bf; *cp != '\0'; cp++)
			vtpute(*cp, wp);
	}
}

/*
 * Write an entire line to the virtual display as an extended
 * line.  The UTF-8 counterpart of vtpute().  Cells in the byte
 * range [s, e) are marked with the region attribute.
 */
void
vtputel(struct line *lp, struct mgwin *wp, int s, int e)
{
	char	*attr, *match;
	int	 c, cp, i, len;

	attr = synline(lp);
	match = matchline(lp, wp);
	for (i = 0; i < llength(lp); ++i) {
		vtattr = cellattr(i, s, e, attr, match);
		c = lgetc(lp, i);
		if (c >= 0x80 && (cp = utf8_get(lp, i, &len)) != -1) {
			vtputcp(cp);
			i += len - 1;
		} else
			vtpute(c, wp);
	}
	vtattr = 0;
}

/*
 * Erase from the end of the software cursor to the end of the line on which
 * the software cursor is located. The display routines will decide if a
 * hardware erase to end of line command should be used to display this.
 */
void
vteeol(void)
{
	struct video *vp;

	vp = vscreen[vtrow];
	while (vtcol < vtright)
		vp->v_text[vtcol++] = ' ' | vtattr;
	vtdivider();
}

/*
 * Make sure that the display is
 * right. This is a three part process. First,
 * scan through all of the windows looking for dirty
 * ones. Check the framing, and refresh the screen.
 * Second, make sure that "currow" and "curcol" are
 * correct for the current window. Third, make the
 * virtual and physical screens the same.
 */
void
update(int modelinecolor)
{
	struct line	*lp;
	struct mgwin	*wp;
	struct video	*vp1;
	struct video	*vp2;
	int	 i, ln, s, e;
	int	 hflag;
	int	 currow, curcol, curleft;
	int	 offs, size;

	if (charswaiting())
		return;
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (lhidden(wp->w_dotp))
			foldreveal(wp->w_bufp, wp->w_dotp);
	if (sgarbf) {		/* must update everything */
		wp = wheadp;
		while (wp != NULL) {
			wp->w_rflag |= WFMODE | WFFULL;
			wp = wp->w_wndp;
		}
	}
	if (linenos || colnos) {
		wp = wheadp;
		while (wp != NULL) {
			wp->w_rflag |= WFMODE;
			wp = wp->w_wndp;
		}
	}
	hflag = FALSE;			/* Not hard. */
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp) {
		/*
		 * An active region follows dot around, so it must be
		 * redrawn on plain movement too.  An edit can recolor
		 * every line below it when the language has multiline
		 * comments, so those cannot take the one-line path.
		 */
		if (wp->w_rflag != 0 &&
		    (hlactive(wp) ||
		     ((wp->w_rflag & WFEDIT) && wrapped(wp)) ||
		     (font_lock && (wp->w_rflag & WFEDIT) &&
		      syn_multiline(wp->w_bufp))))
			wp->w_rflag |= WFFULL;

		/*
		 * Nothing to be done.
		 */
		if (wp->w_rflag == 0)
			continue;

		/* the offset into the top line is of that line only */
		if (wp->w_wrapline != wp->w_linep)
			wp->w_wrapline = NULL;

		/* the top line is one that shows */
		while (lhidden(wp->w_linep) &&
		    lback(wp->w_linep) != wp->w_bufp->b_headp)
			wp->w_linep = lback(wp->w_linep);

		if ((wp->w_rflag & WFFRAME) == 0 && dotshown(wp))
			goto out;
		/*
		 * Put the middle-line in place.
		 */
		i = wp->w_frame;
		if (i > 0) {
			--i;
			if (i >= wp->w_ntrows)
				i = wp->w_ntrows - 1;
		} else if (i < 0) {
			i += wp->w_ntrows;
			if (i < 0)
				i = 0;
		} else
			i = wp->w_ntrows / 2; /* current center, no change */

		/*
		 * Find the line.
		 */
		lp = wp->w_dotp;
		if (wrapped(wp))
			i -= wraprows(lp, wp, wp->w_doto, NULL) - 1;
		while ((i > 0 || lhidden(lp)) &&
		    lback(lp) != wp->w_bufp->b_headp) {
			lp = lback(lp);
			i -= linerows(lp, wp);
		}
		/*
		 * A top line with more rows than there is room for
		 * pushes dot down.  When that is off the window, the
		 * rows too many go above it instead.
		 */
		settop(wp, lp, 0);
		if (i < 0 && !dotshown(wp))
			settop(wp, lp, -i);
		wp->w_rflag |= WFFULL;	/* Force full.		 */
	out:
		lp = wp->w_linep;	/* Try reduced update.	 */
		i = wp->w_toprow;
		vtbounds(wp);
		if ((wp->w_rflag & ~WFMODE) == WFEDIT) {
			while (lp != wp->w_dotp) {
				i += linerows(lp, wp);
				lp = lforw(lp);
			}
			vscreen[i]->v_color = CTEXT;
			vscreen[i]->v_flag |= (VFCHG | VFHBAD);
			vtgutter(i, wp->w_dotline);
			vtmove(i, vtleft);
			synsetup(wp);
			vtputl(lp, wp, 0, 0);
			vteeol();
		} else if ((wp->w_rflag & (WFEDIT | WFFULL)) != 0) {
			hflag = TRUE;
			hlsetup(wp);
			synsetup(wp);
			ln = vttopln;
			vtskip = topoff(wp);
			while (i < wp->w_toprow + wp->w_ntrows) {
				for (; lhidden(lp); lp = lforw(lp))
					ln++;
				vscreen[i]->v_color = CTEXT;
				vscreen[i]->v_flag |= (VFCHG | VFHBAD);
				vtgutter(i, lp != wp->w_bufp->b_headp ? ln : 0);
				vtmove(i, vtleft);
				if (lp != wp->w_bufp->b_headp) {
					hlrange(lp, ln, &s, &e);
					vtputl(lp, wp, s, e);
					lp = lforw(lp);
					ln++;
				}
				vtskip = 0;
				vteeol();
				/* a wrapped line took the rows under it too */
				while (++i <= vtrow) {
					vscreen[i]->v_color = CTEXT;
					vscreen[i]->v_flag |= (VFCHG | VFHBAD);
				}
			}
		}
		if ((wp->w_rflag & WFMODE) != 0)
			modeline(wp, modelinecolor);
		wp->w_rflag = 0;
		wp->w_frame = 0;
	}
	lp = curwp->w_linep;	/* Cursor location. */
	currow = curwp->w_toprow - toprows(curwp);
	while (lp != curwp->w_dotp) {
		currow += linerows(lp, curwp);
		lp = lforw(lp);
	}
	curcol = getcolpos(curwp);
	curleft = curwp->w_leftcol + gutterwidth(curwp);
	if (wrapped(curwp)) {
		/* dot sits on one of the rows the line wrapped onto */
		currow += wraprows(curwp->w_dotp, curwp, curwp->w_doto,
		    &curcol) - 1;
		lbound = 0;
	} else if (curcol >= textcols(curwp) - 1) {	/* extended line. */
		/* flag we are extended and changed */
		vscreen[currow]->v_flag |= VFEXT | VFCHG;
		updext(currow, curcol);	/* and output extended line */
	} else
		lbound = 0;	/* not extended line */

	/*
	 * Make sure no lines need to be de-extended because the cursor is no
	 * longer on them.
	 */
	wp = wheadp;
	while (wp != NULL) {
		lp = wp->w_linep;
		i = wp->w_toprow;
		vtbounds(wp);
		hlsetup(wp);
		synsetup(wp);
		ln = vttopln;
		while (i < wp->w_toprow + wp->w_ntrows) {
			for (; lhidden(lp); lp = lforw(lp))
				ln++;
			if ((vscreen[i]->v_flag & VFEXT) && wp == extwp) {
				/* always flag extended lines as changed */
				vscreen[i]->v_flag |= VFCHG;
				if ((wp != curwp) || (lp != wp->w_dotp) ||
				    (curcol < textcols(curwp) - 1)) {
					vtmove(i, vtleft);
					hlrange(lp, ln, &s, &e);
					vtputl(lp, wp, s, e);
					vteeol();
					/* this line no longer is extended */
					vscreen[i]->v_flag &= ~VFEXT;
				}
			}
			lp = lforw(lp);
			ln++;
			++i;
		}
		/* if garbaged then fix up mode lines */
		if (sgarbf != FALSE)
			vscreen[i]->v_flag |= VFCHG;
		/* and onward to the next window */
		wp = wp->w_wndp;
	}

#ifdef ENABLE_MENU
	/* the menu goes over the windows, and the cursor into it */
	if (menu_draw(&i, &ln)) {
		currow = i;
		curcol = ln - curleft + lbound;
	}
#endif
	if (sgarbf != FALSE) {	/* Screen is garbage.	 */
		sgarbf = FALSE;	/* Erase-page clears.	 */
		tttop = HUGE;	/* Forget where you set. */
		ttbot = HUGE;	/* scroll region.	 */
		tthue = CNONE;	/* Color unknown.	 */
		if (epresf == FALSE) {
			ttmove(0, 0);
			tteeop();
		}
		for (i = 0; i < nrow - 1; ++i) {
			/* a prompt or message on the echo line stays */
			if (epresf != FALSE) {
				ttmove(i, 0);
				tteeol();
			}
			uline(i, vscreen[i], &blanks);
			ucopy(vscreen[i], pscreen[i]);
		}
		ttmove(currow, curleft + curcol - lbound);
		ttflush();
		return;
	}
	/* line scrolling moves both sides of side by side windows */
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp->w_ntcols != ncol)
			hflag = FALSE;
	if (hflag != FALSE) {			/* Hard update?		*/
		for (i = 0; i < nrow - 1; ++i) {/* Compute hash data.	*/
			hash(vscreen[i]);
			hash(pscreen[i]);
		}
		offs = 0;			/* Get top match.	*/
		while (offs != nrow - 1) {
			vp1 = vscreen[offs];
			vp2 = pscreen[offs];
			if (vp1->v_color != vp2->v_color
			    || vp1->v_hash != vp2->v_hash)
				break;
			uline(offs, vp1, vp2);
			ucopy(vp1, vp2);
			++offs;
		}
		if (offs == nrow - 1) {		/* Might get it all.	*/
			ttmove(currow, curleft + curcol - lbound);
			ttflush();
			return;
		}
		size = nrow - 1;		/* Get bottom match.	*/
		while (size != offs) {
			vp1 = vscreen[size - 1];
			vp2 = pscreen[size - 1];
			if (vp1->v_color != vp2->v_color
			    || vp1->v_hash != vp2->v_hash)
				break;
			uline(size - 1, vp1, vp2);
			ucopy(vp1, vp2);
			--size;
		}
		if ((size -= offs) == 0)	/* Get screen size.	*/
			panic("Illegal screen size in update");
		setscores(offs, size);		/* Do hard update.	*/
		traceback(offs, size, size, size);
		for (i = 0; i < size; ++i)
			ucopy(vscreen[offs + i], pscreen[offs + i]);
		ttmove(currow, curleft + curcol - lbound);
		ttflush();
		return;
	}
	for (i = 0; i < nrow - 1; ++i) {	/* Easy update.		*/
		vp1 = vscreen[i];
		vp2 = pscreen[i];
		if ((vp1->v_flag & VFCHG) != 0) {
			uline(i, vp1, vp2);
			ucopy(vp1, vp2);
		}
	}
	ttmove(currow, curleft + curcol - lbound);
	ttflush();
}

/*
 * Update a saved copy of a line,
 * kept in a video structure. The "vvp" is
 * the one in the "vscreen". The "pvp" is the one
 * in the "pscreen". This is called to make the
 * virtual and physical screens the same when
 * display has done an update.
 */
void
ucopy(struct video *vvp, struct video *pvp)
{
	vvp->v_flag &= ~VFCHG;		/* Changes done.	 */
	pvp->v_flag = vvp->v_flag;	/* Update model.	 */
	pvp->v_hash = vvp->v_hash;
	pvp->v_cost = vvp->v_cost;
	pvp->v_color = vvp->v_color;
	bcopy(vvp->v_text, pvp->v_text, ncol * sizeof(*vvp->v_text));
}

/*
 * updext: update the extended line which the cursor is currently on at a
 * column greater than the terminal width. The line will be scrolled right or
 * left to let the user see where the cursor is.
 */
void
updext(int currow, int curcol)
{
	struct line	*lp;			/* pointer to current line */
	int	 s, e, width;

	width = textcols(curwp);
	if (width < 2)
		return;

	/*
	 * calculate what column the left bound should be
	 * (force cursor into middle half of the window)
	 */
	lbound = curcol - (curcol % (width >> 1)) - (width >> 2);

	/*
	 * scan through the line outputting characters to the virtual screen
	 * once we reach the left edge
	 */
	vtbounds(curwp);
	extwp = curwp;
	vtmove(currow, vtleft - lbound);	/* start scanning offscreen */
	lp = curwp->w_dotp;			/* line to output */
	hlsetup(curwp);
	synsetup(curwp);
	hlrange(lp, curwp->w_dotline, &s, &e);
	vtputel(lp, curwp, s, e);		/* until the end-of-line */
	vteeol();				/* truncate the virtual line */
	vtmark(vtleft);
}

/*
 * Whether the terminal is sent links: not one that shows no
 * attributes, nor the Linux console, which may print them.
 */
static int
ulinks(void)
{
	static int	 links = -1;
	const char	*term;

	if (links == -1) {
		term = getenv("TERM");
		links = !batch && exit_attribute_mode != NULL &&
		    term != NULL && strncmp(term, "linux", 5) != 0 &&
		    strcmp(term, "dumb") != 0;
	}
	return (links);
}

/*
 * The attributes go from old to new at cell cp of the row vvp: end
 * the link of the terminal there, and start one when cp is in a URL,
 * with the OSC 8 escape sequence.  The URL is the whole run of link
 * cells around cp; one cut short at the edge of the screen, or the
 * end of one that started on the row above, is left alone.
 */
static void
ulink(const struct video *vvp, const int *cp, int old, int new)
{
	const int	*beg = cp, *end = cp, *last = &vvp->v_text[ncol - 1];
	const int	*p;

	if (!ulinks())
		return;
	if (old & VLINKBIT)
		putpad("\033]8;;\033\\", 1);
	if (!(new & VLINKBIT))
		return;
	while (beg > vvp->v_text && (beg[-1] & VLINKBIT))
		beg--;
	while (end <= last && (*end & VLINKBIT))
		end++;
	if (end > last || (end == last && (*last & ~VATTRMASK) != ' ') ||
	    end - beg < 8)
		return;
	for (p = beg; p < beg + 4; p++)
		if ((*p & ~VATTRMASK) != "http"[p - beg])
			return;
	putpad("\033]8;;", 1);
	for (p = beg; p < end; p++)
		ttputc(*p & ~VATTRMASK);
	putpad("\033\\", 1);
}

/*
 * Update a single line. This routine only
 * uses basic functionality (no insert and delete character,
 * but erase to end of line). The "vvp" points at the video
 * structure for the line on the virtual screen, and the "pvp"
 * is the same for the physical screen. Avoid erase to end of
 * line when updating CMODE color lines, because of the way that
 * reverse video works on most terminals.
 */
void
uline(int row, struct video *vvp, struct video *pvp)
{
	int   *cp1;
	int   *cp2;
	int   *cp3;
	int   *cp4;
	int   *cp5;
	int    nbflag;
	int    a, cur = 0;

	if (vvp->v_color != pvp->v_color) {	/* Wrong color, do a	 */
		ttmove(row, 0);			/* full redraw.		 */
#ifdef	STANDOUT_GLITCH
		if (pvp->v_color != CTEXT && magic_cookie_glitch >= 0)
			tteeol();
#endif
		ttcolor(vvp->v_color);
#ifdef	STANDOUT_GLITCH
		cp1 = &vvp->v_text[magic_cookie_glitch > 0 ? magic_cookie_glitch : 0];
		/*
		 * The odd code for magic_cookie_glitch==0 is to avoid
		 * putting the invisible glitch character on the next line.
		 * (Hazeltine executive 80 model 30)
		 */
		cp2 = &vvp->v_text[ncol - (magic_cookie_glitch >= 0 ?
		    (magic_cookie_glitch != 0 ? magic_cookie_glitch : 1) : 0)];
#else
		cp1 = &vvp->v_text[0];
		cp2 = &vvp->v_text[ncol];
#endif
		while (cp1 != cp2) {
			a = *cp1 & VATTRMASK;
			if (a != cur) {
				ulink(vvp, cp1, cur, a);
				cur = a;
				ttattr((a & VSYNMASK) >> VSYNSHIFT,
				    a & VREV);
			}
			ttcol += ttputcell(*cp1++ & ~VATTRMASK);
		}
		ulink(vvp, cp1, cur, 0);
		if (cur)
			ttattr(SYN_NONE, FALSE);
		ttcolor(CTEXT);
		return;
	}
	cp1 = &vvp->v_text[0];		/* Compute left match.	 */
	cp2 = &pvp->v_text[0];
	while (cp1 != &vvp->v_text[ncol] && cp1[0] == cp2[0]) {
		++cp1;
		++cp2;
	}
	if (cp1 == &vvp->v_text[ncol])	/* All equal.		 */
		return;
	nbflag = FALSE;
	cp3 = &vvp->v_text[ncol];	/* Compute right match.  */
	cp4 = &pvp->v_text[ncol];
	while (cp3[-1] == cp4[-1]) {
		--cp3;
		--cp4;
		if (cp3[0] != ' ')	/* Note non-blanks in	 */
			nbflag = TRUE;	/* the right match.	 */
	}
	/* a link is rewritten whole: the terminal has its URL per cell */
	while (cp1 > &vvp->v_text[0] && (cp1[-1] & VLINKBIT))
		--cp1;
	while (cp3 < &vvp->v_text[ncol] && (cp3[0] & VLINKBIT)) {
		++cp3;
		++cp4;
	}
	cp5 = cp3;			/* Is erase good?	 */
	if (nbflag == FALSE && vvp->v_color == CTEXT) {
		while (cp5 != cp1 && cp5[-1] == ' ')
			--cp5;
		/* Alcyon hack */
		if ((int) (cp3 - cp5) <= tceeol)
			cp5 = cp3;
	}
	/* Alcyon hack */
	ttmove(row, (int) (cp1 - &vvp->v_text[0]));
#ifdef	STANDOUT_GLITCH
	if (vvp->v_color != CTEXT && magic_cookie_glitch > 0) {
		if (cp1 < &vvp->v_text[magic_cookie_glitch])
			cp1 = &vvp->v_text[magic_cookie_glitch];
		if (cp5 > &vvp->v_text[ncol - magic_cookie_glitch])
			cp5 = &vvp->v_text[ncol - magic_cookie_glitch];
	} else if (magic_cookie_glitch < 0)
#endif
		ttcolor(vvp->v_color);
	while (cp1 != cp5) {
		a = *cp1 & VATTRMASK;
		if (a != cur) {
			ulink(vvp, cp1, cur, a);
			cur = a;
			ttattr((a & VSYNMASK) >> VSYNSHIFT, a & VREV);
		}
		ttcol += ttputcell(*cp1++ & ~VATTRMASK);
	}
	ulink(vvp, cp1, cur, 0);
	if (cur) {
		ttattr(SYN_NONE, FALSE);
		ttcolor(vvp->v_color);
	}
	if (cp5 != cp3)			/* Do erase.		 */
		tteeol();
}

/*
 * Output a mode name to the mode line, capitalized, report how long
 * it was.
 */
static int
vtputmode(const struct maps_s *m, struct mgwin *wp)
{
	vtputc(toupper((unsigned char)m->p_name[0]), wp);
	return (vtputs(&m->p_name[1], wp) + 1);
}

/*
 * Redisplay the mode line for the window pointed to by the "wp".
 * This is the only routine that has any idea of how the mode line is
 * formatted. You can change the modeline format by hacking at this
 * routine. Called by "update" any time there is a dirty window.  Note
 * that if STANDOUT_GLITCH is defined, first and last magic_cookie_glitch
 * characters may never be seen.
 */
void
modeline(struct mgwin *wp, int modelinecolor)
{
	int	n, md;
	struct maps_s *major;
	struct buffer *bp;
	char sl[21];		/* Overkill. Space for 2^64 in base 10. */
	int len;

	n = wp->w_toprow + wp->w_ntrows;	/* Location.		 */
	vscreen[n]->v_flag |= (VFCHG | VFHBAD);	/* Recompute, display.	 */
	vtbounds(wp);
	vtleft = wp->w_leftcol;		/* no gutter on the modeline */
	/*
	 * A narrow window can share this row with a neighbor's text,
	 * so the row color cannot be used; the standout comes from
	 * the per-cell attribute instead.
	 */
	if (wp->w_ntcols != ncol) {
		vscreen[n]->v_color = CTEXT;
		vtattr = (modelinecolor == CMODE) ? VREV : 0;
	} else
		vscreen[n]->v_color = modelinecolor;	/* Mode line color. */
	vtmove(n, vtleft);			/* Seek to right line.	 */
	bp = wp->w_bufp;
	vtputc('-', wp);			/* Encoding in GNU Emacs */
	vtputc(':', wp);			/* End-of-lline style    */
	if ((bp->b_flag & BFREADONLY) != 0) {
		vtputc('%', wp);
		if ((bp->b_flag & BFCHG) != 0)
			vtputc('*', wp);
		else
			vtputc('%', wp);
	} else if ((bp->b_flag & BFCHG) != 0) {	/* "*" if changed.	 */
		vtputc('*', wp);
		vtputc('*', wp);
	} else {
		vtputc('-', wp);
		vtputc('-', wp);
	}
	vtputc('-', wp);
	vtputc(' ', wp);
	n = 6;
	if (bp->b_bname[0] != '\0') {
		n += vtputs(bp->b_bname, wp);
		n += vtputs("  ", wp);
	}

	while (n < 27) {			/* Pad out with blanks.	 */
		vtputc(' ', wp);
		++n;
	}

	if (linenos && colnos)
		len = snprintf(sl, sizeof(sl), "(%d,%d)  ", wp->w_dotline, getcolpos(wp));
	else if (linenos)
		len = snprintf(sl, sizeof(sl), "L%d  ", wp->w_dotline);
	else if (colnos)
		len = snprintf(sl, sizeof(sl), "C%d  ", getcolpos(wp));
	else
		len = 0;
	if ((linenos || colnos) && len < (int)sizeof(sl) && len != -1)
		n += vtputs(sl, wp);

	while (n < 35) {			/* Pad out with blanks.	 */
		vtputc(' ', wp);
		++n;
	}

	if (bp->b_vc[0] != '\0') {
		n += vtputs(bp->b_vc, wp);
		n += vtputs("  ", wp);
	}

	vtputc('(', wp);
	++n;
	/* the major mode first, then the modes that qualify it */
	major = buf_major(bp);
	n += vtputmode(major, wp);
	for (md = 1; md <= bp->b_nmodes; md++) {
		if (bp->b_modes[md] == major)
			continue;
		vtputc(' ', wp);
		++n;
		n += vtputmode(bp->b_modes[md], wp);
	}
	/* XXX These should eventually move to a real mode */
	if (macrodef == TRUE)
		n += vtputs(" def", wp);
	if (globalwd())
		n += vtputs(" gwd", wp);
	vtputc(')', wp);
	++n;

	/* Show time/date/mail */
	if (timesh) {
		char buf[20];
		time_t now;

		now = time(NULL);
		strftime(buf, sizeof(buf), "  %H:%M", localtime(&now));
		n += vtputs(buf, wp);
	}

	vteeol();				/* Pad out.		 */
	vtattr = 0;
}

/*
 * Output a string to the mode line, report how long it was.
 */
int
vtputs(const char *s, struct mgwin *wp)
{
	int cp, len, n = 0;
	int avail = strlen(s);

	while (*s != '\0') {
		if (utf8_mode &&
		    (cp = utf8_decode(s, avail, &len)) != -1) {
			vtputcp(cp);
			s += len;
			avail -= len;
			n += utf8_width(cp);
		} else {
			vtputc(*s++, wp);
			avail--;
			++n;
		}
	}
	return (n);
}

/*
 * Compute the hash code for the line pointed to by the "vp".
 * Recompute it if necessary. Also set the approximate redisplay
 * cost. The validity of the hash code is marked by a flag bit.
 * The cost understand the advantages of erase to end of line.
 * Tuned for the VAX by Bob McNamara; better than it used to be on
 * just about any machine.
 */
void
hash(struct video *vp)
{
	int	i, n;
	int    *s;

	if ((vp->v_flag & VFHBAD) != 0) {	/* Hash bad.		 */
		s = &vp->v_text[ncol - 1];
		for (i = ncol; i != 0; --i, --s)
			if (*s != ' ')
				break;
		n = ncol - i;			/* Erase cheaper?	 */
		if (n > tceeol)
			n = tceeol;
		vp->v_cost = i + n;		/* Bytes + blanks.	 */
		for (n = 0; i != 0; --i, --s)
			n = ((unsigned int)n << 5) + n + *s;
		vp->v_hash = n;			/* Hash code.		 */
		vp->v_flag &= ~VFHBAD;		/* Flag as all done.	 */
	}
}

/*
 * Compute the Insert-Delete
 * cost matrix. The dynamic programming algorithm
 * described by James Gosling is used. This code assumes
 * that the line above the echo line is the last line involved
 * in the scroll region. This is easy to arrange on the VT100
 * because of the scrolling region. The "offs" is the origin 0
 * offset of the first row in the virtual/physical screen that
 * is being updated; the "size" is the length of the chunk of
 * screen being updated. For a full screen update, use offs=0
 * and size=nrow-1.
 *
 * Older versions of this code implemented the score matrix by
 * a two dimensional array of SCORE nodes. This put all kinds of
 * multiply instructions in the code! This version is written to
 * use a linear array and pointers, and contains no multiplication
 * at all. The code has been carefully looked at on the VAX, with
 * only marginal checking on other machines for efficiency. In
 * fact, this has been tuned twice! Bob McNamara tuned it even
 * more for the VAX, which is a big issue for him because of
 * the 66 line X displays.
 *
 * On some machines, replacing the "for (i=1; i<=size; ++i)" with
 * i = 1; do { } while (++i <=size)" will make the code quite a
 * bit better; but it looks ugly.
 */
void
setscores(int offs, int size)
{
	struct score	 *sp;
	struct score	 *sp1;
	struct video	**vp, **pp;
	struct video	**vbase, **pbase;
	int	  tempcost;
	int	  bestcost;
	int	  j, i;

	vbase = &vscreen[offs - 1];	/* By hand CSE's.	 */
	pbase = &pscreen[offs - 1];
	score[0].s_itrace = 0;		/* [0, 0]		 */
	score[0].s_jtrace = 0;
	score[0].s_cost = 0;
	sp = &score[1];			/* Row 0, inserts.	 */
	tempcost = 0;
	vp = &vbase[1];
	for (j = 1; j <= size; ++j) {
		sp->s_itrace = 0;
		sp->s_jtrace = j - 1;
		tempcost += tcinsl;
		tempcost += (*vp)->v_cost;
		sp->s_cost = tempcost;
		++vp;
		++sp;
	}
	sp = &score[nrow];		/* Column 0, deletes.	 */
	tempcost = 0;
	for (i = 1; i <= size; ++i) {
		sp->s_itrace = i - 1;
		sp->s_jtrace = 0;
		tempcost += tcdell;
		sp->s_cost = tempcost;
		sp += nrow;
	}
	sp1 = &score[nrow + 1];		/* [1, 1].		 */
	pp = &pbase[1];
	for (i = 1; i <= size; ++i) {
		sp = sp1;
		vp = &vbase[1];
		for (j = 1; j <= size; ++j) {
			sp->s_itrace = i - 1;
			sp->s_jtrace = j;
			bestcost = (sp - nrow)->s_cost;
			if (j != size)	/* Cd(A[i])=0 @ Dis.	 */
				bestcost += tcdell;
			tempcost = (sp - 1)->s_cost;
			tempcost += (*vp)->v_cost;
			if (i != size)	/* Ci(B[j])=0 @ Dsj.	 */
				tempcost += tcinsl;
			if (tempcost < bestcost) {
				sp->s_itrace = i;
				sp->s_jtrace = j - 1;
				bestcost = tempcost;
			}
			tempcost = (sp - nrow - 1)->s_cost;
			if ((*pp)->v_color != (*vp)->v_color
			    || (*pp)->v_hash != (*vp)->v_hash)
				tempcost += (*vp)->v_cost;
			if (tempcost < bestcost) {
				sp->s_itrace = i - 1;
				sp->s_jtrace = j - 1;
				bestcost = tempcost;
			}
			sp->s_cost = bestcost;
			++sp;		/* Next column.		 */
			++vp;
		}
		++pp;
		sp1 += nrow;		/* Next row.		 */
	}
}

/*
 * Trace back through the dynamic programming cost
 * matrix, and update the screen using an optimal sequence
 * of redraws, insert lines, and delete lines. The "offs" is
 * the origin 0 offset of the chunk of the screen we are about to
 * update. The "i" and "j" are always started in the lower right
 * corner of the matrix, and imply the size of the screen.
 * A full screen traceback is called with offs=0 and i=j=nrow-1.
 * There is some do-it-yourself double subscripting here,
 * which is acceptable because this routine is much less compute
 * intensive then the code that builds the score matrix!
 */
void
traceback(int offs, int size, int i, int j)
{
	int	itrace, jtrace;
	int	k;
	int	ninsl, ndraw, ndell;

	if (i == 0 && j == 0)	/* End of update.	 */
		return;
	itrace = score[(nrow * i) + j].s_itrace;
	jtrace = score[(nrow * i) + j].s_jtrace;
	if (itrace == i) {	/* [i, j-1]		 */
		ninsl = 0;	/* Collect inserts.	 */
		if (i != size)
			ninsl = 1;
		ndraw = 1;
		while (itrace != 0 || jtrace != 0) {
			if (score[(nrow * itrace) + jtrace].s_itrace != itrace)
				break;
			jtrace = score[(nrow * itrace) + jtrace].s_jtrace;
			if (i != size)
				++ninsl;
			++ndraw;
		}
		traceback(offs, size, itrace, jtrace);
		if (ninsl != 0) {
			ttcolor(CTEXT);
			ttinsl(offs + j - ninsl, offs + size - 1, ninsl);
		}
		do {		/* B[j], A[j] blank.	 */
			k = offs + j - ndraw;
			uline(k, vscreen[k], &blanks);
		} while (--ndraw);
		return;
	}
	if (jtrace == j) {	/* [i-1, j]		 */
		ndell = 0;	/* Collect deletes.	 */
		if (j != size)
			ndell = 1;
		while (itrace != 0 || jtrace != 0) {
			if (score[(nrow * itrace) + jtrace].s_jtrace != jtrace)
				break;
			itrace = score[(nrow * itrace) + jtrace].s_itrace;
			if (j != size)
				++ndell;
		}
		if (ndell != 0) {
			ttcolor(CTEXT);
			ttdell(offs + i - ndell, offs + size - 1, ndell);
		}
		traceback(offs, size, itrace, jtrace);
		return;
	}
	traceback(offs, size, itrace, jtrace);
	k = offs + j - 1;
	uline(k, vscreen[k], pscreen[offs + i - 1]);
}
