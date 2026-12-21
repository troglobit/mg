/* $OpenBSD: buffer.c,v 1.114 2023/04/21 13:39:36 op Exp $ */

/* This file is in the public domain. */

/*
 *		Buffer handling.
 */


#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "def.h"
#include "kbd.h"		/* needed for modes */

#define DIFFTOOL "/usr/bin/diff"

static struct buffer  *makelist(void);
static struct buffer *bnew(const char *);


static void	 bfront(struct buffer *);

/* Default tab width and fill column */
int	 defb_tabw = 8;
int	 defb_fillcol = 70;

/*
 * Set the tab width for the current buffer, or the default for new
 * buffers if called with a prefix argument.
 */
int
settabw(int f, int n)
{
	char	buf[8], *bufp;
	const char *errstr;

	if (f & FFARG) {
		if (n <= 0 || n > 16)
			return (FALSE);
		defb_tabw = n;
		return (TRUE);
	}

	if ((bufp = eread("Tab Width: ", buf, sizeof(buf),
	    EFNUL | EFNEW | EFCR)) == NULL)
		return (ABORT);
	if (bufp[0] == '\0')
		return (ABORT);
	n = strtonum(buf, 1, 16, &errstr);
	if (errstr)
		return (dobeep_msgs("Tab width", errstr));
	curbp->b_tabw = n;
	curwp->w_rflag |= WFFRAME;
	return (TRUE);
}

int
togglereadonlyall(int f, int n)
{
	struct buffer *bp = NULL;
	int len = 0;

	allbro = !allbro;
	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		len = strlen(bp->b_bname);
		if (bp->b_bname[0] != '*' && bp->b_bname[len - 1] != '*') {
			if (allbro)
				bp->b_flag |= BFREADONLY;
			else
				bp->b_flag &= ~BFREADONLY;
		}
	}
	curwp->w_rflag |= WFMODE;

	return (TRUE);
}

int
togglereadonly(int f, int n)
{
	int s;

	if ((s = checkdirty(curbp)) != TRUE)
		return (s);
	if (!(curbp->b_flag & BFREADONLY))
		curbp->b_flag |= BFREADONLY;
	else {
		curbp->b_flag &= ~BFREADONLY;
		if (curbp->b_flag & BFCHG)
			ewprintf("Warning: Buffer was modified");
	}
	curwp->w_rflag |= WFMODE;

	return (TRUE);
}

/* Switch to the named buffer.
 * If no name supplied, switch to the default (alternate) buffer.
 */
int
usebufname(const char *bufp)
{
	struct buffer *bp = NULL;
	int rc;

	if (bufp == NULL) {
		if ((bp = bfind("*scratch*", TRUE)) == NULL)
			return(FALSE);
	} else if (bufp[0] == '\0' && curbp->b_altb != NULL)
			bp = curbp->b_altb;
	else if ((bp = bfind(bufp, TRUE)) == NULL)
		return (FALSE);

	/* and put it in current window */
	curbp = bp;
	rc = showbuffer(bp, curwp, WFFRAME | WFFULL);
	eerase();

	return rc;
}

/*
 * Attach a buffer to a window. The values of dot and mark come
 * from the buffer if the use count is 0. Otherwise, they come
 * from some other window.  *scratch* is the default alternate
 * buffer.
 */
int
usebuffer(int f, int n)
{
	char    bufn[NBUFN], *bufp;

	/* Get buffer to use from user */
	if (curbp->b_altb == NULL)
		bufp = eread("Switch to buffer: ", bufn, NBUFN, EFNEW | EFBUF);
	else
		bufp = eread("Switch to buffer (default %s): ", bufn, NBUFN,
		    EFNUL | EFNEW | EFBUF, curbp->b_altb->b_bname);

	if (bufp == NULL)
		return (ABORT);

	return (usebufname(bufp));
}

/*
 * Move bp to the front of the buffer list, which so runs from the
 * buffer used last.
 */
static void
bfront(struct buffer *bp)
{
	struct buffer	**bpp;

	for (bpp = &bheadp; *bpp != NULL; bpp = &(*bpp)->b_bufp)
		if (*bpp == bp) {
			*bpp = bp->b_bufp;
			bp->b_bufp = bheadp;
			bheadp = bp;
			return;
		}
}

/*
 * Show the buffer used before this one, and on repeating, the ones
 * before that; next-buffer walks back toward the newest.  The list
 * wraps around.
 */
static int
cyclebuffer(int older)
{
	struct buffer	*bp;

	if (!(lastflag & CFBUFCYC))
		bfront(curbp);
	if (older)
		bp = curbp->b_bufp != NULL ? curbp->b_bufp : bheadp;
	else
		for (bp = bheadp; bp->b_bufp != NULL && bp->b_bufp != curbp;
		    bp = bp->b_bufp)
			;
	if (bp == curbp)
		return (dobeep_msg("No other buffer"));
	thisflag |= CFBUFCYC;
	curbp = bp;
	return (showbuffer(bp, curwp, WFFRAME | WFFULL));
}

int
prevbuffer(int f, int n)
{
	return (cyclebuffer(1));
}

int
nextbuffer(int f, int n)
{
	return (cyclebuffer(0));
}

/*
 * pop to buffer asked for by the user.
 */
