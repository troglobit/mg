/* This file is in the public domain. */

/*
 * find-file-at-point: go where the text at dot points.  That is the
 * target of a Markdown link, [text](target) or <target>, when dot is
 * in one, or else the word at dot.  A URL is handed to the desktop to
 * open, #heading is a heading of the buffer, as Markdown names it in
 * a link, and anything else a file, with a line, file:12 or
 * file: line 12, and a #heading of its own.
 */

#include <sys/stat.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"

#ifdef __APPLE__
#define LINK_OPEN	"open"
#else
#define LINK_OPEN	"xdg-open"
#endif

/* Whether s starts a URL: a scheme and ://, or mailto: */
static int
link_isurl(const char *s)
{
	const char	*p = s;

	if (strncmp(s, "mailto:", 7) == 0)
		return (TRUE);
	while (isalnum((unsigned char)*p) || *p == '+' || *p == '-' ||
	    *p == '.')
		p++;
	return (p > s && strncmp(p, "://", 3) == 0);
}

/*
 * The target of the Markdown link dot is in, on lp at offset o, into
 * buf: FALSE when dot is in none.
 */
static int
link_markdown(const struct line *lp, int o, char *buf, size_t size)
{
	const char	*s = ltext(lp);
	int	 beg, close, end, i, len = llength(lp), open;

	/* <url>, dot from the < to the > */
	for (beg = o < len && s[o] != '>' ? o : o - 1; beg > 0 &&
	    s[beg] != '<' && s[beg] != '>' &&
	    !isspace((unsigned char)s[beg]); beg--)
		;
	if (beg >= 0 && beg < len && s[beg] == '<') {
		for (end = beg + 1; end < len && s[end] != '>' &&
		    !isspace((unsigned char)s[end]); end++)
			;
		if (end < len && s[end] == '>' && end - beg - 1 < (int)size) {
			memcpy(buf, s + beg + 1, end - beg - 1);
			buf[end - beg - 1] = '\0';
			if (link_isurl(buf))
				return (TRUE);
		}
	}
	/* [text](target "title") or [text](<target>), from the [ to the ) */
	for (i = 0; i + 1 < len; i = close) {
		close = i + 1;
		if (s[i] != ']' || s[i + 1] != '(')
			continue;
		for (open = i; open > 0 && s[open] != '['; open--)
			;
		beg = end = i + 2;
		if (beg < len && s[beg] == '<')
			for (end = ++beg; end < len && s[end] != '>'; end++)
				;
		else
			while (end < len && s[end] != ')' &&
			    !isspace((unsigned char)s[end]))
				end++;
		for (close = end; close < len && s[close] != ')'; close++)
			;
		if (s[open] != '[' || o < open || o > close || end == beg ||
		    end - beg >= (int)size)
			continue;
		memcpy(buf, s + beg, end - beg);
		buf[end - beg] = '\0';
		return (TRUE);
	}
	return (FALSE);
}

/*
 * The word at dot into buf, what is between blanks, quotes and
 * brackets, without the punctuation of the sentence after it.  A line
 * number after it in words, ": line 12", is returned through linep.
 */
static int
link_word(const struct line *lp, int o, char *buf, size_t size, int *linep)
{
	static const char	 stop[] = " \t\"'`<>()[]{}|,;";
	const char	*s = ltext(lp);
	int	 beg, end, len = llength(lp);

	if (o == len && o > 0)
		o--;
	if (o >= len || strchr(stop, s[o]) != NULL)
		return (FALSE);
	for (beg = o; beg > 0 && strchr(stop, s[beg - 1]) == NULL; beg--)
		;
	for (end = o; end < len && strchr(stop, s[end]) == NULL; end++)
		;
	if (len - end >= 7 && s[end - 1] == ':' &&
	    strncmp(s + end, " line ", 6) == 0)
		*linep = atoi(s + end + 6);
	while (end > beg && strchr(".:!?", s[end - 1]) != NULL)
		end--;
	if (end == beg || end - beg >= (int)size)
		return (FALSE);
	memcpy(buf, s + beg, end - beg);
	buf[end - beg] = '\0';
	return (TRUE);
}

/* Hand url to the desktop, which is not waited for. */
static int
link_url(const char *url)
{
	char	*argv[] = { "/bin/sh", "-c",
	    LINK_OPEN " \"$1\" >/dev/null 2>&1 &", "mg", (char *)url, NULL };

	if (runbuf(NULL, argv, NULL) != 0)
		return (FALSE);
	ewprintf("Opening %s", url);
	return (TRUE);
}

