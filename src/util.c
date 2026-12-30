/*	$OpenBSD: util.c,v 1.51 2024/07/08 14:33:29 op Exp $	*/

/* This file is in the public domain. */

/*
 *		Assorted commands.
 * This file contains the command processors for a large assortment of
 * unrelated commands.  The only thing they have in common is that they
 * are all command processors.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>

#include <string.h>

#include "def.h"

/*
 * Compute next tab stop, with `col' being the a column number and
 * `tabw' the tab width.
 */
int
ntabstop(int col, int tabw)
{
	return (((col + tabw) / tabw) * tabw);
}

/*
 * Display a bunch of useful information about the current location of dot.
 * The character under the cursor (in octal), the current line, row, and
 * column, and approximate position of the cursor in the file (as a
 * percentage) is displayed.
 * Also included at the moment are some values in parenthesis for debugging
 * explicit newline inclusion into the buffer.
 * The column position assumes an infinite
 * position display; it does not truncate just because the screen does.
 * This is normally bound to "C-x =".
 */
int
showcpos(int f, int n)
{
	struct line	*clp;
	char		*msg;
	long	 nchar, cchar;
	int	 nline, row;
	int	 cline, cbyte;		/* Current line/char/byte */
	int	 ratio;

	/* collect the data */
	clp = bfirstlp(curbp);
	msg = "Char:";
	cchar = 0;
	cline = 0;
	cbyte = 0;
	nchar = 0;
	nline = 0;
	for (;;) {
		/* count lines and display total as (raw) 'lines' and
		   compare with b_lines */
		++nline;
		if (clp == curwp->w_dotp) {
			/* obtain (raw) dot line # and compare with w_dotline */
			cline = nline;
			cchar = nchar + curwp->w_doto;
			if (curwp->w_doto == llength(clp))
				/* fake a \n at end of line */
				cbyte = *curbp->b_nlchr;
			else
				cbyte = lgetc(clp, curwp->w_doto);
		}
		/* include # of chars in this line for point-thru-buff ratio */
		nchar += llength(clp);
		clp = lforw(clp);
		if (clp == curbp->b_headp) {
			if (cbyte == *curbp->b_nlchr &&
			    cline == curbp->b_lines) {
				/* swap faked \n for EOB msg */
				cbyte = EOF;
				msg = "(EOB)";
			}
			break;
		}
		/* count the implied newline */
		nchar++;
	}
	/* determine row # within current window */
	row = curwp->w_toprow + 1;
	clp = curwp->w_linep;
	while (clp != curbp->b_headp && clp != curwp->w_dotp) {
		row += lhidden(clp) ? 0 : 1;
		clp = lforw(clp);
	}
	ratio = nchar ? (100L * cchar) / nchar : 100;
	ewprintf("%s %c (0%o)  point=%ld(%d%%)  line=%d  row=%d  col=%d" \
            "  (blines=%d rlines=%d l_size=%d)", msg,
	    cbyte, cbyte, cchar, ratio, cline, row, getcolpos(curwp),
	    curbp->b_lines, nline, clp->l_size);
	return (TRUE);
}

int
getcolpos(struct mgwin *wp)
{
	return (bytecol(wp->w_dotp, wp->w_doto, wp->w_bufp->b_tabw));
}

/*
 * The columns the character at offset o takes, and its length in bytes
 * through len.  A tab depends on where it starts, so col is the column
 * the character begins at.
 */
int
charcols(const struct line *lp, int o, int col, int tabw, int *len)
{
	char	 tmp[5];
	int	 c, cp;

	*len = 1;
	c = lgetc(lp, o);
	if (c >= 0x80 && (cp = utf8_get(lp, o, len)) != -1)
		return (utf8_width(cp));
	if (c == '\t')
		return (ntabstop(col, tabw) - col);
	if (ISCTRL(c) != FALSE)
		return (2);
	if (isprint(c))
		return (1);
	return (snprintf(tmp, sizeof(tmp), "\\%o", c));
}

/*
 * The column byte o of a line is shown at.
 */
int
bytecol(const struct line *lp, int o, int tabw)
{
	int	 col, i, len;

	col = 0;
	for (i = 0; i < o && i < llength(lp); i += len)
		col += charcols(lp, i, col, tabw, &len);
	return (col);
}

/*
 * The byte offset of the character shown at column col of a line,
 * or spanning it; the line length when the line ends before it.
 * The column that character starts at goes to *colp when asked.
 */
