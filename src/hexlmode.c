/* This file is in the public domain. */

/*
 * Hexl mode, to look at and patch the bytes of a file.  The text of
 * the buffer is swapped for a dump of it, sixteen bytes to a line:
 *
 * 00000000: 7f45 4c46 0201 0100 0000 0000 0000 0000  .ELF............
 *
 * and swapped back when the mode is left.  A file is written from
 * the bytes of the dump, see hexl_put(), so saving and auto-save
 * work as in any buffer.  The buffer is read-only to all but the
 * commands here: a key typed on a hex digit replaces that digit, one
 * typed in the text column replaces the byte with that character.
 * Bytes are not inserted or deleted, the file keeps its size.
 */

#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"
#include "key.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

#define HEXL_WIDTH	(HEXL_TEXT + HEXL_BYTES)

static int	 hexl_insert(int, int);
static int	 hexl_exit(int, int);
static int	 hexl_goto(int, int);
static int	 hexl_other(int, int);
static int	 hexl_put(FILE *, struct buffer *);

static PF hexl_chars[0x7f - ' '];	/* SPC to ~, set by hexlmode_init() */

static PF hexl_prefix[] = {
	NULL,		/* ^C and ESC, see the maps below */
};

static PF hexl_tab[] = {
	hexl_other,	/* ^I */
};

static PF hexl_cc[] = {
	hexl_exit,	/* ^C */
};

static PF hexl_metaj[] = {
	hexl_goto,	/* j */
};

static struct KEYMAPE (1) hexl_ccmap = {
	1,
	1,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), hexl_cc, NULL }
	}
};

static struct KEYMAPE (1) hexl_metamap = {
	1,
	1,
	rescan,
	{
		{ 'j', 'j', hexl_metaj, NULL }
	}
};

static struct KEYMAPE (4) hexlmodemap = {
	4,
	4,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), hexl_prefix, (KEYMAP *)&hexl_ccmap },
		{ CCHR('I'), CCHR('I'), hexl_tab, NULL },
		{ CCHR('['), CCHR('['), hexl_prefix, (KEYMAP *)&hexl_metamap },
		{ ' ', '~', hexl_chars, NULL }
	}
};

/* The column of the first hex digit of byte k of a line. */
static int
hexcol(int k)
{
	return (HEXL_HEX + 2 * k + k / 2);
}

/* The value of a hex digit, or -1. */
static int
hexval(int c)
{
	if (isdigit(c))
		return (c - '0');
	if (isxdigit(c))
		return (tolower(c) - 'a' + 10);
	return (-1);
}

/*
 * Byte k of the dump line lp, or -1 when the line is not that long,
 * which the last one of a file seldom is.
 */
static int
hexl_byte(const struct line *lp, int k)
{
	int	 col = hexcol(k), hi, lo;

	if (col + 1 >= llength(lp) || (hi = hexval(lgetc(lp, col))) < 0 ||
	    (lo = hexval(lgetc(lp, col + 1))) < 0)
		return (-1);
	return (hi << 4 | lo);
}

/* Show byte k of a line as b, in the hex and in the text of text. */
static void
hexl_show(char *text, int k, int b)
{
	text[hexcol(k)] = "0123456789abcdef"[b >> 4];
	text[hexcol(k) + 1] = "0123456789abcdef"[b & 15];
	text[HEXL_TEXT + k] = b >= ' ' && b < 0x7f ? b : '.';
}

/*
 * True for a buffer that holds a dump.  That is by how it is
 * written and not by its mode, which another mode may replace.
 */
static int
hexl_buffer(const struct buffer *bp)
{
	return (bp->b_put == hexl_put);
}

/*
 * The bytes of bp in a block for the caller to free, *lenp of them:
 * of its dump, or of its text with a newline between the lines.
 */
static char *
hexl_bytes(struct buffer *bp, int dump, size_t *lenp)
{
	struct line	*lp;
	char	*buf;
	size_t	 len = 0, size = 0;
	int	 c, k;

	for (lp = bfirstlp(bp); lp != bp->b_headp; lp = lforw(lp))
		size += dump ? HEXL_BYTES : llength(lp) + 1;
	if ((buf = malloc(size + 1)) == NULL)
		return (NULL);
	for (lp = bfirstlp(bp); lp != bp->b_headp; lp = lforw(lp)) {
		if (dump) {
			for (k = 0; k < HEXL_BYTES &&
			    (c = hexl_byte(lp, k)) >= 0; k++)
				buf[len++] = c;
			continue;
		}
		if (llength(lp) > 0)
			memcpy(buf + len, ltext(lp), llength(lp));
		len += llength(lp);
		if (lforw(lp) != bp->b_headp)
			buf[len++] = *bp->b_nlchr;
	}
	*lenp = len;
	return (buf);
}

/* Append a line of n bytes to bp. */
static int
hexl_addline(struct buffer *bp, const char *text, int n)
{
	struct line	*lp;

	if ((lp = lalloc(n)) == NULL)
		return (FALSE);
	if (n > 0)
		memcpy(ltext(lp), text, n);
	lappend(bp, lp);
	return (TRUE);
}