int
poptobuffer(int f, int n)
{
	struct buffer *bp;
	struct mgwin  *wp;
	char    bufn[NBUFN], *bufp;

	/* Get buffer to use from user */
	if ((curbp->b_altb == NULL) &&
	    ((curbp->b_altb = bfind("*scratch*", TRUE)) == NULL))
		bufp = eread("Switch to buffer in other window: ", bufn, NBUFN,
		    EFNEW | EFBUF);
	else
		bufp = eread("Switch to buffer in other window (default %s): ",
		    bufn, NBUFN, EFNUL | EFNEW | EFBUF, curbp->b_altb->b_bname);
	if (bufp == NULL)
		return (ABORT);
	if (bufp[0] == '\0' && curbp->b_altb != NULL)
		bp = curbp->b_altb;
	else if ((bp = bfind(bufp, TRUE)) == NULL)
		return (FALSE);
	if (bp == curbp)
		return (splitpop(WNONE) != NULL);
	/* and put it in a new, non-ephemeral window */
	if ((wp = popbuf(bp, WNONE)) == NULL)
		return (FALSE);
	curbp = bp;
	curwp = wp;
	return (TRUE);
}

/*
 * Dispose of a buffer, by name.
 * Ask for the name (unless called by dired mode). Look it up (don't
 * get too upset if it isn't there at all!). Clear the buffer (ask
 * if the buffer has been changed). Then free the header
 * line and the buffer header. Bound to "C-x k".
 */
int
killbuffer_cmd(int f, int n)
{
	char    bufn[NBUFN], *bufp;
	struct buffer *bp;
	int rc;

	if (f & FFRAND) /* dired mode 'q' */
		bp = curbp;
	else if ((bufp = eread("Kill buffer (default %s): ", bufn, NBUFN,
	    EFNUL | EFNEW | EFBUF, curbp->b_bname)) == NULL)
		return (ABORT);
	else if (bufp[0] == '\0')
		bp = curbp;
	else if ((bp = bfind(bufp, FALSE)) == NULL)
		return (FALSE);
	rc = killbuffer(bp);
	eerase();

	return rc;
}

/*
 * Kill the current buffer, without asking which.
 */
int
killcurbuf(int f, int n)
{
	return (killbuffer_cmd(FFRAND, 1));
}

/*
 * Give the current buffer a new name.  A name already in use is
 * refused; with an argument, <2>, <3> ... is added to make it unique.
 */
int
renamebuf(int f, int n)
{
	char	 bufn[NBUFN], *bufp;
	struct buffer	*bp;

	if ((bufp = eread("Rename buffer (to new name): ", bufn, NBUFN,
	    EFNEW | EFBUF)) == NULL)
		return (ABORT);
	if ((bp = bfind(bufp, FALSE)) == curbp)
		return (TRUE);
	if (bp != NULL) {
		if (!(f & FFARG))
			return (dobeep_msgs("Buffer name in use:", bufp));
		if (!uniqbname(bufn, strlen(bufn), sizeof(bufn)))
			return (dobeep_msg("Buffer name too long"));
	}
	return (setbname(curbp, bufn));
}

int
killbuffer(struct buffer *bp)
{
	struct buffer *bp1;
	struct buffer *bp2;
	struct mgwin  *wp;
	int s;
	struct undo_rec *rec;

	compile_kill(bp);

	/*
	 * Find some other buffer to display. Try the alternate buffer,
	 * then the first different buffer in the buffer list.  If there's
	 * only one buffer, create buffer *scratch* and make it the alternate
	 * buffer.  Return if *scratch* is only buffer...
	 */
	if ((bp1 = bp->b_altb) == NULL) {
		/* only one buffer. see if it's *scratch* */
		if (bp == bfind("*scratch*", FALSE)) {
			/*
			 * Actually clear *scratch* buffer
			 * Note: emacs does not do this
			 */
			if ((s = bclear(bp)) != TRUE)
				return (s);

			/*
			 * Not really kosher, breaks the abstraction model
			 * to call redraw() from the buffer handling, but
			 * if we don't the old buffer contents will remain
			 * until the next update.
			 */
			redraw(0,0);

			return (TRUE);
		}
		/* create *scratch* for alternate buffer */
		if ((bp1 = bfind("*scratch*", TRUE)) == NULL)
			return (FALSE);
	}
	if ((s = bclear(bp)) != TRUE)
		return (s);
	autosave_forget(bp);
	for (wp = wheadp; bp->b_nwnd > 0; wp = wp->w_wndp) {
		if (wp->w_bufp == bp) {
			bp2 = bp1->b_altb;	/* save alternate buffer */
			if (showbuffer(bp1, wp, WFMODE | WFFRAME | WFFULL))
				bp1->b_altb = bp2;
			else
				bp1 = bp2;
		}
	}
	if (bp == curbp)
		curbp = bp1;
	free(bp->b_headp);			/* Release header line.  */
	bp2 = NULL;				/* Find the header.	 */
	bp1 = bheadp;
	while (bp1 != bp) {
		if (bp1->b_altb == bp)
			bp1->b_altb = (bp->b_altb == bp1) ? NULL : bp->b_altb;
		bp2 = bp1;
		bp1 = bp1->b_bufp;
	}
	bp1 = bp1->b_bufp;			/* Next one in chain.	 */
	if (bp2 == NULL)			/* Unlink it.		 */
		bheadp = bp1;
	else
		bp2->b_bufp = bp1;
	while (bp1 != NULL) {			/* Finish with altb's	 */
		if (bp1->b_altb == bp)
			bp1->b_altb = (bp->b_altb == bp1) ? NULL : bp->b_altb;
		bp1 = bp1->b_bufp;
	}

	while ((rec = TAILQ_FIRST(&bp->b_undo))) {
		TAILQ_REMOVE(&bp->b_undo, rec, next);
		free_undo_record(rec);
	}

	free(bp->b_bname);			/* Release name block	 */
	free(bp);				/* Release buffer block */

	return (TRUE);
}

/*
 * Save some buffers - just call anycb with the arg flag.
 */
int
savebuffers(int f, int n)
{
	if (anycb(f) == ABORT)
		return (ABORT);
	return (TRUE);
}

/*
 * Listing buffers.
 */
static int listbuf_ncol;

static int	listbuf_goto_buffer(int f, int n);
static int	listbuf_goto_buffer_one(int f, int n);
static int	listbuf_goto_buffer_helper(int f, int n, int only);
static struct buffer *listbuf(void);