int
colbyte(const struct line *lp, int col, int tabw, int *colp)
{
	int	 c, i, len, w;

	for (i = c = 0; i < llength(lp); i += len, c += w) {
		w = charcols(lp, i, c, tabw, &len);
		if (c + w > col)
			break;
	}
	if (colp != NULL)
		*colp = c;
	return (i);
}

/*
 * The width of a whole line in columns.
 */
int
linecols(const struct line *lp, int tabw)
{
	int	 col;

	col = bytecol(lp, llength(lp), tabw);

	return (col);
}

/*
 * Twiddle the two characters in front of and under dot, then move forward
 * one character.  Treat new-line characters the same as any other.
 * Normally bound to "C-t".  This always works within a line, so "WFEDIT"
 * is good enough.
 */
int
twiddle(int f, int n)
{
	struct line	*dotp;
	int	 doto, cr;

	if (n == 0)
		return (TRUE);

	dotp = curwp->w_dotp;
	doto = curwp->w_doto;

	/* Don't twiddle if the dot is on the first char of buffer */
	if (doto == 0 && lback(dotp) == curbp->b_headp) {
		dobeep();
		ewprintf("Beginning of buffer");
		return(FALSE);
	}
	/* Don't twiddle if the dot is on the last char of buffer */
	if (doto == llength(dotp) && lforw(dotp) == curbp->b_headp) {
		dobeep();
		return(FALSE);
	}
	undo_boundary_enable(FFRAND, 0);
	if (doto == 0 && doto == llength(dotp)) { /* only '\n' on this line */
		(void)forwline(FFRAND, 1);
		curwp->w_doto = 0;
	} else {
		if (doto == 0) { /* 1st twiddle is on 1st character of a line */
			cr = lgetc(dotp, doto);
			(void)backdel(FFRAND, 1);
			(void)forwchar(FFRAND, 1);
			lnewline();
			linsert(1, cr);
			(void)backdel(FFRAND, 1);
		} else {	/* twiddle is elsewhere in line */
			cr = lgetc(dotp, doto - 1);
			(void)backdel(FFRAND, 1);
			(void)forwchar(FFRAND, 1);
			linsert(1, cr);
		}
	}
	undo_boundary_enable(FFRAND, 1);
	lchange(WFEDIT);
	return (TRUE);
}

/*
 * Open up some blank space.  The basic plan is to insert a bunch of
 * newlines, and then back up over them.  Everything is done by the
 * subcommand processors.  They even handle the looping.  Normally this
 * is bound to "C-o".
 */
int
openline(int f, int n)
{
	int	i, s;

	if (n < 0)
		return (FALSE);
	if (n == 0)
		return (TRUE);

	/* insert newlines */
	undo_boundary_enable(FFRAND, 0);
	i = n;
	do {
		s = lnewline();
	} while (s == TRUE && --i);

	/* then go back up overtop of them all */
	if (s == TRUE)
		s = backchar(f | FFRAND, n);
	undo_boundary_enable(FFRAND, 1);
	return (s);
}

/*
 * Insert a newline.
 */
int
enewline(int f, int n)
{
	int	 s;

	if (n < 0)
		return (FALSE);

	while (n--) {
		if ((s = lnewline()) != TRUE)
			return (s);
	}
	return (TRUE);
}

/*
 * Delete blank lines around dot. What this command does depends if dot is
 * sitting on a blank line. If dot is sitting on a blank line, this command
 * deletes all the blank lines above and below the current line. If it is
 * sitting on a non blank line then it deletes all of the blank lines after
 * the line. Normally this command is bound to "C-x C-o". Any argument is
 * ignored.
 */
int
deblank(int f, int n)
{
	struct line	*lp1, *lp2;
	RSIZE	 nld;

	lp1 = curwp->w_dotp;
	while (llength(lp1) == 0 && (lp2 = lback(lp1)) != curbp->b_headp)
		lp1 = lp2;
	lp2 = lp1;
	nld = (RSIZE)0;
	while ((lp2 = lforw(lp2)) != curbp->b_headp && llength(lp2) == 0)
		++nld;
	if (nld == 0)
		return (TRUE);
	curwp->w_dotp = lforw(lp1);
	curwp->w_doto = 0;
	return (ldelete((RSIZE)nld, KNONE));
}

/*
 * Delete any whitespace around dot, then insert a space.
 */