/*
 * Swap the lines of bp for new ones made of the len bytes at buf: a
 * dump of them, or the text they are.  What undo knew is of the old
 * lines and goes with them.  Every window on the buffer is put at
 * its start.
 */
static int
hexl_swap(struct buffer *bp, const char *buf, size_t len, int dump)
{
	struct undo_rec	*rec;
	struct mgwin	*wp;
	char	 line[HEXL_WIDTH + 1];
	const char	*nl;
	size_t	 i, n;
	int	 k, s = TRUE, flag = bp->b_flag;

	bp->b_flag |= BFIGNDIRTY;
	(void)bclear(bp);
	bp->b_flag = flag;
	while ((rec = TAILQ_FIRST(&bp->b_undo)) != NULL) {
		TAILQ_REMOVE(&bp->b_undo, rec, next);
		free_undo_record(rec);
	}
	bp->b_undoptr = NULL;

	for (i = 0; dump && i < len && s == TRUE; i += HEXL_BYTES) {
		memset(line, ' ', sizeof(line));
		(void)snprintf(line, sizeof(line), "%08zx:", i);
		line[9] = ' ';
		for (k = 0; k < HEXL_BYTES && i + k < len; k++)
			hexl_show(line, k, (unsigned char)buf[i + k]);
		s = hexl_addline(bp, line, HEXL_TEXT + k);
	}
	for (i = 0; !dump && s == TRUE; i += n + 1) {
		nl = memchr(buf + i, *bp->b_nlchr, len - i);
		n = nl != NULL ? (size_t)(nl - (buf + i)) : len - i;
		s = hexl_addline(bp, buf + i, n);
		if (nl == NULL)
			break;
	}
	/* a buffer has a line, if an empty one */
	if (bfirstlp(bp) == bp->b_headp)
		s = hexl_addline(bp, "", 0);

	bp->b_lines = 0;
	for (bp->b_dotp = bfirstlp(bp); bp->b_dotp != bp->b_headp;
	    bp->b_dotp = lforw(bp->b_dotp))
		bp->b_lines++;
	bp->b_dotp = bfirstlp(bp);
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp) {
		if (wp->w_bufp != bp)
			continue;
		wp->w_dotp = wp->w_linep = bfirstlp(bp);
		wp->w_doto = dump && llength(wp->w_dotp) > HEXL_HEX ?
		    HEXL_HEX : 0;
		wp->w_dotline = 1;
		wp->w_markp = NULL;
		wp->w_marko = 0;
		wp->w_markact = FALSE;
		wp->w_rflag |= WFFULL | WFMODE;
	}
	return (s);
}

/*
 * Write the bytes of the dump in bp to ffp, for ffputbuf().
 */
static int
hexl_put(FILE *ffp, struct buffer *bp)
{
	char	*buf;
	size_t	 len;
	int	 s = FIOSUC;

	if ((buf = hexl_bytes(bp, TRUE, &len)) == NULL)
		return (FIOERR);
	if (fwrite(buf, 1, len, ffp) != len) {
		dobeep();
		ewprintf("Write I/O error");
		s = FIOERR;
	}
	free(buf);
	return (s);
}

/*
 * Take the mode off bp without a word, for readin(): the text read
 * from the file is not a dump.
 */
void
hexl_forget(struct buffer *bp)
{
	struct buffer	*obp = curbp;

	if (!buf_hasmode(bp, "hexl"))
		return;
	curbp = bp;
	(void)changemode(FFARG, 0, "hexl");
	curbp = obp;
}

/*
 * Toggle hexl mode: swap the text of the buffer for a dump of it,
 * or the dump for the text.
 */
static int
hexlmode(int f, int n)
{
	char	*buf;
	size_t	 len;
	int	 on, s, was = hexl_buffer(curbp);

	if (inrc)
		return (dobeep_msg("hexl-mode is for a buffer"));
	on = (f & FFARG) ? n > 0 : !was;
	if (on == was)
		return (TRUE);
	if ((buf = hexl_bytes(curbp, was, &len)) == NULL)
		return (dobeep_msg("Out of memory"));
	s = hexl_swap(curbp, buf, len, on);
	free(buf);
	curbp->b_put = on ? hexl_put : NULL;
	if (on) {
		(void)changemode(FFARG, 1, "hexl");
		curbp->b_flag |= BFREADONLY;
		ewprintf("C-c C-c to leave, TAB between hex and text");
	} else {
		/* writable again, if the file is */
		if (curbp->b_fname[0] == '\0' ||
		    access(curbp->b_fname, W_OK) == 0 || errno == ENOENT)
			curbp->b_flag &= ~BFREADONLY;
		(void)changemode(FFARG, 0, "hexl");
		automode(curbp->b_fname);
	}
	return (s);
}

static int
hexl_exit(int f, int n)
{
	return (hexlmode(FFARG, 0));
}

