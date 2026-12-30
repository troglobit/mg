/* This file is in the public domain. */

/*
 * Shell script mode.  Tags the buffer so that syntax highlighting
 * picks the shell rules, and sets the buffer up for shell scripts:
 * tab width eight, hard tabs, and RET and TAB indent by the blocks
 * of the script.  Enable per file type in ~/.mg with, e.g.:
 *
 *	auto-execute *.sh shell-script-mode
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

/* Pull in from modes.c */
extern int changemode(int, int, char *);

/* How many lines back to look for the start of a here document */
#define SH_HEREMAX	500

static int	 sh_indent(int, int);
static int	 sh_lfindent(int, int);
static int	 sh_tab(int, int);

static PF shmode_ci[] = {
	sh_tab,		/* ^I */
	rescan,		/* ^J */
	rescan,		/* ^K */
	rescan,		/* ^L */
	sh_lfindent,	/* ^M */
};

static struct KEYMAPE (1) shmodemap = {
	1,
	1,
	rescan,
	{
		{
			CCHR('I'), CCHR('M'), shmode_ci, NULL
		}
	}
};

/*
 * The words that open or close a block.  A closing word first on a
 * line moves that line out, an opening word moves the next line in.
 * After a word with sh_cmd set another command begins, so the word
 * that follows may be one of these too.
 */
static const struct sh_word {
	const char	*sh_word;
	int		 sh_open;
	int		 sh_close;
	int		 sh_cmd;
} sh_words[] = {
	{ "then",  1, 0, 1 },
	{ "do",    1, 0, 1 },
	{ "else",  1, 1, 1 },
	{ "elif",  0, 1, 1 },
	{ "case",  1, 0, 0 },
	{ "{",     1, 0, 1 },
	{ "fi",    0, 1, 0 },
	{ "done",  0, 1, 0 },
	{ "esac",  0, 1, 0 },
	{ "}",     0, 1, 0 },
	{ "if",    0, 0, 1 },
	{ "while", 0, 0, 1 },
	{ "until", 0, 0, 1 },
	{ "!",     0, 0, 1 },
};

/* The entry of sh_words[] for the word s, len bytes long, or NULL. */
static const struct sh_word *
sh_lookup(const char *s, int len)
{
	size_t	 k;

	for (k = 0; k < NELEMS(sh_words); k++)
		if (strlen(sh_words[k].sh_word) == (size_t)len &&
		    memcmp(s, sh_words[k].sh_word, len) == 0)
			return (&sh_words[k]);
	return (NULL);
}

/*
 * The end of the word at offset i of the text s, len bytes long.  A
 * quoted part belongs to the word, with any blanks in it.
 */
static int
sh_wordend(const char *s, int len, int i)
{
	int	 q = 0;

	for (; i < len; i++) {
		if (s[i] == '\\' && q != '\'')
			i++;
		else if (q != 0) {
			if (s[i] == q)
				q = 0;
		} else if (s[i] == '\'' || s[i] == '"')
			q = s[i];
		else if (isspace((unsigned char)s[i]) ||
		    (s[i] != '\0' && strchr(";&|()", s[i]) != NULL))
			break;
	}
	return (i > len ? len : i);
}

/*
 * How many blocks the line opens, less the ones it closes.  What
 * closes a block first on the line is not counted: it moves the
 * line itself, and *lead is set for it.
 */