int
justone(int f, int n)
{
	undo_boundary_enable(FFRAND, 0);
	(void)delwhite(f, n);
	linsert(1, ' ');
	undo_boundary_enable(FFRAND, 1);
	return (TRUE);
}

/*
 * Delete any whitespace around dot.
 */
int
delwhite(int f, int n)
{
	int	col, s;

	col = curwp->w_doto;

	while (col < llength(curwp->w_dotp) &&
	    (isspace(lgetc(curwp->w_dotp, col))))
		++col;
	do {
		if (curwp->w_doto == 0) {
			s = FALSE;
			break;
		}
		if ((s = backchar(FFRAND, 1)) != TRUE)
			break;
	} while (isspace(lgetc(curwp->w_dotp, curwp->w_doto)));

	if (s == TRUE)
		(void)forwchar(FFRAND, 1);
	(void)ldelete((RSIZE)(col - curwp->w_doto), KNONE);
	return (TRUE);
}

/*
 * Delete any leading whitespace on the current line
 */
int
delleadwhite(int f, int n)
{
	int soff, ls;
	struct line *slp;

	/* Save current position */
	slp = curwp->w_dotp;
	soff = curwp->w_doto;

	for (ls = 0; ls < llength(slp); ls++)
                 if (!isspace(lgetc(slp, ls)))
                        break;
	gotobol(FFRAND, 1);
	forwdel(FFRAND, ls);
	soff -= ls;
	if (soff < 0)
		soff = 0;
	/* soff is a byte offset; forwchar() counts characters */
	curwp->w_doto = soff;
	curwp->w_rflag |= WFMOVE;

	return (TRUE);
}

/*
 * Delete any trailing whitespace on the current line
 */
int
deltrailwhite(int f, int n)
{
	int soff;

	/* Save current position */
	soff = curwp->w_doto;

	gotoeol(FFRAND, 1);
	delwhite(FFRAND, 1);

	/* restore original position, if possible */
	if (soff < curwp->w_doto)
		curwp->w_doto = soff;

	return (TRUE);
}

/*
 * Raw indent routine.  Use spaces and tabs to fill the given number of
 * cols, but respect no-tab-mode.
 */
int
doindent(int cols)
{
	int n;

	if (curbp->b_flag & BFNOTAB)
		return (linsert(cols, ' '));
	if ((n = cols / curbp->b_tabw) != 0 && linsert(n, '\t') == FALSE)
		return (FALSE);
	if ((n = cols % curbp->b_tabw) != 0 && linsert(n, ' ') == FALSE)
		return (FALSE);
	return (TRUE);
}

/*
 * Whether the i bytes of indentation on lp are what doindent(col)
 * writes: the tabs, then the spaces.
 */
static int
isindent(const struct line *lp, int col, int i)
{
	int	 j, tabs;

	tabs = (curbp->b_flag & BFNOTAB) ? 0 : col / curbp->b_tabw;
	if (i != tabs + col - tabs * curbp->b_tabw)
		return (FALSE);
	for (j = 0; j < i; j++)
		if (lgetc(lp, j) != (j < tabs ? '\t' : ' '))
			return (FALSE);
	return (TRUE);
}

/*
 * Clean up the line dot is on: delete trailing blanks and redo the
 * indentation when it is not what doindent() would write.
 */
static int
wsline(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	int	 col, i, len;

	len = llength(lp);
	while (len > 0 && isblank(lgetc(lp, len - 1)))
		len--;
	if (len < llength(lp)) {
		curwp->w_doto = len;
		if (ldelete(llength(lp) - len, KNONE) != TRUE)
			return (FALSE);
	}
	col = lineindent(lp, &i);
	if (i > 0 && i < llength(lp) && !isindent(lp, col, i)) {
		curwp->w_doto = 0;
		if (ldelete(i, KNONE) != TRUE || doindent(col) != TRUE)
			return (FALSE);
	}
	return (TRUE);
}

/*
 * Clean up whitespace the way whitespace-cleanup does in GNU Emacs:
 * trailing blanks go from every line, empty lines from the start and
 * end of the buffer, and the indentation of each line is redone with
 * tabs and spaces, or spaces alone in no-tab mode.  With the mark set
 * only the lines of the region are cleaned, and their empty lines are
 * left alone.
 */