static PF listbuf_pf[] = {
	listbuf_goto_buffer
};
static PF listbuf_one[] = {
	listbuf_goto_buffer_one
};

static struct KEYMAPE (2) listbufmap = {
	2,
	2,
	rescan,
	{
		{
			CCHR('M'), CCHR('M'), listbuf_pf, NULL
		},
		{
			'1', '1', listbuf_one, NULL
		}
	}
};

/*
 * Display the buffer list. This is done
 * in two parts. The "makelist" routine figures out
 * the text, and puts it in a buffer. "popbuf"
 * then pops the data onto the screen. Bound to
 * "C-x C-b".
 */
int
listbuffers(int f, int n)
{
	struct buffer	*bp;
	struct line	*lp;
	int		 line;

	if ((bp = listbuf()) == NULL)
		return (FALSE);
	/* where makelist() put dot, which popselect() moves to the top */
	lp = bp->b_dotp;
	line = bp->b_dotline;
	if (popselect(bp) != TRUE)
		return (FALSE);
	curwp->w_dotp = lp;
	curwp->w_doto = bp->b_doto = 4;
	curwp->w_dotline = line;
	curwp->w_rflag |= WFMOVE;
	return (TRUE);
}

/*
 * Show the list of buffers, in another window, without going there, as
 * at start up with several files.
 */
int
showbuflist(void)
{
	struct buffer	*bp;
	struct mgwin	*wp;

	if ((bp = listbuf()) == NULL || (wp = popbuf(bp, WNONE)) == NULL)
		return (FALSE);
	wp->w_dotp = bp->b_dotp; /* fix up if window already on screen */
	wp->w_doto = bp->b_doto;
	return (TRUE);
}

/*
 * The *Buffer List*, made anew, in its mode over that of a pop-up, for
 * q to close it.
 */
static struct buffer *
listbuf(void)
{
	static int		 initialized = 0;
	struct buffer		*bp;

	if (!initialized) {
		if (maps_add((KEYMAP *)&listbufmap, "buffer-list") != TRUE)
			return (NULL);
		initialized = 1;
	}
	if ((bp = makelist()) == NULL)
		return (NULL);
	bp->b_modes[2] = name_mode("buffer-list");
	bp->b_nmodes = 2;
	return (bp);
}

/*
 * This routine rebuilds the text for the
 * list buffers command. Return pointer
 * to new list if everything works.
 * Return NULL if there is an error (if
 * there is no memory).
 */
static struct buffer *
makelist(void)
{
	int		w = ncol / 2;
	struct buffer	*bp, *blp;
	struct line	*lp, *cur = NULL;
	int		 curline = 1;

	if ((blp = popbuffer("*Buffer List*", popmode("view"))) == NULL)
		return (NULL);

	listbuf_ncol = ncol;		/* cache ncol for listbuf_goto_buffer */

	if (addlinef(blp, "%-*s%s", w, " MR Buffer", "Size   File") == FALSE ||
	    addlinef(blp, "%-*s%s", w, " -- ------", "----   ----") == FALSE)
		return (NULL);

	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		RSIZE nbytes;

		nbytes = 0;			/* Count bytes in buf.	 */
		if (bp != blp) {
			lp = bfirstlp(bp);
			while (lp != bp->b_headp) {
				nbytes += llength(lp) + 1;
				lp = lforw(lp);
			}
			if (nbytes)
				nbytes--;	/* no bonus newline	 */
		}

		if (addlinef(blp, "%c%c%c %-*.*s%c%-6d %-*s",
		    (bp == curbp) ? '>' : ' ',	/* current buffer ? */
		    ((bp->b_flag & BFCHG) != 0) ? '*' : ' ',	/* changed ? */
		    ((bp->b_flag & BFREADONLY) != 0) ? '*' : ' ',
		    w - 5,		/* four chars already written */
		    w - 5,		/* four chars already written */
		    bp->b_bname,	/* buffer name */
		    (int)strlen(bp->b_bname) < w - 5 ? ' ' : '$', /* truncated? */
		    nbytes,		/* buffer size */
		    w - 7,		/* seven chars already written */
		    bp->b_fname) == FALSE)
			return (NULL);
		if (bp == curbp) {
			cur = blastlp(blp);
			curline = blp->b_lines;
		}
	}
	/* dot on the current buffer */
	blp->b_dotp = cur != NULL ? cur : bfirstlp(blp);
	blp->b_doto = 0;
	blp->b_dotline = curline;
	return (blp);				/* All done		 */
}

static int
listbuf_goto_buffer(int f, int n)
{
	return (listbuf_goto_buffer_helper(f, n, 0));
}

static int
listbuf_goto_buffer_one(int f, int n)
{
	return (listbuf_goto_buffer_helper(f, n, 1));
}

/*
 * RET in the buffer list: close it, and show the buffer on the line in
 * the window it was asked from, the only one with only.
 */
static int
listbuf_goto_buffer_helper(int f, int n, int only)
{
	struct buffer	*bp;
	char		*line = NULL;
	int		 i, ret = FALSE;

	if (curwp->w_dotp->l_text[listbuf_ncol/2 - 1] == '$')
		return(dobeep_msg("buffer name truncated"));

	if ((line = malloc(listbuf_ncol/2)) == NULL)
		return (FALSE);

	memcpy(line, curwp->w_dotp->l_text + 4, listbuf_ncol/2 - 5);
	for (i = listbuf_ncol/2 - 6; i > 0; i--) {
		if (line[i] != ' ') {
			line[i + 1] = '\0';
			break;
		}
	}
	if (i == 0)
		goto cleanup;

	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		if (strcmp(bp->b_bname, line) == 0)
			break;
	}
	if (bp == NULL)
		goto cleanup;
	if (bp == curbp) {
		ret = dobeep_msg("That is the list itself");
		goto cleanup;
	}

	if (popdone(curbp) != TRUE)
		goto cleanup;
	curbp = bp;
	if (showbuffer(bp, curwp, WFFRAME | WFFULL) != TRUE)
		goto cleanup;

	if (only)
		ret = (onlywind(FFRAND, 1));
	else
		ret = TRUE;