/*
 * Visit a file and show its bytes.
 */
static int
hexl_findfile(int f, int n)
{
	int	 s;

	if ((s = filevisit(f, n)) != TRUE)
		return (s);
	return (hexlmode(FFARG, 1));
}

/*
 * Which byte of its line dot is on, or -1 between them.  *textp says
 * if it is on the character of the byte, and *lowp if on the second
 * of its hex digits.
 */
static int
hexl_at(int *textp, int *lowp)
{
	int	 k, o = curwp->w_doto;

	*textp = *lowp = 0;
	if (o >= HEXL_TEXT) {
		*textp = 1;
		if ((k = o - HEXL_TEXT) >= HEXL_BYTES)
			return (-1);
	} else if (o < HEXL_HEX || (o - HEXL_HEX) % 5 == 4)
		return (-1);
	else {
		k = (o - HEXL_HEX) / 5 * 2 + (o - HEXL_HEX) % 5 / 2;
		*lowp = (o - HEXL_HEX) % 5 % 2;
	}
	return (hexl_byte(curwp->w_dotp, k) < 0 ? -1 : k);
}

/*
 * Go between the hex digits of a byte and its character.
 */
static int
hexl_other(int f, int n)
{
	int	 k, low, text;

	/* from the address, to the first byte, if the line has one */
	if ((k = hexl_at(&text, &low)) < 0 &&
	    hexl_byte(curwp->w_dotp, k = 0) < 0)
		return (FALSE);
	curwp->w_doto = text ? hexcol(k) : HEXL_TEXT + k;
	curwp->w_rflag |= WFMOVE;
	return (TRUE);
}

/*
 * Replace what dot is on with the key typed, and move on: a hex
 * digit, or the character of a byte, and with it the other form of
 * the byte.
 */
static int
hexl_insert(int f, int n)
{
	struct line	*lp = curwp->w_dotp;
	int	 b, c, k, low, text;

	c = key.k_chars[key.k_count - 1];
	if ((k = hexl_at(&text, &low)) < 0)
		return (dobeep_msg("No byte here"));
	b = hexl_byte(lp, k);
	if (text)
		b = c;
	else if (hexval(c) < 0)
		return (dobeep_msg("Not a hex digit"));
	else
		b = low ? (b & 0xf0) | hexval(c) : (b & 0x0f) | hexval(c) << 4;

	/* one change to undo, from the digits to the character */
	undo_add_change(lp, hexcol(k), HEXL_TEXT + k + 1 - hexcol(k));
	hexl_show(ltext(lp), k, b);
	lchange(WFEDIT);

	/* on to the next digit or character, on the next line if need be */
	if (!text && !low)
		curwp->w_doto++;
	else if (hexl_byte(lp, k + 1) >= 0 && k + 1 < HEXL_BYTES)
		curwp->w_doto = text ? HEXL_TEXT + k + 1 : hexcol(k + 1);
	else if (lforw(lp) != curbp->b_headp) {
		curwp->w_dotp = lforw(lp);
		curwp->w_dotline++;
		curwp->w_doto = text ? HEXL_TEXT : HEXL_HEX;
		curwp->w_rflag |= WFMOVE;
	}
	return (TRUE);
}

/*
 * Go to the byte at an address, given in hex.
 */
static int
hexl_goto(int f, int n)
{
	struct line	*lp;
	char	 buf[32], *bufp, *end;
	unsigned long	 addr, i;
	int	 line = 1;

	if ((bufp = eread("Hex address: ", buf, sizeof(buf), EFNEW)) == NULL)
		return (ABORT);
	if (bufp[0] == '\0')
		return (FALSE);
	addr = strtoul(bufp, &end, 16);
	if (*end != '\0')
		return (dobeep_msg("Not a hex address"));
	lp = bfirstlp(curbp);
	for (i = addr / HEXL_BYTES; i > 0 && lforw(lp) != curbp->b_headp; i--) {
		lp = lforw(lp);
		line++;
	}
	if (i > 0 || hexl_byte(lp, addr % HEXL_BYTES) < 0)
		return (dobeep_msg("Past the end of the file"));
	curwp->w_dotp = lp;
	curwp->w_dotline = line;
	curwp->w_doto = hexcol(addr % HEXL_BYTES);
	curwp->w_rflag |= WFMOVE;
	return (TRUE);
}

void
hexlmode_init(void)
{
	size_t	 i;

	for (i = 0; i < NELEMS(hexl_chars); i++)
		hexl_chars[i] = hexl_insert;
	funmap_add(hexlmode, "hexl-mode", 0);
	funmap_add(hexl_exit, "hexl-mode-exit", 0);
	funmap_add(hexl_findfile, "hexl-find-file", 1);
	funmap_add(hexl_goto, "hexl-goto-hex-address", 1);
	funmap_add(hexl_insert, "hexl-self-insert", 0);
	funmap_add(hexl_other, "hexl-toggle-column", 0);
	maps_add((KEYMAP *)&hexlmodemap, "hexl");
}
