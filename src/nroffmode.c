/* This file is in the public domain. */

/*
 * Nroff mode, for manual pages written with the man or mdoc macros.
 * Tags the buffer so that syntax highlighting picks the nroff rules.
 * M-n and M-p move by text line, past the requests, and M-? counts
 * the text lines of the region.  C-c C-n and C-c C-p move by section.
 * C-c C-c formats the buffer and shows the page in *Man*.  Enabled
 * automatically for *.1 to *.9, *.man and *.mdoc files.
 */

#include <ctype.h>
#include <paths.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

#define MAN_BOLD	1
#define MAN_ULINE	2

static int	 nroff_forwtext(int, int);
static int	 nroff_backtext(int, int);
static int	 nroff_count(int, int);
static int	 nroff_nextsect(int, int);
static int	 nroff_prevsect(int, int);
static int	 nroff_view(int, int);

static PF nroffmode_cc_c[] = {
	nroff_view,	/* C-c C-c */
};

static PF nroffmode_cc_np[] = {
	nroff_nextsect,	/* C-c C-n */
	rescan,		/* C-c C-o */
	nroff_prevsect,	/* C-c C-p */
};

static struct KEYMAPE (2) nroffmode_cmap = {
	2,
	2,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), nroffmode_cc_c, NULL },
		{ CCHR('N'), CCHR('P'), nroffmode_cc_np, NULL }
	}
};

static PF nroffmode_cc[] = {
	NULL,		/* ^C */
};

static PF nroffmode_count[] = {
	nroff_count,	/* M-? */
};

static PF nroffmode_np[] = {
	nroff_forwtext,	/* M-n */
	rescan,		/* M-o */
	nroff_backtext,	/* M-p */
};

static struct KEYMAPE (2) nroffmode_metamap = {
	2,
	2,
	rescan,
	{
		{ '?', '?', nroffmode_count, NULL },
		{ 'n', 'p', nroffmode_np, NULL }
	}
};

static PF nroffmode_esc[] = {
	NULL,		/* ^[ */
};

static struct KEYMAPE (2) nroffmodemap = {
	2,
	2,
	rescan,
	{
		{ CCHR('C'), CCHR('C'), nroffmode_cc,
		    (KEYMAP *)&nroffmode_cmap },
		{ CCHR('['), CCHR('['), nroffmode_esc,
		    (KEYMAP *)&nroffmode_metamap }
	}
};