cleanup:
	free(line);

	return (ret);
}

/*
 * The argument "fmt" points to a format string.  Append this line to the
 * buffer. Handcraft the EOL on the end.  Return TRUE if it worked and
 * FALSE if you ran out of room.
 */
int
addlinef(struct buffer *bp, char *fmt, ...)
{
	va_list		 ap;
	struct line	*lp;

	if ((lp = lalloc(0)) == NULL)
		return (FALSE);
	va_start(ap, fmt);
	if (vasprintf(&lp->l_text, fmt, ap) == -1) {
		lfree(lp);
		va_end(ap);
		return (FALSE);
	}
	lp->l_used = strlen(lp->l_text);
	va_end(ap);

	lappend(bp, lp);

	return (TRUE);
}

/*
 * Look through the list of buffers, giving the user a chance to save them.
 * Return TRUE if there are any changed buffers afterwards.  Buffers that don't
 * have an associated file don't count.  Return FALSE if there are no changed
 * buffers.  Return ABORT if an error occurs or if the user presses c-g.
 */
int
anycb(int f)
{
	struct buffer	*bp;
	int		 s = FALSE, save = FALSE, save2 = FALSE, ret;
	char		 pbuf[NFILEN + 11];

	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		if (*(bp->b_fname) != '\0' && (bp->b_flag & BFCHG) != 0) {
			ret = snprintf(pbuf, sizeof(pbuf), "Save file %s",
			    bp->b_fname);
			if (ret < 0 || ret >= (int)sizeof(pbuf)) {
				(void)dobeep_msg("Error: filename too long!");
				return (UERROR);
			}
			if ((f == TRUE || (save = eyorn(pbuf)) == TRUE) &&
			    (save2 = buffsave(bp)) == TRUE) {
				bp->b_flag &= ~BFCHG;
				upmodes(bp);
			} else {
				if (save2 == FIOERR)
					return (save2);
				s = TRUE;
			}
			if (save == ABORT)
				return (save);
			save = TRUE;
		}
	}
	if (save == FALSE /* && kbdmop == NULL */ )	/* experimental */
		ewprintf("(No files need saving)");
	return (s);
}

/*
 * Search for a buffer, by name.
 * If not found, and the "cflag" is TRUE,
 * create a new buffer. Return pointer to the found
 * (or new) buffer.
 */
struct buffer *
bfind(const char *bname, int cflag)
{
	struct buffer	*bp;

	bp = bheadp;
	while (bp != NULL) {
		if (strcmp(bname, bp->b_bname) == 0)
			return (bp);
		bp = bp->b_bufp;
	}
	if (cflag != TRUE)
		return (NULL);

	bp = bnew(bname);

	return (bp);
}

/*
 * Create a new buffer and put it in the list of
 * all buffers.
 */
static struct buffer *
bnew(const char *bname)
{
	struct buffer	*bp, **bpp;
	struct line	*lp;
	int		 i;
	size_t		len;

	bp = calloc(1, sizeof(struct buffer));
	if (bp == NULL) {
		dobeep();
		ewprintf("Can't get %d bytes", sizeof(struct buffer));
		return (NULL);
	}
	if ((lp = lalloc(0)) == NULL) {
		free(bp);
		return (NULL);
	}
	bp->b_altb = bp->b_bufp = NULL;
	bp->b_dotp = lp;
	bp->b_doto = 0;
	bp->b_markp = NULL;
	bp->b_marko = 0;
	bp->b_flag = defb_flag;
	/* if buffer name starts and ends with '*', we ignore changes */
	len = strlen(bname);
	if (len) {
		if (bname[0] == '*' && bname[len - 1] == '*')
			bp->b_flag |= BFIGNDIRTY;
	}
	bp->b_nwnd = 0;
	bp->b_headp = lp;
	bp->b_nmodes = defb_nmodes;
	TAILQ_INIT(&bp->b_undo);
	bp->b_undoptr = NULL;
	i = 0;
	do {
		bp->b_modes[i] = defb_modes[i];
	} while (i++ < defb_nmodes);
	bp->b_fname[0] = '\0';
	bp->b_cwd[0] = '\0';
	bzero(&bp->b_fi, sizeof(bp->b_fi));
	lp->l_fp = lp;
	lp->l_bp = lp;
	/* unused until it is shown, so at the end of the list */
	for (bpp = &bheadp; *bpp != NULL; bpp = &(*bpp)->b_bufp)
		;
	*bpp = bp;
	bp->b_dotline = bp->b_markline = 1;
	bp->b_lines = 1;
	bp->b_nlseq = "\n";		/* use unix default */
	bp->b_nlchr = bp->b_nlseq;
	bp->b_tabw = defb_tabw;
	bp->b_fillcol = defb_fillcol;
	if ((bp->b_bname = strdup(bname)) == NULL) {
		dobeep();
		ewprintf("Can't get %d bytes", strlen(bname) + 1);
		return (NULL);
	}

	return (bp);
}

/*
 * This routine blows away all of the text
 * in a buffer. If the buffer is marked as changed
 * then we ask if it is ok to blow it away; this is
 * to save the user the grief of losing text. The
 * window chain is nearly always wrong if this gets
 * called; the caller must arrange for the updates
 * that are required. Return TRUE if everything
 * looks good.
 */
