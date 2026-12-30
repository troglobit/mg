/*	$OpenBSD: kbd.c,v 1.36 2022/12/26 19:16:02 jmc Exp $	*/

/* This file is in the public domain. */

/*
 *	Terminal independent keyboard handling.
 */

#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <time.h>

#include "def.h"
#include "kbd.h"
#include "key.h"
#include "macro.h"

#ifdef  MGLOG
#include "log.h"
#endif

#define METABIT 0x80

#define PROMPTL 80
char	 prompt[PROMPTL] = "", *promptp = prompt;

static int mgwrap(PF, int, int);

static int		 use_metakey = FALSE;
static int		 pushed;		/* keys pushed back */
static int		 pushedc[8];	/* the next to read last */

struct map_element	*ele;
struct key 		 key;
int			 rptcount;

/*
 * Toggle the value of use_metakey
 */
int
do_meta(int f, int n)
{
	if (f & FFARG)
		use_metakey = n > 0;
	else
		use_metakey = !use_metakey;
	ewprintf("Meta keys %sabled", use_metakey ? "en" : "dis");
	return (TRUE);
}

static int	 bs_map = 0;

/*
 * Toggle backspace mapping
 */
int
bsmap(int f, int n)
{
	if (f & FFARG)
		bs_map = n > 0;
	else
		bs_map = !bs_map;
	ewprintf("Backspace mapping %sabled", bs_map ? "en" : "dis");
	return (TRUE);
}

void
ungetkey(int c)
{
	if (use_metakey && pushed && c == CCHR('['))
		pushedc[pushed - 1] |= METABIT;
	else if (pushed < (int)NELEMS(pushedc))
		pushedc[pushed++] = c;
}

/*
 * After an ESC that ends a loop reading its own keys, like isearch.
 * If more keys follow straight away, the ESC starts a sequence, such
 * as an arrow key, so it is pushed back for the editor to read along
 * with the rest.
 */
void
ungetesc(void)
{
	if (pushed || ttwait(300) == FALSE)
		ungetkey(CCHR('['));
}

/*
 * After an ESC in such a loop: whether it began one of the marks the
 * terminal puts around what is pasted, see paste.c, PASTE_START before
 * it or PASTE_END after.  The mark is read and dropped; other keys are
 * pushed back.
 */
int
ungetpaste(void)
{
	static const char	start[] = "[200~", end[] = "[201~";
	int	 c[sizeof(start) - 1], i, n = 0;

	if (pushed)
		return (FALSE);
	while (n < (int)NELEMS(c) && ttwait(0) == FALSE) {
		c[n] = ttgetc();
		if (c[n] != start[n] && c[n] != end[n]) {
			n++;
			break;
		}
		if (++n == (int)NELEMS(c))
			return (c[3] == '0' ? PASTE_START : PASTE_END);
	}
	for (i = n; i-- > 0; )
		ungetkey(c[i]);
	return (FALSE);
}

/*
 * Milliseconds until the next look at the files on disk, see
 * auto-revert-mode, or at the display-time-mode clock, 0 for never.
 */
static int
idlewait(void)
{
	int	 ms, clock, asave;

	ms = autorevert_wait();
	clock = timesh ? (60 - time(NULL) % 60) * 1000 : 0;
	if (clock != 0 && (ms == 0 || clock < ms))
		ms = clock;
	asave = autosave_wait();
	if (asave != 0 && (ms == 0 || asave < ms))
		ms = asave;
	return (ms);
}

/*
 * Wait for a key.  Meanwhile add the output of running commands to
 * their buffers, see compile_output(), reload files changed on disk,
 * see auto-revert-mode, and keep the display-time-mode clock current.
 */
static void
idle(void)
{
	struct pollfd	 pfd[1 + COMPILE_JOBS];
	struct timespec	 start, now;
	int	 ms, left, nfd, n, changed;

	autosave_check();
	ms = idlewait();
	(void)clock_gettime(CLOCK_MONOTONIC, &start);
	for (;;) {
		pfd[0].fd = 0;
		pfd[0].events = POLLIN;
		pfd[0].revents = 0;
		nfd = 1 + compile_fds(&pfd[1]);
		if (ms == 0 && nfd == 1)
			return;
		/* output coming in does not put the look at files off */
		left = -1;
		if (ms != 0) {
			(void)clock_gettime(CLOCK_MONOTONIC, &now);
			left = ms - (now.tv_sec - start.tv_sec) * 1000 -
			    (now.tv_nsec - start.tv_nsec) / 1000000;
			if (left < 0)
				left = 0;
		}
		n = ttpoll(pfd, nfd, left);
		if (n == -1 || pfd[0].revents != 0)
			return;
		changed = n > 0 && compile_output();
		if (left == 0 || n == 0) {
			autosave_check();
			if (autorevert_check())
				changed = TRUE;
			ms = idlewait();
			(void)clock_gettime(CLOCK_MONOTONIC, &start);
		}
		if (timeupdate() || changed)
			update(CMODE);
	}
}