static int
sh_net(const struct line *lp, int *lead)
{
	const struct sh_word	*w;
	const char	*s = ltext(lp);
	int	 cmd = TRUE, depth = 0, first = TRUE, net = 0;
	int	 c, i, j, len = llength(lp);

	*lead = FALSE;
	for (i = 0; i < len; i = j) {
		c = (unsigned char)s[i];
		j = i + 1;
		if (isspace(c))
			continue;
		if (c == '#')
			break;
		if (c == ';' || c == '&' || c == '|') {
			/* the ;; that ends a case item */
			if (c == ';' && j < len && s[j] == ';') {
				net--;
				j++;
			}
			cmd = TRUE;
		} else if (c == '(') {
			depth++;
			cmd = TRUE;
		} else if (c == ')') {
			/* with no ( before it, a ) ends a case pattern */
			if (depth > 0)
				depth--;
			else if (first)
				*lead = TRUE;
			else
				net++;
			cmd = TRUE;
		} else {
			j = sh_wordend(s, len, i);
			w = sh_lookup(s + i, j - i);
			/* a brace is its own word wherever it is */
			if (w == NULL || (!cmd && c != '{' && c != '}'))
				cmd = FALSE;
			else {
				if (w->sh_close && first)
					*lead = TRUE;
				else if (w->sh_close)
					net--;
				net += w->sh_open;
				cmd = w->sh_cmd;
			}
		}
		first = FALSE;
	}
	return (net + depth);
}

/*
 * The word that ends the here document lp opens, *len bytes long,
 * or NULL when it opens none.  *dash is set for <<-, where tabs may
 * lead the word.  A << in a string or a comment opens nothing, and
 * neither does one before a number, which is a shift.
 */
static const char *
sh_hereword(struct line *lp, int *len, int *dash)
{
	const char	*s = ltext(lp);
	int	 c, i, j, n = llength(lp);

	for (i = 0; i + 2 < n; i++) {
		if (s[i] != '<' || s[i + 1] != '<')
			continue;
		c = syn_class(curbp, lp, i);
		i += 2;
		/* a here string, or text */
		if (s[i] == '<' || c == SYN_STRING || c == SYN_COMMENT)
			continue;
		if ((*dash = (s[i] == '-')))
			i++;
		while (i < n && (s[i] == ' ' || s[i] == '\t'))
			i++;
		if (i < n && strchr("'\"\\", s[i]) != NULL)
			i++;
		for (j = i; j < n && (isalnum((unsigned char)s[j]) ||
		    s[j] == '_'); j++)
			;
		if (j > i && !isdigit((unsigned char)s[i])) {
			*len = j - i;
			return (s + i);
		}
	}
	return (NULL);
}

/*
 * The line that opens the here document the line after lp is in,
 * or NULL when that line is in none.  *dashp, when given, is set for
 * one opened by <<-.
 */
static struct line *
sh_hereopen(struct line *lp, int *dashp)
{
	struct line	*op, *tp;
	const char	*word;
	int	 dash, i, len, n;

	for (op = lp, n = 0; op != curbp->b_headp && n < SH_HEREMAX;
	     op = lback(op), n++) {
		if ((word = sh_hereword(op, &len, &dash)) == NULL)
			continue;
		for (tp = lforw(op); tp != lforw(lp); tp = lforw(tp)) {
			i = 0;
			while (dash && i < llength(tp) &&
			    lgetc(tp, i) == '\t')
				i++;
			if (llength(tp) - i == len &&
			    memcmp(ltext(tp) + i, word, len) == 0)
				return (NULL);
		}
		if (dashp != NULL)
			*dashp = dash;
		return (op);
	}
	return (NULL);
}

/*
 * The natural indent of the current line: that of the previous
 * non-blank line, a level in for each block that line leaves open,
 * and a level out when this line begins by closing one.  A here
 * document counts as part of the line that opens it.
 */
static int
sh_target(void)
{
	struct line	*lp, *op;
	int	 col, lead;

	col = prevlineindent(&lp);
	if (lp != curbp->b_headp) {
		if ((op = sh_hereopen(lback(lp), NULL)) != NULL) {
			lp = op;
			col = lineindent(lp, NULL);
		}
		col += sh_net(lp, &lead) * curbp->b_tabw;
	}
	(void)sh_net(curwp->w_dotp, &lead);
	if (lead)
		col -= curbp->b_tabw;
	return (col < 0 ? 0 : col);
}