int
bclear(struct buffer *bp)
{
	struct line	*lp;
	int		 s;

	/* Has buffer changed, and do we care? */
	if (!(bp->b_flag & BFIGNDIRTY) && (bp->b_flag & BFCHG) != 0 &&
	    (s = eyesno("Buffer modified; kill anyway")) != TRUE)
		return (s);
	bp->b_flag &= ~BFCHG;	/* Not changed		 */
	bp->b_put = NULL;
	while ((lp = lforw(bp->b_headp)) != bp->b_headp)
		lfree(lp);
	bp->b_dotp = bp->b_headp;	/* Fix dot */
	bp->b_doto = 0;
	bp->b_markp = NULL;	/* Invalidate "mark"	 */
	bp->b_marko = 0;
	bp->b_dotline = bp->b_markline = 1;
	bp->b_lines = 1;

	return (TRUE);
}

/*
 * Display the given buffer in the given window. Flags indicated
 * action on redisplay. Update modified flag so insert loop can check it.
 */
int
showbuffer(struct buffer *bp, struct mgwin *wp, int flags)
{
	struct buffer	*obp;
	struct mgwin	*owp;

	/* Ensure file has not been modified elsewhere */
	if (fchecktime(bp) != TRUE)
		bp->b_flag |= BFDIRTY;

	if (wp->w_bufp == bp) {	/* Easy case! */
		wp->w_rflag |= flags;
		return (TRUE);
	}
	/* First, detach the old buffer from the window */
	if ((bp->b_altb = obp = wp->w_bufp) != NULL) {
		if (--obp->b_nwnd == 0) {
			obp->b_dotp = wp->w_dotp;
			obp->b_doto = wp->w_doto;
			obp->b_markp = wp->w_markp;
			obp->b_marko = wp->w_marko;
			obp->b_dotline = wp->w_dotline;
			obp->b_markline = wp->w_markline;
		}
	}
	/*
	 * A buffer is used when it is shown in the window being worked
	 * in, not popped up in another; a cycle walks the list as is.
	 */
	if (wp == curwp && !(thisflag & CFBUFCYC)) {
		bfront(obp);
		bfront(bp);
	}
	/* Now, attach the new buffer to the window */
	wp->w_bufp = bp;
	wp->w_markact = FALSE;
	wp->w_rect = FALSE;

	if (bp->b_nwnd++ == 0) {	/* First use.		 */
		wp->w_dotp = bp->b_dotp;
		wp->w_doto = bp->b_doto;
		wp->w_markp = bp->b_markp;
		wp->w_marko = bp->b_marko;
		wp->w_dotline = bp->b_dotline;
		wp->w_markline = bp->b_markline;
	} else
		/* already on screen, steal values from other window */
		for (owp = wheadp; owp != NULL; owp = owp->w_wndp)
			if (owp->w_bufp == bp && owp != wp) {
				wp->w_dotp = owp->w_dotp;
				wp->w_doto = owp->w_doto;
				wp->w_markp = owp->w_markp;
				wp->w_marko = owp->w_marko;
				wp->w_dotline = owp->w_dotline;
				wp->w_markline = owp->w_markline;
				break;
			}
	wp->w_rflag |= WFMODE | flags;

	return (TRUE);
}

/*
 * Augment a buffer name with a number, if necessary
 *
 * If more than one file of the same basename() is open,
 * the additional buffers are named "file<2>", "file<3>", and
 * so forth.  This function adjusts a buffer name to
 * include the number, if necessary.
 */
int
augbname(char *bn, const char *fn, size_t bs)
{
	size_t	 len;

	if ((len = xbasename(bn, fn, bs)) >= bs)
		return (FALSE);
	return (uniqbname(bn, len, bs));
}

/*
 * Make the name in bn, len bytes long and with room for bs, unique
 * among the buffers by adding <2>, <3> ... to it.
 */
int
uniqbname(char *bn, size_t len, size_t bs)
{
	int	 count;

	for (count = 2; bfind(bn, FALSE) != NULL; count++)
		if ((size_t)snprintf(bn + len, bs - len, "<%d>", count) >=
		    bs - len)
			return (FALSE);
	return (TRUE);
}

/*
 * Give bp the name bn, and show it in the mode lines.
 */
int
setbname(struct buffer *bp, const char *bn)
{
	char	*name;

	if ((name = strdup(bn)) == NULL)
		return (dobeep_msg("Out of memory"));
	free(bp->b_bname);
	bp->b_bname = name;
	upmodes(bp);
	return (TRUE);
}

/*
 * Pop the buffer we got passed onto the screen.
 * Returns a status.
 */
struct mgwin *
popbuf(struct buffer *bp, int flags)
{
	struct mgwin	*wp;

	if (bp->b_nwnd == 0) {	/* Not on screen yet.	 */
		/*
		 * Pick a window for a pop-up: one above or below in
		 * the same columns, or beside a pop-up in the same
		 * rows, else one an earlier pop-up made, so windows
		 * split side by side are left alone; otherwise split
		 * the current window, see splitpop().  Only a new
		 * window is flagged ephemeral.
		 */
		for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
			if (wp != curwp &&
			    ((wp->w_leftcol == curwp->w_leftcol &&
			      wp->w_ntcols == curwp->w_ntcols) ||
			     ((curwp->w_flag & WPOPUP) &&
			      wp->w_toprow == curwp->w_toprow &&
			      wp->w_ntrows == curwp->w_ntrows)))
				break;
		if (wp == NULL)
			for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
				if (wp != curwp && (wp->w_flag & WPOPUP))
					break;
		if (wp != NULL)
			wp->w_flag &= ~WEPHEM;
		else if ((wp = splitpop(flags)) == NULL) {
			if (wheadp->w_wndp == NULL)
				return (NULL);
			/* cannot split: take another window */
			wp = wheadp;
			while (wp != NULL && wp == curwp)
				wp = wp->w_wndp;
			wp->w_flag &= ~WEPHEM;
		}
	} else {
		for (wp = wheadp; wp != NULL; wp = wp->w_wndp) {
			if (wp->w_bufp == bp) {
				wp->w_rflag |= WFFULL | WFFRAME;
				return (wp);
			}
		}
	}

	if (!wp)
		return (NULL);

	if (showbuffer(bp, wp, WFFULL) != TRUE)
		return (NULL);

	return (wp);
}