int
getkey(int flag)
{
	int	 c;

	if (flag && !pushed) {
		if (prompt[0] != '\0' && ttwait(2000)) {
			/* avoid problems with % */
			ewprintf("%s", prompt);
			/* put the cursor back */
			update(CMODE);
			epresf = KCLEAR;
		}
		if (promptp > prompt)
			*(promptp - 1) = ' ';
		else
			idle();
	}
	if (pushed)
		c = pushedc[--pushed];
	else
		c = ttgetc();

	if (bs_map) {
		if (c == CCHR('H'))
			c = CCHR('?');
		else if (c == CCHR('?'))
			c = CCHR('H');
	}
	if (use_metakey && (c & METABIT)) {
		ungetkey(c & ~METABIT);
		c = CCHR('[');
	}
	if (flag && promptp < &prompt[PROMPTL - 5]) {
		promptp = getkeyname(promptp,
		    sizeof(prompt) - (promptp - prompt) - 1, c);
		*promptp++ = '-';
		*promptp = '\0';
	}
	return (c);
}

/*
 * doscan scans a keymap for a keyboard character and returns a pointer
 * to the function associated with that character.  Sets ele to the
 * keymap element the keyboard was found in as a side effect.
 */
PF
doscan(KEYMAP *map, int c, KEYMAP **newmap)
{
	struct map_element	*elec;
	struct map_element	*last;
	PF			 ret;

	/*
	 * some key mappings return NULL when mg is not built with
	 * the full functionality, e.g. w/o ctags or cscope support
	 */
	if (!map)
		return rescan;

	elec = &map->map_element[0];
	last = &map->map_element[map->map_num];

	while (elec < last && c > elec->k_num)
		elec++;

	/* used by prefix and binding code */
	ele = elec;
	if (elec >= last || c < elec->k_base)
		ret = map->map_default;
	else
		ret = elec->k_funcp[c - elec->k_base];
	if (ret == NULL && newmap != NULL)
		*newmap = elec->k_prefmap;

	return (ret);
}

int
doin(void)
{
	KEYMAP	*curmap;
	PF	 funct;

	*(promptp = prompt) = '\0';
	curmap = curbp->b_modes[curbp->b_nmodes]->p_map;
	key.k_count = 0;
	while ((funct = doscan(curmap, (key.k_chars[key.k_count++] =
	    getkey(TRUE)), &curmap)) == NULL)
		/* nothing */;

	return (dokey(funct, curmap));
}

/*
 * Run funct, the command of the keys last read into key, found in
 * map, as the command loop does.
 */
int
dokey(PF funct, KEYMAP *map)
{
#ifdef  MGLOG
	if (!mglog(funct, map))
		ewprintf("Problem with logging");
#endif
	if (macrodef && macrocount < MAXMACRO)
		macro[macrocount++].m_funct = funct;

	return (mgwrap(funct, 0, 1));
}

int
rescan(int f, int n)
{
	int	 c;
	KEYMAP	*curmap;
	int	 i;
	PF	 fp = NULL;
	int	 md = curbp->b_nmodes;

	for (;;) {
		if (ISUPPER(key.k_chars[key.k_count - 1])) {
			c = TOLOWER(key.k_chars[key.k_count - 1]);
			curmap = curbp->b_modes[md]->p_map;
			for (i = 0; i < key.k_count - 1; i++) {
				if ((fp = doscan(curmap, (key.k_chars[i]),
				    &curmap)) != NULL)
					break;
			}
			if (fp == NULL) {
				if ((fp = doscan(curmap, c, NULL)) == NULL)
					while ((fp = doscan(curmap,
					    key.k_chars[key.k_count++] =
					    getkey(TRUE), &curmap)) == NULL)
						/* nothing */;
				if (fp != rescan) {
					if (macrodef && macrocount <= MAXMACRO)
						macro[macrocount - 1].m_funct
						    = fp;
					return (mgwrap(fp, f, n));
				}
			}
		}
		/* try previous mode */
		if (--md < 0)
			return (ABORT);
		curmap = curbp->b_modes[md]->p_map;
		for (i = 0; i < key.k_count; i++) {
			if ((fp = doscan(curmap, (key.k_chars[i]), &curmap)) != NULL)
				break;
		}
		if (fp == NULL) {
			while ((fp = doscan(curmap, key.k_chars[i++] =
			    getkey(TRUE), &curmap)) == NULL)
				/* nothing */;
			key.k_count = i;
		}
		if (fp != rescan && i >= key.k_count - 1) {
			if (macrodef && macrocount <= MAXMACRO)
				macro[macrocount - 1].m_funct = fp;
			return (mgwrap(fp, f, n));
		}
	}
}