/* The formatted page has no keys of its own, q comes with the pop-up. */
static struct KEYMAPE (1) manmap = {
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

/* A request or macro line, as opposed to a line of text. */
static int
nroff_request(const struct line *lp)
{
	return (llength(lp) > 0 &&
	    (lgetc(lp, 0) == '.' || lgetc(lp, 0) == '\''));
}

static int
nroff_text(const struct line *lp)
{
	return (!nroff_request(lp));
}

/* A line that heads a section or a subsection, in man or mdoc. */
static int
nroff_section(const struct line *lp)
{
	return (llength(lp) >= 3 && lgetc(lp, 0) == '.' &&
	    lgetc(lp, 1) == 'S' && strchr("HhSs", lgetc(lp, 2)) != NULL &&
	    (llength(lp) == 3 || isspace(lgetc(lp, 3))));
}

/*
 * Go to the n:th line on from dot that test takes, or back for a
 * negative n, as far as there are any.
 */
static int
nroff_move(int n, int (*test)(const struct line *), const char *none)
{
	struct line	*lp = curwp->w_dotp, *to = NULL;
	int	 line = curwp->w_dotline, step = n < 0 ? -1 : 1, toline = 0;

	while (n != 0) {
		lp = step > 0 ? lforw(lp) : lback(lp);
		line += step;
		if (lp == curbp->b_headp)
			break;
		if (test(lp)) {
			to = lp;
			toline = line;
			n -= step;
		}
	}
	if (to == NULL)
		return (dobeep_msg(none));
	curwp->w_dotp = to;
	curwp->w_doto = 0;
	curwp->w_dotline = toline;
	curwp->w_rflag |= WFMOVE;
	return (TRUE);
}

static int
nroff_forwtext(int f, int n)
{
	return (nroff_move(n, nroff_text, "No more text lines"));
}

static int
nroff_backtext(int f, int n)
{
	return (nroff_move(-n, nroff_text, "No more text lines"));
}

static int
nroff_nextsect(int f, int n)
{
	return (nroff_move(n, nroff_section, "No more sections"));
}

static int
nroff_prevsect(int f, int n)
{
	return (nroff_move(-n, nroff_section, "No more sections"));
}

/* Count the text lines of the region. */
static int
nroff_count(int f, int n)
{
	struct region	 r;
	struct line	*lp;
	int	 count = 0, lines;

	if (curwp->w_markp == NULL)
		return (dobeep_msg("No mark set in this window"));
	for (lines = linesregion(&r), lp = r.r_linep; lines > 0;
	    lines--, lp = lforw(lp))
		if (nroff_text(lp))
			count++;
	ewprintf("Region has %d text line%s", count, count == 1 ? "" : "s");
	return (TRUE);
}

/*
 * Take in the color escape that starts at s[i], past its ESC [, and
 * keep in sgr what it leaves on.  Returns the offset past it.
 */
static int
man_sgr(const char *s, int i, int len, int *sgr)
{
	int	 c, p = 0;

	for (; i < len; i++) {
		c = (unsigned char)s[i];
		if (isdigit(c)) {
			p = p * 10 + c - '0';
			continue;
		}
		if (c != ';' && c != 'm')
			return (c >= '@' ? i + 1 : i);
		if (p == 0)
			*sgr = 0;
		else if (p == 1)
			*sgr |= MAN_BOLD;
		else if (p == 4)
			*sgr |= MAN_ULINE;
		else if (p == 22)
			*sgr &= ~MAN_BOLD;
		else if (p == 24)
			*sgr &= ~MAN_ULINE;
		p = 0;
		if (c == 'm')
			return (i + 1);
	}
	return (i);
}

/*
 * Take the markup out of a line the formatter printed: a character
 * struck over itself is bold and one struck over an underscore is
 * underlined, the way a printer does it, or the same said with color
 * escapes.  The text goes to out and a SYN_* class for each byte of
 * it to attr, both as long as the line.  Returns the bytes of text.
 */
static int
man_line(const char *s, int len, char *out, char *attr, int *sgr)
{
	int	 a, i = 0, k, n = 0, over, prev = 0;

	while (i < len) {
		if (s[i] == '\033') {
			if (i + 1 < len && s[i + 1] == '[')
				i = man_sgr(s, i + 2, len, sgr);
			else if (i + 1 < len && s[i + 1] == ']') {
				/* a hyperlink, to its BEL or ESC \ */
				for (i += 2; i < len && s[i] != '\a' &&
				    s[i] != '\033'; i++)
					;
				i += (i < len && s[i] == '\033') ? 2 : 1;
			} else
				i += 2;
			continue;
		}
		if (s[i] == '\b' && (n == 0 || i + 1 >= len)) {
			i++;
			continue;
		}
		over = s[i] == '\b';
		i += over;
		if ((k = utf8_seqlen(s[i])) == 0 || k > len - i)
			k = 1;
		if (!over) {
			memcpy(out + n, s + i, k);
			memset(attr + n, *sgr, k);
			prev = n;
			n += k;
			i += k;
			continue;
		}
		a = attr[prev];
		if (k == n - prev && memcmp(out + prev, s + i, k) == 0)
			a |= MAN_BOLD;
		else if (s[i] == '_')
			a |= MAN_ULINE;
		else {
			if (out[prev] == '_' && n - prev == 1)
				a |= MAN_ULINE;
			memcpy(out + prev, s + i, k);
			n = prev + k;
		}
		memset(attr + prev, a, n - prev);
		i += k;
	}
	for (i = 0; i < n; i++)
		attr[i] = (attr[i] & MAN_BOLD) ? SYN_BOLD :
		    (attr[i] & MAN_ULINE) ? SYN_ULINE : SYN_NONE;
	return (n);
}

/*
 * Make text of what the formatter printed to bp.  The classes of a
 * line are kept behind its text, where man_parse() finds them.
 */
static int
man_format(struct buffer *bp)
{
	struct line	*lp;
	char	*buf;
	int	 len, n, sgr = 0;

	for (lp = bfirstlp(bp); lp != bp->b_headp; lp = lforw(lp)) {
		if ((len = llength(lp)) == 0)
			continue;
		if ((buf = malloc(2 * len)) == NULL)
			return (FALSE);
		n = man_line(ltext(lp), len, buf, buf + len, &sgr);
		memmove(buf + n, buf + len, n);
		(void)lsettext(lp, buf, 2 * n);
		lp->l_used = n;
		free(buf);
	}
	return (TRUE);
}

/*
 * The syntax rules of the formatted page: the class of each byte of
 * a line, as man_format() left them behind its text.
 */
int
man_parse(const struct line *lp, int state, char *attr)
{
	int	 c, i, len = llength(lp);

	if (attr == NULL || lp->l_size < 2 * len)
		return (0);
	for (i = 0; i < len; i++) {
		c = lp->l_text[len + i];
		if (c == SYN_BOLD || c == SYN_ULINE)
			attr[i] = c;
	}
	return (0);
}

/*
 * Format the buffer as it stands, saved or not, and show the page in
 * the *Man* buffer, as wide as the screen.  mandoc is asked first,
 * then man, which is told to keep its bold and underline in a pipe,
 * and to print the address of a link, which groff otherwise leaves
 * to the terminal.
 */
static int
nroff_view(int f, int n)
{
	struct buffer	*bp;
	struct line	*lp;
	const char	*cwd;
	char	 cmd[256], dir[NFILEN], *p, *text;
	char	*argv[] = { "sh", "-c", cmd, NULL };
	int	 len = 0, s, width = ncol - 1;

	if (secure)
		return (secure_denied());
	for (lp = bfirstlp(curbp); lp != curbp->b_headp; lp = lforw(lp))
		len += llength(lp) + 1;
	if ((text = malloc(len + 1)) == NULL)
		return (dobeep_msg("Out of memory"));
	for (p = text, lp = bfirstlp(curbp); lp != curbp->b_headp;
	    lp = lforw(lp)) {
		memcpy(p, ltext(lp), llength(lp));
		p += llength(lp);
		*p++ = '\n';
	}
	(void)snprintf(cmd, sizeof(cmd),
	    "if command -v mandoc >/dev/null 2>&1; then "
	    "mandoc -Owidth=%d; else MANWIDTH=%d MAN_KEEP_FORMATTING=1 "
	    "GROFF_NO_SGR=1 MANROFFOPT=-rU0 man -l -; fi", width, width);

	/* an .so in the page is relative to its directory */
	cwd = getbufcwd(dir, sizeof(dir)) == TRUE ? dir : NULL;
	if ((bp = popbuffer("*Man*", popmode("view"))) == NULL ||
	    popselect(bp) != TRUE) {
		free(text);
		return (FALSE);
	}
	bp->b_flag &= ~BFREADONLY;
	s = pipeio(cwd, _PATH_BSHELL, argv, text, len, bp);
	free(text);
	if (s == TRUE && (s = man_format(bp)) != TRUE) {
		(void)bclear(bp);
		(void)dobeep_msg("Out of memory");
	}
	bp->b_flag |= BFREADONLY;
	bp->b_flag &= ~BFCHG;
	(void)changemode(FFARG, 1, "man");
	/* not gotobob(), which leaves the mark at the end of the page */
	(void)setlineno(1);
	curwp->w_rflag |= WFFULL;
	if (s == TRUE)
		ewprintf("q to close");
	return (s);
}

static int
nroffmode(int f, int n)
{
	return (changemode(f, n, "nroff"));
}

void
nroffmode_init(void)
{
	funmap_add(nroffmode, "nroff-mode", 0);
	funmap_add(nroff_forwtext, "nroff-forward-text-line", 0);
	funmap_add(nroff_backtext, "nroff-backward-text-line", 0);
	funmap_add(nroff_count, "nroff-count-text-lines", 0);
	funmap_add(nroff_nextsect, "nroff-next-section", 0);
	funmap_add(nroff_prevsect, "nroff-previous-section", 0);
	funmap_add(nroff_view, "nroff-view", 0);
	maps_add((KEYMAP *)&nroffmodemap, "nroff");
	maps_add((KEYMAP *)&manmap, "man");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.[1-9]", "nroff-mode");
	(void)add_autoexec("*.man", "nroff-mode");
	(void)add_autoexec("*.mdoc", "nroff-mode");
#endif
}
