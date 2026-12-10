/* This file is in the public domain. */

/*
 * Dynamic abbreviations: M-/ completes the word before dot from the
 * words in the buffers.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "def.h"

/*
 * The words found for the abbreviation, nearest first, and the one
 * in the buffer now.  They live from the first M-/ to the last of a
 * row.
 */
static struct {
	char	**word;
	int	  n, size;
	int	  cur;		/* shown now, n for the abbreviation */
	int	  alen;		/* bytes of the abbreviation */
	int	  ilen;		/* bytes inserted after it */
} dab;

static int
dab_isword(int c)
{
	return (isalnum(c) || c == '_' || c >= 0x80);
}

static void
dab_reset(void)
{
	while (dab.n > 0)
		free(dab.word[--dab.n]);
}

/* Remember the word of len bytes at s, unless it was found before. */
static int
dab_add(const char *s, int len)
{
	char	**word;
	int	  i;

	for (i = 0; i < dab.n; i++)
		if (strncmp(dab.word[i], s, len) == 0 &&
		    dab.word[i][len] == '\0')
			return (TRUE);
	if (dab.n == dab.size) {
		if ((word = reallocarray(dab.word, dab.size + 64,
		    sizeof(*word))) == NULL)
			return (FALSE);
		dab.word = word;
		dab.size += 64;
	}
	if ((dab.word[dab.n] = strndup(s, len)) == NULL)
		return (FALSE);
	dab.n++;
	return (TRUE);
}

/*
 * Collect the words of lp that start in [from, to) with the alen
 * bytes at abbrev and go on after them, last first when back.
 */
static int
dab_line(const struct line *lp, int from, int to, const char *abbrev,
    int alen, int back)
{
	const char	*s = ltext(lp);
	int	 i, j, len = llength(lp);

	for (i = back ? to - 1 : from; i >= from && i < to; i += back ? -1 : 1) {
		if (s[i] != abbrev[0] || len - i <= alen ||
		    memcmp(s + i, abbrev, alen) != 0 ||
		    (i > 0 && dab_isword(CHARMASK(s[i - 1]))))
			continue;
		for (j = i + alen; j < len && dab_isword(CHARMASK(s[j])); j++)
			;
		if (j > i + alen && dab_add(s + i, j - i) != TRUE)
			return (FALSE);
	}
	return (TRUE);
}

/*
 * Collect the words for the abbreviation that ends at dot and starts
 * at offset start: from the text before dot, the text after it, and
 * then the other buffers.
 */
static int
dab_collect(int start)
{
	struct buffer	*bp;
	struct line	*dotp = curwp->w_dotp, *lp;
	const char	*abbrev = ltext(dotp) + start;
	int	 alen = dab.alen, s;

	s = dab_line(dotp, 0, start, abbrev, alen, TRUE);
	for (lp = lback(dotp); s == TRUE && lp != curbp->b_headp;
	    lp = lback(lp))
		s = dab_line(lp, 0, llength(lp), abbrev, alen, TRUE);
	if (s == TRUE)
		s = dab_line(dotp, start + 1, llength(dotp), abbrev, alen,
		    FALSE);
	for (lp = lforw(dotp); s == TRUE && lp != curbp->b_headp;
	    lp = lforw(lp))
		s = dab_line(lp, 0, llength(lp), abbrev, alen, FALSE);
	for (bp = bheadp; s == TRUE && bp != NULL; bp = bp->b_bufp) {
		if (bp == curbp)
			continue;
		for (lp = bfirstlp(bp); s == TRUE && lp != bp->b_headp;
		    lp = lforw(lp))
			s = dab_line(lp, 0, llength(lp), abbrev, alen, FALSE);
	}
	return (s);
}

/*
 * Complete the word before dot to the nearest word that starts with
 * it.  Again right after, it tries the next word, and gives the text
 * back as it was after the last one.
 */
int
dabbrev(int f, int n)
{
	int	 bon, s = TRUE, start;

	if (!(lastflag & CFDABBREV)) {
		dab_reset();
		for (start = curwp->w_doto; start > 0 &&
		    dab_isword(lgetc(curwp->w_dotp, start - 1)); start--)
			;
		if (start == curwp->w_doto)
			return (dobeep_msg("No word to expand before dot"));
		dab.alen = curwp->w_doto - start;
		dab.ilen = 0;
		if (dab_collect(start) != TRUE)
			return (dobeep_msg("Out of memory"));
		dab.cur = dab.n;
	}
	if (dab.cur == dab.n)
		dab.cur = -1;

	bon = undo_boundary_enable(FFRAND, 0);
	if (dab.ilen > 0) {
		curwp->w_doto -= dab.ilen;
		s = ldelete((RSIZE)dab.ilen, KNONE);
		dab.ilen = 0;
	}
	if (s == TRUE && ++dab.cur < dab.n) {
		dab.ilen = strlen(dab.word[dab.cur]) - dab.alen;
		s = insbytes(dab.word[dab.cur] + dab.alen, dab.ilen);
	}
	undo_boundary_enable(FFRAND, bon);

	thisflag |= CFDABBREV;
	if (s == TRUE && dab.cur == dab.n)
		return (dobeep_msg(dab.n == 0 ? "No dynamic expansion found" :
		    "No further dynamic expansions found"));
	return (s);
}