/*
 * The function the n keys in keys run in the current buffer, the way
 * the command loop finds it: the top mode can bind a prefix of them,
 * the modes below only the whole sequence, and an unbound upper case
 * key falls back to its lower case one.  NULL when the keys are a
 * prefix, rescan when they are unbound.  *mode is set to the mode
 * that binds them.
 */
PF
keyfunc(const KCHAR *keys, int n, int *mode)
{
	KEYMAP	*map, *pre;
	PF	 fp = NULL;
	int	 i;

	for (*mode = curbp->b_nmodes; *mode >= 0; --*mode) {
		map = pre = curbp->b_modes[*mode]->p_map;
		for (i = 0; i < n; i++) {
			pre = map;
			if ((fp = doscan(map, keys[i], &map)) != NULL)
				break;
		}
		if (fp == rescan && i == n - 1 && ISUPPER(keys[i]))
			fp = doscan(pre, TOLOWER(keys[i]), &map);
		if (fp == NULL)
			return (NULL);
		if (fp != rescan && (i == n - 1 || *mode == curbp->b_nmodes))
			return (fp);
	}
	return (rescan);
}

int
universal_argument(int f, int n)
{
	KEYMAP	*curmap;
	PF	 funct;
	int	 c, nn = 4;

	if (f & FFUNIV)
		nn *= n;
	for (;;) {
		key.k_chars[0] = c = getkey(TRUE);
		key.k_count = 1;
		if (c == '-')
			return (negative_argument(f, nn));
		if (c >= '0' && c <= '9')
			return (digit_argument(f, nn));
		curmap = curbp->b_modes[curbp->b_nmodes]->p_map;
		while ((funct = doscan(curmap, c, &curmap)) == NULL) {
			key.k_chars[key.k_count++] = c = getkey(TRUE);
		}
		if (funct != universal_argument) {
			if (macrodef && macrocount < MAXMACRO - 1) {
				if (f & FFARG)
					macrocount--;
				macro[macrocount++].m_count = nn;
				macro[macrocount++].m_funct = funct;
			}
			return (mgwrap(funct, FFUNIV, nn));
		}
		nn <<= 2;
	}
}

int
digit_argument(int f, int n)
{
	KEYMAP	*curmap;
	PF	 funct;
	int	 nn, c;

	nn = key.k_chars[key.k_count - 1] - '0';
	for (;;) {
		c = getkey(TRUE);
		if (c < '0' || c > '9')
			break;
		nn *= 10;
		nn += c - '0';
	}
	key.k_chars[0] = c;
	key.k_count = 1;
	curmap = curbp->b_modes[curbp->b_nmodes]->p_map;
	while ((funct = doscan(curmap, c, &curmap)) == NULL) {
		key.k_chars[key.k_count++] = c = getkey(TRUE);
	}
	if (macrodef && macrocount < MAXMACRO - 1) {
		if (f & FFARG)
			macrocount--;
		else
			macro[macrocount - 1].m_funct = universal_argument;
		macro[macrocount++].m_count = nn;
		macro[macrocount++].m_funct = funct;
	}
	return (mgwrap(funct, FFOTHARG, nn));
}

int
negative_argument(int f, int n)
{
	KEYMAP	*curmap;
	PF	 funct;
	int	 c;
	int	 nn = 0;

	for (;;) {
		c = getkey(TRUE);
		if (c < '0' || c > '9')
			break;
		nn *= 10;
		nn += c - '0';
	}
	if (nn)
		nn = -nn;
	else
		nn = -n;
	key.k_chars[0] = c;
	key.k_count = 1;
	curmap = curbp->b_modes[curbp->b_nmodes]->p_map;
	while ((funct = doscan(curmap, c, &curmap)) == NULL) {
		key.k_chars[key.k_count++] = c = getkey(TRUE);
	}
	if (macrodef && macrocount < MAXMACRO - 1) {
		if (f & FFARG)
			macrocount--;
		else
			macro[macrocount - 1].m_funct = universal_argument;
		macro[macrocount++].m_count = nn;
		macro[macrocount++].m_funct = funct;
	}
	return (mgwrap(funct, FFNEGARG, nn));
}