/*
 * Indent the line, unless it is in a here document, where the
 * blanks are text.
 */
static int
sh_indent(int f, int n)
{
	if (sh_hereopen(lback(curwp->w_dotp), NULL) != NULL)
		return (TRUE);
	return (setindent(sh_target()));
}

/*
 * Indent the line, or all the lines in the region when the mark is
 * active.  Pressing TAB again adds a level, as does TAB on a blank
 * line that is already indented: for a continuation line, which the
 * words alone do not reveal.  In a here document TAB inserts a tab.
 */
static int
sh_tab(int f, int n)
{
	int	 col, i, target;

	if (curwp->w_markact)
		return (regionlines(sh_indent));
	if (sh_hereopen(lback(curwp->w_dotp), NULL) != NULL)
		return (selfinsert(f, n));

	thisflag |= CFINDT;
	col = lineindent(curwp->w_dotp, &i);
	target = sh_target();
	if ((lastflag & CFINDT) != 0 ||
	    (i == llength(curwp->w_dotp) && col >= target))
		target = col + curbp->b_tabw;
	return (setindent(target));
}

/*
 * Newline and indent, dropping the trailing blanks of the line left
 * behind.  That line moves out first when it begins by closing a
 * block, so a fi lands under its if.  In a here document the new
 * line gets the indent of the one left and nothing else is touched;
 * the first line of one gets no indent, unless it is <<-, which
 * strips the tabs.
 */
static int
sh_lfindent(int f, int n)
{
	struct line	*op;
	int	 bon, dash, lead, s = TRUE;

	if (n < 0)
		return (FALSE);
	if ((op = sh_hereopen(curwp->w_dotp, &dash)) != NULL) {
		if (op == curwp->w_dotp && !dash)
			return (enewline(f, n));
		return (lfindent(f, n));
	}
	bon = undo_boundary_enable(FFRAND, 0);
	deltrailwhite(FFRAND, 1);
	(void)sh_net(curwp->w_dotp, &lead);
	if (lead)
		s = sh_indent(FFRAND, 1);
	if (s != FALSE && (s = enewline(FFRAND, 1)) != FALSE)
		s = sh_indent(FFRAND, n);
	undo_boundary_enable(FFRAND, bon);
	return (s);
}

static int
shmode(int f, int n)
{
	int		 s;

	if ((s = changemode(f, n, "shell-script")) != TRUE)
		return (s);
	if (!buf_hasmode(curbp, "shell-script"))
		return (TRUE);	/* mode was toggled off */

	/*
	 * Tab width eight and hard tabs; here documents with <<-
	 * only strip real tabs.
	 */
	modetabw(8);
	return (notabmode(FFARG, 0));
}

void
shmode_init(void)
{
	funmap_add(shmode, "shell-script-mode", 0);
	funmap_add(sh_indent, "sh-indent", 0);
	funmap_add(sh_lfindent, "sh-indent-and-newline", 0);
	funmap_add(sh_tab, "sh-tab-or-indent", 0);
	delsel_add(sh_lfindent, FALSE);
	maps_add((KEYMAP *)&shmodemap, "shell-script");
#ifdef ENABLE_AUTOEXEC
	(void)add_autoexec("*.sh", "shell-script-mode");
	(void)add_autoexec("*.bash", "shell-script-mode");
	(void)add_autoexec("*.ksh", "shell-script-mode");
	(void)add_autoexec("*.zsh", "shell-script-mode");
	/* rc files have no extension and usually no #! line */
	(void)add_autoexec(".profile", "shell-script-mode");
	(void)add_autoexec(".bash*", "shell-script-mode");
	(void)add_autoexec(".kshrc", "shell-script-mode");
	(void)add_autoexec(".zsh*", "shell-script-mode");
	(void)add_autoexec(".zprofile", "shell-script-mode");
	(void)add_autoexec(".zlog*", "shell-script-mode");
#endif
}
