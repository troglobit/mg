/* This file is in the public domain. */

/*
 * Bracketed paste: the terminal is asked to send what is pasted into
 * it between ESC [ 200 ~ and ESC [ 201 ~, which tells it from what is
 * typed.  The first is bound to bracketed-paste, which reads up to the
 * second and inserts the text as it is, with no indentation or other
 * work of the keys in it, as one change.
 */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"
#include "macro.h"
#include "ttydef.h"

#define PASTE_END_MARK	"\033[201~"
#define PASTE_ENDLEN	6

/* Have the terminal bracket what is pasted, or stop it. */
void
paste_tty(int on)
{
	if (batch)
		return;
	putpad(on ? "\033[?2004h" : "\033[?2004l", 1);
	ttflush();
}

/*
 * Read what is pasted, after its start: the text, to free, with its
 * length through lenp, or NULL when out of memory, with the paste read
 * all the same.  The keys are not looked at as keys.
 */
char *
paste_read(size_t *lenp)
{
	char	*buf = NULL, *newp;
	size_t	 len = 0, size = 0;
	int	 nomem = FALSE;

	for (;;) {
		if (len == size) {
			newp = nomem ? NULL : realloc(buf, size ? 2 * size : 1024);
			if (newp != NULL) {
				buf = newp;
				size = size ? 2 * size : 1024;
			} else if (buf == NULL)
				panic("Out of memory");
			else {
				/* go on for the end, in what there is */
				nomem = TRUE;
				memmove(buf, buf + len - PASTE_ENDLEN,
				    PASTE_ENDLEN);
				len = PASTE_ENDLEN;
			}
		}
		buf[len++] = ttgetc();
		if (buf[len - 1] == '~' && len >= PASTE_ENDLEN &&
		    memcmp(buf + len - PASTE_ENDLEN, PASTE_END_MARK,
		    PASTE_ENDLEN) == 0)
			break;
	}
	if (nomem) {
		free(buf);
		(void)dobeep_msg("Out of memory for the paste");
		return (NULL);
	}
	*lenp = len - PASTE_ENDLEN;
	return (buf);
}

/*
 * After an ESC at a prompt for one key: TRUE when a paste began, which
 * is read and dropped, its text being no answer.
 */
int
paste_drop(void)
{
	size_t	 len;

	if (ungetpaste() != PASTE_START)
		return (FALSE);
	free(paste_read(&len));
	return (TRUE);
}

/* The length of the line at s, of n bytes, and through skip its end. */
size_t
paste_line(const char *s, size_t n, size_t *skip)
{
	size_t	 i;

	for (i = 0; i < n && s[i] != '\r' && s[i] != '\n'; i++)
		;
	*skip = (i < n) + (i + 1 < n && s[i] == '\r' && s[i + 1] == '\n');
	return (i);
}

int
bracketed_paste(int f, int n)
{
	char	*buf;
	size_t	 i, len, line, skip;
	int	 s = TRUE;

	/* the text is not part of a macro */
	if (inmacro)
		return (TRUE);
	if ((buf = paste_read(&len)) == NULL)
		return (FALSE);
	isetmark();
	undo_boundary_enable(FFRAND, 0);
	for (i = 0; i < len && s == TRUE; i += line + skip) {
		line = paste_line(buf + i, len - i, &skip);
		if ((s = insbytes(buf + i, line)) == TRUE && skip != 0)
			s = enewline(FFRAND, 1);
	}
	undo_boundary_enable(FFRAND, 1);
	curwp->w_rflag |= WFFULL;
	free(buf);
	return (s);
}

/* The end of a paste read as keys, see isearch: nothing to do. */
static int
paste_end(int f, int n)
{
	return (TRUE);
}

void
paste_init(void)
{
	funmap_add(bracketed_paste, "bracketed-paste", 0);
	funmap_add(paste_end, "bracketed-paste-end", 0);
	dobindkey(fundamental_map, "bracketed-paste", "\\e[200~");
	dobindkey(fundamental_map, "bracketed-paste-end", "\\e[201~");
	delsel_add(bracketed_paste, FALSE);
}