int
wscleanup(int f, int n)
{
	struct line	*lp;
	int	 dotline, doto, k, s;

	if (curwp->w_markact && curwp->w_markp != NULL)
		return (regionlines(wsline));
	dotline = curwp->w_dotline;
	doto = curwp->w_doto;
	undo_boundary_enable(FFRAND, 0);
	setlineno(1);
	while ((s = wsline(FFRAND, 1)) == TRUE &&
	    curwp->w_dotline < curbp->b_lines) {
		(void)forwline(FFRAND, 1);
		(void)gotobol(FFRAND, 1);
	}
	/* the empty lines at the start, and all but one at the end */
	for (k = 0, lp = lforw(curbp->b_headp);
	    lforw(lp) != curbp->b_headp && llength(lp) == 0; lp = lforw(lp))
		k++;
	if (s == TRUE && k > 0) {
		setlineno(1);
		s = ldelete(k, KNONE);
		dotline -= k;
	}
	while (s == TRUE && lback(lp = lback(curbp->b_headp)) != curbp->b_headp &&
	    llength(lp) == 0 && llength(lback(lp)) == 0) {
		curwp->w_dotp = lback(lp);
		curwp->w_doto = 0;
		s = ldelete(1, KNONE);
	}
	undo_boundary_enable(FFRAND, 1);

	/* back to where dot was, as far as the line still goes */
	setlineno(dotline < 1 ? 1 : dotline);
	curwp->w_doto = doto < llength(curwp->w_dotp) ?
	    doto : llength(curwp->w_dotp);
	return (s);
}

/*
 * Insert a newline, then the indentation of the line left, in the
 * tabs and spaces that line has it in.  A file indented with spaces
 * stays that way, also where a tab would fit.  In no-tab-mode a tab
 * becomes the spaces it is wide.  Return TRUE if all ok.  Return
 * FALSE if one of the subcommands failed.  Normally bound to "C-m".
 */
int
lfindent(int f, int n)
{
	int	 i, len, nicol;
	int	 s = TRUE;

	if (n < 0)
		return (FALSE);

	undo_boundary_enable(FFRAND, 0);
	while (n-- && s == TRUE) {
		char	 ws[llength(curwp->w_dotp) + 1];

		nicol = lineindent(curwp->w_dotp, &len);
		if (len > 0)
			memcpy(ws, ltext(curwp->w_dotp), len);
		delwhite(FFRAND, 1);
		if ((s = lnewline()) != TRUE)
			break;
		if (curbp->b_flag & BFNOTAB)
			s = doindent(nicol);
		else
			for (i = 0; i < len && s == TRUE; i++)
				s = linsert(1, ws[i]);
	}
	undo_boundary_enable(FFRAND, 1);
	return (s);
}

/*
 * The indentation column of the line.  Sets *ip, when given, to
 * the offset of the first character after the indentation.
 */
int
lineindent(const struct line *lp, int *ip)
{
	int	 c, col, i;

	col = 0;
	for (i = 0; i < llength(lp); i++) {
		c = lgetc(lp, i);
		if (c == ' ')
			col++;
		else if (c == '\t')
			col = ntabstop(col, curbp->b_tabw);
		else
			break;
	}
	if (ip != NULL)
		*ip = i;
	return (col);
}

/*
 * The indentation column of the previous non-blank line, zero when
 * there is none.  Sets *lpp, when given, to the line found, or to
 * the buffer head line.
 */
int
prevlineindent(struct line **lpp)
{
	struct line	*lp;
	int	 col, i;

	col = 0;
	for (lp = lback(curwp->w_dotp); lp != curbp->b_headp;
	     lp = lback(lp)) {
		col = lineindent(lp, &i);
		if (i < llength(lp))
			break;		/* non-blank line found */
		col = 0;
	}
	if (lpp != NULL)
		*lpp = lp;
	return (col);
}

/*
 * Copy the text of lp to buf, which has room for it, with a blank for
 * each byte of a comment and a quote for each byte of a string or of
 * anything else the syntax rules color.  What is left is the code of
 * the line, where a bracket is a bracket.  The line is read by
 * itself, without looking for a comment left open above it, since
 * that takes a scan from the top of the buffer.
 */
void
linecode(struct line *lp, char *buf)
{
	const struct syntax	*sy = syntax_lookup(curbp);
	char	 attr[llength(lp) + 1];
	int	 i;

	memset(attr, SYN_NONE, sizeof(attr));
	if (sy != NULL)
		(void)syn_parse(sy, lp, 0, attr);
	for (i = 0; i < llength(lp); i++)
		buf[i] = attr[i] == SYN_COMMENT ? ' ' :
		    attr[i] != SYN_NONE ? '"' : lgetc(lp, i);
}