/*
 * The line of the heading that Markdown gives the name anchor in a
 * link: its text in lower case, the blanks hyphens, without
 * punctuation.  0 when there is none.
 */
static int
link_heading(const char *anchor)
{
	struct line	*lp;
	char	 slug[NFILEN];
	int	 c, i, line = 0, n;

	for (lp = bfirstlp(curbp); lp != curbp->b_headp; lp = lforw(lp)) {
		line++;
		for (i = 0; i < llength(lp) && lgetc(lp, i) == '#'; i++)
			;
		if (i == 0 || i == llength(lp) || lgetc(lp, i) != ' ')
			continue;
		for (n = 0; i < llength(lp) && n < (int)sizeof(slug) - 1; i++) {
			c = (unsigned char)lgetc(lp, i);
			if (c == ' ' && n > 0)
				slug[n++] = '-';
			else if (c >= 0x80 || isalnum(c) || c == '-' ||
			    c == '_')
				slug[n++] = tolower(c);
		}
		while (n > 0 && slug[n - 1] == '-')
			n--;
		slug[n] = '\0';
		if (strcasecmp(slug, anchor) == 0)
			return (line);
	}
	(void)dobeep_msgs("No heading", anchor);
	return (0);
}

/* Split a :line, or :line:column, off the end of path. */
static void
link_line(char *path, int *linep)
{
	char	*digits, *p = path + strlen(path), *colon = NULL;
	int	 n;

	for (n = 0; n < 2; n++) {
		for (digits = p; p > path && isdigit((unsigned char)p[-1]); p--)
			;
		if (p == digits || p == path || p[-1] != ':')
			break;
		colon = --p;
	}
	if (colon != NULL) {
		*linep = atoi(colon + 1);
		*colon = '\0';
	}
}

/* Whether the file name is of a kind to look at, not to edit. */
static int
link_isimage(const char *name)
{
	static const char *const	 ext[] = { ".png", ".jpg", ".jpeg",
	    ".gif", ".svg", ".webp", ".pdf" };
	const char	*dot = strrchr(name, '.');
	size_t	 i;

	for (i = 0; dot != NULL && i < NELEMS(ext); i++)
		if (strcasecmp(dot, ext[i]) == 0)
			return (TRUE);
	return (FALSE);
}

/* The file name, relative to the directory of the buffer, as a path. */
static char *
link_path(const char *name)
{
	char	 path[NFILEN];

	if (name[0] == '/' || name[0] == '~')
		return (adjustname(name, TRUE));
	if (getbufcwd(path, sizeof(path)) != TRUE ||
	    strlcat(path, name, sizeof(path)) >= sizeof(path))
		return (NULL);
	return (adjustname(path, TRUE));
}

/* Follow target, with line the line found for it so far, or 0. */
static int
link_follow(char *target, int line)
{
	struct stat	 st;
	char	*adjf, *anchor;

	if (link_isurl(target))
		return (link_url(target));
	if ((anchor = strchr(target, '#')) != NULL)
		*anchor++ = '\0';
	if (target[0] != '\0') {
		if ((adjf = link_path(target)) == NULL || stat(adjf, &st) == -1) {
			link_line(target, &line);
			if ((adjf = link_path(target)) == NULL ||
			    stat(adjf, &st) == -1)
				return (dobeep_msgs("No file", target));
		}
		if (link_isimage(adjf))
			return (link_url(adjf));
		if (!secure_allowed(adjf))
			return (FALSE);
		tagmark();
		if (visitfile(adjf) != TRUE)
			return (FALSE);
		if (line > 0)
			(void)setlineno(line);
		if (anchor != NULL && anchor[0] != '\0' &&
		    (line = link_heading(anchor)) > 0)
			(void)setlineno(line);
		return (TRUE);
	}
	if (anchor == NULL || anchor[0] == '\0' ||
	    (line = link_heading(anchor)) == 0)
		return (FALSE);
	tagmark();
	return (setlineno(line));
}

int
ffap(int f, int n)
{
	char	 target[NFILEN];
	int	 line = 0;

	if (!link_markdown(curwp->w_dotp, curwp->w_doto, target,
	    sizeof(target)) && !link_word(curwp->w_dotp, curwp->w_doto,
	    target, sizeof(target), &line))
		return (dobeep_msg("Nothing to follow at point"));
	return (link_follow(target, line));
}

void
link_init(void)
{
	funmap_add(ffap, "find-file-at-point", 0);
	dobindkey(fundamental_map, "find-file-at-point", "^C^O");
}