/*
 * Insert another buffer at dot.  Very useful.
 */
int
bufferinsert(int f, int n)
{
	struct buffer *bp;
	struct line   *clp;
	int	clo, nline;
	char	bufn[NBUFN], *bufp;

	/* Get buffer to use from user */
	if (curbp->b_altb != NULL)
		bufp = eread("Insert buffer (default %s): ", bufn, NBUFN,
		    EFNUL | EFNEW | EFBUF, curbp->b_altb->b_bname);
	else
		bufp = eread("Insert buffer: ", bufn, NBUFN, EFNEW | EFBUF);
	if (bufp == NULL)
		return (ABORT);
	if (bufp[0] == '\0' && curbp->b_altb != NULL)
		bp = curbp->b_altb;
	else if ((bp = bfind(bufp, FALSE)) == NULL)
		return (FALSE);

	if (bp == curbp)
		return(dobeep_msg("Cannot insert buffer into self"));

	/* insert the buffer */
	nline = 0;
	clp = bfirstlp(bp);
	for (;;) {
		for (clo = 0; clo < llength(clp); clo++)
			if (linsert(1, lgetc(clp, clo)) == FALSE)
				return (FALSE);
		if ((clp = lforw(clp)) == bp->b_headp)
			break;
		if (enewline(FFRAND, 1) == FALSE)	/* fake newline */
			return (FALSE);
		nline++;
	}
	if (nline == 1)
		ewprintf("[Inserted 1 line]");
	else
		ewprintf("[Inserted %d lines]", nline);

	clp = curwp->w_linep;		/* cosmetic adjustment	*/
	if (curwp->w_dotp == clp) {	/* for offscreen insert */
		while (nline-- && lback(clp) != curbp->b_headp)
			clp = lback(clp);
		curwp->w_linep = clp;	/* adjust framing.	*/
		curwp->w_rflag |= WFFULL;
	}
	return (TRUE);
}

/*
 * Turn off the dirty bit on this buffer.
 */
int
notmodified(int f, int n)
{
	struct mgwin *wp;

	curbp->b_flag &= ~BFCHG;
	autosave_forget(curbp);
	wp = wheadp;		/* Update mode lines.	 */
	while (wp != NULL) {
		if (wp->w_bufp == curbp)
			wp->w_rflag |= WFMODE;
		wp = wp->w_wndp;
	}
	ewprintf("Modification-flag cleared");
	return (TRUE);
}

/*
 * Popbuf and set all windows to top of buffer.
 */
int
popbuftop(struct buffer *bp, int flags)
{
	struct mgwin *wp;

	bp->b_dotp = bfirstlp(bp);
	bp->b_doto = 0;
	if (bp->b_nwnd != 0) {
		for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
			if (wp->w_bufp == bp) {
				wp->w_dotp = bp->b_dotp;
				wp->w_doto = 0;
				wp->w_rflag |= WFFULL;
			}
	}
	return (popbuf(bp, flags) != NULL);
}

/*
 * The window showing bp, if any.
 */
struct mgwin *
bufwind(struct buffer *bp)
{
	struct mgwin	*wp;

	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp->w_bufp == bp)
			break;
	return (wp);
}

/*
 * The read-only pop-up buffer name, emptied for new text, in mode.
 */
struct buffer *
popbuffer(const char *name, struct maps_s *mode)
{
	struct buffer	*bp;

	bp = bfind(name, TRUE);
	if (bclear(bp) != TRUE)
		return (NULL);
	bp->b_flag |= BFREADONLY;
	bp->b_modes[0] = name_mode("fundamental");
	bp->b_modes[1] = mode;
	bp->b_nmodes = 1;
	return (bp);
}

/*
 * The minor mode of a pop-up buffer, name, with q to close it.  Being
 * minor, a major mode can come on top of it, like diff-mode.
 */
static int	 popquit(int, int);
static int	 popend(struct buffer *, struct mgwin *, int);
static int	 popback(struct buffer *, int);

static PF pop_q[] = {
	popquit			/* q */
};

static struct KEYMAPE (1) popmap = {
	1,
	1,
	rescan,
	{
		{
			'q', 'q', pop_q, NULL
		}
	}
};

static struct mgwin	*popfrom;	/* the window popselect() came from */

struct maps_s *
popmode(const char *name)
{
	if (name_mode(name) == NULL && minor_add((KEYMAP *)&popmap, name) != TRUE)
		return (NULL);
	return (name_mode(name));
}

/*
 * Pop up bp and select its window, see popshow(), remembering the
 * window it was asked from for popdone().
 */
int
popselect(struct buffer *bp)
{
	struct mgwin	*wp;

	if (curwp->w_bufp != bp)
		popfrom = curwp;
	if ((wp = popshow(bp)) == NULL)
		return (FALSE);
	curwp = wp;
	curbp = bp;
	return (TRUE);
}

/*
 * Close the pop-up bp, see popclose(), back in the window popselect()
 * came from.
 */
int
popdone(struct buffer *bp)
{
	return (popback(bp, TRUE));
}

/* q in a pop-up: close it. */
static int
popquit(int f, int n)
{
	return (popdone(curbp));
}

/*
 * Show bp in a pop-up window.  A window split off for it is flagged
 * ephemeral, for popclose() to delete again.
 */
struct mgwin *
popshow(struct buffer *bp)
{
	if (popbuftop(bp, WEPHEM) != TRUE)
		return (NULL);
	return (bufwind(bp));
}