/*
 * How many of the brackets in open the line leaves open, less the
 * ones in close it closes.  A closing bracket that leads the line is
 * not counted: it moves the line itself, and *lead, when given, is
 * set for it.
 */
int
bracketnet(struct line *lp, const char *open, const char *close, int *lead)
{
	char	 code[llength(lp) + 1];
	int	 first = TRUE, i, net = 0;

	if (lead != NULL)
		*lead = FALSE;
	linecode(lp, code);
	for (i = 0; i < llength(lp); i++) {
		/* strchr() finds a NUL byte in any string */
		if (code[i] == ' ' || code[i] == '\t' || code[i] == '\0')
			continue;
		if (strchr(close, code[i]) != NULL) {
			if (!first)
				net--;
			else if (lead != NULL)
				*lead = TRUE;
			continue;
		}
		first = FALSE;
		if (strchr(open, code[i]) != NULL)
			net++;
	}
	return (net);
}

/*
 * The natural indent of the current line in a language that nests by
 * the brackets in open and close: the indent of the previous
 * non-blank line, a level in for each bracket that line leaves open,
 * and a level out when this line begins by closing one.
 */
int
bracketindent(const char *open, const char *close)
{
	struct line	*lp;
	int	 col, lead;

	col = prevlineindent(&lp);
	if (lp != curbp->b_headp)
		col += bracketnet(lp, open, close, NULL) * curbp->b_tabw;
	(void)bracketnet(curwp->w_dotp, open, close, &lead);
	if (lead)
		col -= curbp->b_tabw;
	return (col < 0 ? 0 : col);
}

/*
 * Newline, then indent the new line with fn, as one undo record.
 * The trailing blanks of the line left behind go.
 */