/*
 * Insert a character.	While defining a macro, create a "LINE" containing
 * all inserted characters.
 */
int
selfinsert(int f, int n)
{
	struct line	*lp;
	int	 c;
	int	 count;

	if (n < 0)
		return (FALSE);
	if (n == 0)
		return (TRUE);
	c = key.k_chars[key.k_count - 1];

	if (macrodef && macrocount < MAXMACRO) {
		if (f & FFARG)
			macrocount -= 2;

		/* last command was insert -- tack on the end */
		if (lastflag & CFINS) {
			macrocount--;
			/* Ensure the line can handle the new characters */
			if (maclcur->l_size < maclcur->l_used + n) {
				if (lrealloc(maclcur, maclcur->l_used + n) ==
				    FALSE)
					return (FALSE);
			}
			maclcur->l_used += n;
			/* Copy in the new data */
			for (count = maclcur->l_used - n;
			    count < maclcur->l_used; count++)
				maclcur->l_text[count] = c;
		} else {
			macro[macrocount - 1].m_funct = insert;
			if ((lp = lalloc(n)) == NULL)
				return (FALSE);
			lp->l_bp = maclcur;
			lp->l_fp = maclcur->l_fp;
			maclcur->l_fp = lp;
			maclcur = lp;
			for (count = 0; count < n; count++)
				lp->l_text[count] = c;
		}
		thisflag |= CFINS;
	}
	if (c == *curbp->b_nlchr) {
		do {
			count = lnewline();
		} while (--n && count == TRUE);
		return (count);
	}

	/* overwrite mode */
	if (curbp->b_flag & BFOVERWRITE) {
		lchange(WFEDIT);
		while (curwp->w_doto < llength(curwp->w_dotp) && n--)
			lputc(curwp->w_dotp, curwp->w_doto++, c);
		if (n <= 0)
			return (TRUE);
	}
	return (linsert(n, c));
}

/*
 * selfinsert() can't be called directly from a startup file or by
 * 'eval-current-buffer' since it is by design, meant to be called interactively
 * as characters are typed in a buffer. ask_selfinsert() allows selfinsert() to
 * be used by excline(). Having ask_selfinsert() helps with regression testing.
 * No manual page entry since use case is a bit obscure. See 'insert' command.
 */
int
ask_selfinsert(int f, int n)
{
	char	*c, cbuf[2];

	if ((c = eread("Insert a character: ", cbuf, sizeof(cbuf),
	    EFNEW)) == NULL || (c[0] == '\0'))
		return (ABORT);

	key.k_chars[0] = *c;
	key.k_chars[1] = '\0';
	key.k_count = 1;

	return (selfinsert(FFRAND, 1));
}

/*
 * This could be implemented as a keymap with everything defined as self-insert.
 */
int
quote(int f, int n)
{
	int	 c;

	key.k_count = 1;
	if ((key.k_chars[0] = getkey(TRUE)) >= '0' && key.k_chars[0] <= '7') {
		key.k_chars[0] -= '0';
		if ((c = getkey(TRUE)) >= '0' && c <= '7') {
			key.k_chars[0] <<= 3;
			key.k_chars[0] += c - '0';
			if ((c = getkey(TRUE)) >= '0' && c <= '7') {
				key.k_chars[0] <<= 3;
				key.k_chars[0] += c - '0';
			} else
				ungetkey(c);
		} else
			ungetkey(c);
	}
	return (selfinsert(f, n));
}

/*
 * Wrapper function to count invocation repeats.
 * We ignore any function whose sole purpose is to get us
 * to the intended function.
 */
static int
mgwrap(PF funct, int f, int n)
{
	static	 PF ofp;

	funct = visualremap(funct);
	if (funct != rescan &&
	    funct != negative_argument &&
	    funct != digit_argument &&
	    funct != universal_argument) {
		if (funct == ofp)
			rptcount++;
		else
			rptcount = 0;
		ofp = funct;
	}

	return (delsel(funct, f, n));
}