/*
 * Close a pop-up: delete its window if it was split off for it,
 * keeping the rest of the layout, and drop the buffer.  Dot goes back
 * to from, the window the pop-up was asked from.
 */
int
popclose(struct buffer *bp, struct mgwin *from)
{
	return (popend(bp, from, TRUE));
}

/*
 * Close the pop-up bp like popdone(), but keep the buffer, for
 * next-error to go on with.
 */
int
pophide(struct buffer *bp)
{
	return (popback(bp, FALSE));
}

/* See popend(), back in the window popselect() came from. */
static int
popback(struct buffer *bp, int kill)
{
	struct mgwin	*from = popfrom;

	popfrom = NULL;
	return (popend(bp, from, kill));
}

/*
 * See popclose().  Without kill, a window not split off for bp shows
 * the buffer it replaced.
 */
static int
popend(struct buffer *bp, struct mgwin *from, int kill)
{
	struct mgwin	*wp, *owp;

	wp = bufwind(bp);
	owp = curwp == wp ? from : curwp;
	if (wp != NULL && (wp->w_flag & WEPHEM) && wheadp->w_wndp != NULL) {
		curwp = wp;
		curbp = wp->w_bufp;
		(void)delwind(FFRAND, 1);
	} else if (!kill && wp != NULL && bp->b_altb != NULL &&
	    showbuffer(bp->b_altb, wp, WFMODE | WFFRAME | WFFULL) != TRUE)
		return (FALSE);
	/* a reused window gets bp->b_altb, or another from killbuffer */
	if (kill && killbuffer(bp) != TRUE)
		return (FALSE);
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp == owp) {
			curwp = wp;
			curbp = wp->w_bufp;
		}
	return (TRUE);
}

/*
 * Return the working directory for the current buffer, terminated
 * with a '/'. First, try to extract it from the current buffer's
 * filename. If that fails, use global cwd.
 */
int
getbufcwd(char *path, size_t plen)
{
	char cwd[NFILEN];

	if (plen == 0)
		return (FALSE);

	if (!globalwd() && curbp->b_cwd[0] != '\0') {
		(void)strlcpy(path, curbp->b_cwd, plen);
	} else {
		if (getcwdir(cwd, sizeof(cwd)) == FALSE)
			goto error;
		(void)strlcpy(path, cwd, plen);
	}
	return (TRUE);
error:
	path[0] = '\0';
	return (FALSE);
}

/*
 * Ensures a buffer has not been modified elsewhere; e.g. on disk.
 * Prompt the user if it has.
 * Returns TRUE if it has NOT (i.e. buffer is ok to edit).
 * FALSE or ABORT otherwise
 */
int
checkdirty(struct buffer *bp)
{
	int s;

	if ((bp->b_flag & (BFCHG | BFDIRTY)) == 0)
		if (fchecktime(bp) != TRUE)
			bp->b_flag |= BFDIRTY;

	if ((bp->b_flag & (BFDIRTY | BFIGNDIRTY)) == BFDIRTY) {
		s = eynorr("File changed on disk; really edit the buffer");
		switch (s) {
		case TRUE:
			bp->b_flag &= ~BFDIRTY;
			bp->b_flag |= BFIGNDIRTY;
			return (TRUE);
		case REVERT:
			revertbp(curbp);
			return (FALSE);
		default:
			return (s);
		}
	}

	return (TRUE);
}

/*
 * Revert the current buffer to whatever is on disk.
 */
int
revertbuffer(int f, int n)
{
	char fbuf[NFILEN + 32];

	if (curbp->b_fname[0] == 0)
		return(dobeep_msg("Cannot revert buffer not associated "
		    "with any files."));

	snprintf(fbuf, sizeof(fbuf), "Revert buffer from file %s",
	    curbp->b_fname);

	if (eyorn(fbuf) == TRUE)
		return (revertbp(curbp));

	return (FALSE);
}

/*
 * The n'th line of bp, or its last when there are fewer.
 */
static struct line *
nthline(struct buffer *bp, int *n)
{
	struct line *lp = bfirstlp(bp);
	int i;

	for (i = 1; i < *n && lforw(lp) != bp->b_headp; i++)
		lp = lforw(lp);
	*n = i;

	return (lp);
}

/*
 * Reload bp from its file.  Each window showing it keeps its line,
 * and the buffer its own dot when shown nowhere.
 */
int
revertbp(struct buffer *bp)
{
	struct buffer	*obp = curbp;
	struct mgwin	*owp = curwp, *wp, win;
	struct undo_rec	*rec;
	char		 fname[NFILEN];
	int		*lines, lineno, nwin, s;

	if (access(bp->b_fname, F_OK|R_OK) != 0) {
		dobeep();
		if (errno == ENOENT)
			ewprintf("File %s no longer exists!", bp->b_fname);
		else
			ewprintf("File %s is no longer readable!", bp->b_fname);
		return (FALSE);
	}

	/* readin resets every window on the buffer to the top */
	if ((lines = calloc(bp->b_nwnd + 1, sizeof(*lines))) == NULL)
		return (dobeep_msg("Out of memory"));
	nwin = 0;
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		if (wp->w_bufp == bp)
			lines[nwin++] = wp->w_dotline;
	lineno = bp->b_dotline;

	/* Prevent readin from asking if we want to kill the buffer. */
	bp->b_flag &= ~BFCHG;

	/* Clean up undo memory */
	while ((rec = TAILQ_FIRST(&bp->b_undo))) {
		TAILQ_REMOVE(&bp->b_undo, rec, next);
		free_undo_record(rec);
	}

	/* don't use bp->b_fname as src and dist of filename, causes mem overlap */
	strlcpy(fname, bp->b_fname, sizeof(fname));

	/*
	 * readin inserts at dot in the current window, which may show
	 * another buffer: give it a window on bp, as fresh as one just
	 * created for it.
	 */
	memset(&win, 0, sizeof(win));
	win.w_bufp = bp;
	win.w_dotp = win.w_linep = bp->b_headp;
	win.w_dotline = win.w_markline = 1;
	curwp = &win;
	curbp = bp;
	s = readin(fname);
	curwp = owp;
	curbp = obp;

	if (s == TRUE) {
		nwin = 0;
		for (wp = wheadp; wp != NULL; wp = wp->w_wndp) {
			if (wp->w_bufp != bp)
				continue;
			wp->w_dotp = nthline(bp, &lines[nwin]);
			wp->w_dotline = lines[nwin++];
			wp->w_rflag |= WFMOVE;
		}
		bp->b_dotp = nthline(bp, &lineno);
		bp->b_dotline = lineno;
	}
	free(lines);

	return (s);
}