int
indentnewline(PF fn)
{
	int	 bon, s;

	bon = undo_boundary_enable(FFRAND, 0);
	deltrailwhite(FFRAND, 1);
	if ((s = enewline(FFRAND, 1)) != FALSE)
		s = fn(FFRAND, 1);
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

/*
 * Insert the closing bracket that was typed and indent its line with
 * fn, unless the bracket is text, in a string or a comment.
 */
int
indentinsert(PF fn)
{
	int	 bon, c, s;

	bon = undo_boundary_enable(FFRAND, 0);
	if ((s = showmatch(FFRAND, 1)) != FALSE) {
		c = syn_class(curbp, curwp->w_dotp, curwp->w_doto - 1);
		if (c != SYN_STRING && c != SYN_COMMENT)
			s = fn(FFRAND, 1);
	}
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

/* How many lines each way to look for how the text is indented */
#define INDENT_LOOK	100

/*
 * Whether the text around dot is indented with spaces where a tab
 * fits.  The nearest line with an indent of a tab stop or more tells:
 * the lines above first, then the ones below.  A narrower indent is
 * spaces in either style.  Never where tabs were asked for by name,
 * by an .editorconfig or a mode whose language wants them.
 */
static int
spaceindented(void)
{
	struct line	*lp;
	int	 back, i, n;

	if (curbp->b_flag & BFHARDTAB)
		return (FALSE);
	for (back = 1; back >= 0; back--) {
		lp = curwp->w_dotp;
		for (n = 0; n < INDENT_LOOK; n++) {
			lp = back ? lback(lp) : lforw(lp);
			if (lp == curbp->b_headp)
				break;
			if (lineindent(lp, &i) >= curbp->b_tabw &&
			    i < llength(lp))
				return (memchr(ltext(lp), '\t', i) == NULL);
		}
	}
	return (FALSE);
}

/*
 * Indent the current line. Delete existing leading whitespace,
 * and use tabs/spaces to achieve correct indentation: spaces only
 * where the lines around it are indented that way. Try to leave
 * dot where it started.
 */
int
indent(int f, int n)
{
	int soff;

	if (n < 0)
		return (FALSE);

	delleadwhite(FFRAND, 1);

	/* If not invoked with a numerical argument, done */
	if (!(f & FFARG))
		return (TRUE);

	/* insert appropriate whitespace */
	soff = curwp->w_doto;
	(void)gotobol(FFRAND, 1);
	/* below a tab stop, and in no-tab-mode, it is spaces anyway */
	if ((n >= curbp->b_tabw && (curbp->b_flag & BFNOTAB) == 0 &&
	    spaceindented() ? linsert(n, ' ') : doindent(n)) == FALSE)
		return (FALSE);

	/* soff is a byte offset; forwchar() counts characters */
	curwp->w_doto += soff;
	curwp->w_rflag |= WFMOVE;

	return (TRUE);
}

/*
 * Indent the current line to the given column, as one undo record
 * for the delete and insert of whitespace.
 */
int
setindent(int col)
{
	int	 bon, s;

	bon = undo_boundary_enable(FFRAND, 0);
	s = indent(FFARG, col);
	undo_boundary_enable(FFRAND, bon);

	return (s);
}


/*
 * Number of bytes taken by the n characters after byte offset o on
 * line lp.  The implied newline at the end of a line is one byte and
 * a UTF-8 sequence is one character.  Counts past the end of buffer
 * so that ldelete() fails there, just as a plain byte count does.
 */
RSIZE
forwbytes(struct line *lp, int o, int n)
{
	RSIZE	 bytes = 0;
	int	 len;

	while (n-- > 0) {
		if (o == llength(lp)) {
			if (lforw(lp) == curbp->b_headp) {
				bytes += n + 1;
				break;
			}
			lp = lforw(lp);
			o = 0;
			bytes++;
		} else if (utf8_get(lp, o, &len) != -1) {
			o += len;
			bytes += len;
		} else {
			o++;
			bytes++;
		}
	}
	return (bytes);
}

/*
 * Delete forward.  This is real easy, because the basic delete routine does
 * all of the work.  Watches for negative arguments, and does the right thing.
 * If any argument is present, it kills rather than deletes, to prevent loss
 * of text if typed with a big argument.  Normally bound to "C-d".
 */
int
forwdel(int f, int n)
{
	if (n < 0)
		return (backdel(f | FFRAND, -n));

	/* really a kill */
	if (f & FFARG) {
		if ((lastflag & CFKILL) == 0)
			kdelete();
		thisflag |= CFKILL;
	}

	return (ldelete(forwbytes(curwp->w_dotp, curwp->w_doto, n),
	    (f & FFARG) ? KFORW : KNONE));
}

/*
 * Delete backwards.  This is quite easy too, because it's all done with
 * other functions.  Just move the cursor back, and delete forwards.  Like
 * delete forward, this actually does a kill if presented with an argument.
 */
int
backdel(int f, int n)
{
	int	s;

	if (n < 0)
		return (forwdel(f | FFRAND, -n));

	/* really a kill */
	if (f & FFARG) {
		if ((lastflag & CFKILL) == 0)
			kdelete();
		thisflag |= CFKILL;
	}
	if ((s = backchar(f | FFRAND, n)) == TRUE)
		s = ldelete(forwbytes(curwp->w_dotp, curwp->w_doto, n),
		    (f & FFARG) ? KFORW : KNONE);

	return (s);
}

int
space_to_tabstop(int f, int n)
{
	int	col, target;

	(void)f;

	if (n < 0)
		return (FALSE);
	if (n == 0)
		return (TRUE);

	col = target = getcolpos(curwp);
	while (n-- > 0)
		target = ntabstop(target, curbp->b_tabw);
	return (linsert(target - col, ' '));
}

/*
 * Move the dot to the first non-whitespace character of the current line.
 */
int
backtoindent(int f, int n)
{
	gotobol(FFRAND, 1);
	while (curwp->w_doto < llength(curwp->w_dotp) &&
	    (isspace(lgetc(curwp->w_dotp, curwp->w_doto))))
		++curwp->w_doto;
	return (TRUE);
}

/*
 * Join the current line to the previous, or with arg, the next line
 * to the current one.  If the former line is not empty, leave exactly
 * one space at the joint.  Otherwise, leave no whitespace.
 */
int
joinline(int f, int n)
{
	int doto;

	(void)n;
	undo_boundary_enable(FFRAND, 0);
	if (f & FFARG) {
		gotoeol(FFRAND, 1);
		forwdel(FFRAND, 1);
	} else {
		gotobol(FFRAND, 1);
		backdel(FFRAND, 1);
	}

	delwhite(FFRAND, 1);

	if ((doto = curwp->w_doto) > 0) {
		linsert(1, ' ');
		curwp->w_doto = doto;
	}
	undo_boundary_enable(FFRAND, 1);

	return (TRUE);
}