/*
 * Diff the current buffer to what is on disk.
 */
/*ARGSUSED */
int
diffbuffer(int f, int n)
{
	struct buffer	*bp;
	struct line	*lp, *lpend;
	size_t		 len;
	int		 ret;
	char		*text, *ttext;
	char		* const argv[] =
	    {DIFFTOOL, "-u", "-p", curbp->b_fname, "-", (char *)NULL};

	len = 0;

	/* C-u is not supported */
	if (n > 1)
		return (ABORT);

	if (access(DIFFTOOL, X_OK) != 0) {
		dobeep();
		ewprintf("%s not found or not executable.", DIFFTOOL);
		return (FALSE);
	}

	if (curbp->b_fname[0] == 0)
		return(dobeep_msg("Cannot diff buffer not associated with "
		    "any files."));

	lpend = curbp->b_headp;
	for (lp = lforw(lpend); lp != lpend; lp = lforw(lp)) {
		len+=llength(lp);
		if (lforw(lp) != lpend)		/* no implied \n on last line */
			len++;
	}
	if ((text = calloc(len + 1, sizeof(char))) == NULL)
		return(dobeep_msg("Cannot allocate memory."));

	ttext = text;

	for (lp = lforw(lpend); lp != lpend; lp = lforw(lp)) {
		if (llength(lp) != 0) {
			memcpy(ttext, ltext(lp), llength(lp));
			ttext += llength(lp);
		}
		if (lforw(lp) != lpend)		/* no implied \n on last line */
			*ttext++ = *curbp->b_nlchr;
	}

	bp = bfind("*Diff*", TRUE);
	bp->b_flag |= BFREADONLY;
	if (bclear(bp) != TRUE) {
		free(text);
		return (FALSE);
	}

	ret = pipeio(NULL, DIFFTOOL, argv, text, len, bp);

	if (ret == TRUE) {
		eerase();
		if (lforw(bp->b_headp) == bp->b_headp)
			addline(bp, "Diff finished (no differences).");
	}

	free(text);
	return (ret);
}

/*
 * Given a file name, either find the buffer it uses, or create a new
 * empty buffer to put it in.
 */
struct buffer *
findbuffer(char *fn)
{
	struct buffer	*bp;
	char		bname[NBUFN], fname[NBUFN];

	if (strlcpy(fname, fn, sizeof(fname)) >= sizeof(fname)) {
		(void)dobeep_msg("filename too long");
		return (NULL);
	}

	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		if (strcmp(bp->b_fname, fname) == 0)
			return (bp);
	}
	/* Not found. Create a new one, adjusting name first */
	if (augbname(bname, fname, sizeof(bname)) == FALSE)
		return (NULL);

	bp = bfind(bname, TRUE);
	return (bp);
}

/*
 * Add the n bytes of buf to the end of bp, a newline in them ending a
 * line, as tail -f shows a file that grows.  Each window with dot at
 * the end of the buffer follows the new end.  Returns FALSE when out
 * of memory.
 */
int
bufappend(struct buffer *bp, const char *buf, size_t n)
{
	struct mgwin	*wp;
	struct line	*olast, *last;
	const char	*nl;
	size_t		 i, s;
	int		 olen, len, size, ok = FALSE;

	olast = last = blastlp(bp);
	olen = llength(olast);
	if (last == bp->b_headp) {
		/* nothing read yet, b_lines already counts this line */
		if ((last = lalloc(0)) == NULL)
			return (FALSE);
		lappend(bp, last);
		bp->b_lines--;
	}

	for (s = 0; s <= n; s = i + 1) {
		nl = memchr(&buf[s], *bp->b_nlchr, n - s);
		i = nl ? (size_t)(nl - buf) : n;
		len = i - s;
		if (len > 0) {
			/* grow by doubling, a log line may span many reads */
			size = last->l_size;
			if (size < llength(last) + len)
				size *= 2;
			if (size < llength(last) + len)
				size = llength(last) + len;
			if (lrealloc(last, size) == FALSE)
				goto out;
			memcpy(ltext(last) + llength(last), &buf[s], len);
			last->l_used += len;
		}
		if (nl == NULL)
			break;
		if ((last = lalloc(0)) == NULL)
			goto out;
		lappend(bp, last);
	}
	ok = TRUE;
out:
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp) {
		if (wp->w_bufp != bp)
			continue;
		if (wp->w_dotp == olast && wp->w_doto >= olen)
			wineob(wp);
		wp->w_rflag |= WFFULL | WFMODE;
	}
	if (bp->b_nwnd == 0 && bp->b_dotp == olast && bp->b_doto >= olen)
		bufeob(bp);
	return (ok);
}

/*
 * Put the dot bp keeps for when it is shown again at its end.
 */
void
bufeob(struct buffer *bp)
{
	bp->b_dotp = blastlp(bp);
	bp->b_doto = llength(bp->b_dotp);
	bp->b_dotline = bp->b_lines;
}
