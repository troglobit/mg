/* This file is in the public domain. */

/*
 * lock-file-mode: the first change to a buffer takes a lock on its
 * file, the link .#name next to it, pointing at user@host.pid as that
 * of GNU Emacs does, and saving the buffer or giving its changes up
 * removes it.  A file locked by someone else is not kept from being
 * changed: a message says who has it.
 */

#include <errno.h>
#include <limits.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "def.h"

#ifndef HOST_NAME_MAX
#define HOST_NAME_MAX	255
#endif

static int	 lock_on;

int
lockmode(int f, int n)
{
	struct buffer	*bp;

	lock_on = (f & FFARG) ? n > 0 : !lock_on;
	ewprintf("Lock file mode %sabled", lock_on ? "en" : "dis");
	for (bp = bheadp; bp != NULL; bp = bp->b_bufp)
		if (bp->b_flag & BFCHG)
			lock_take(bp);
	return (TRUE);
}

static int
lock_name(const char *fname, char *path, size_t size)
{
	const char	*base = strrchr(fname, '/');

	if (base == NULL)
		return (FALSE);
	base++;
	return (snprintf(path, size, "%.*s.#%s", (int)(base - fname), fname,
	    base) < (int)size);
}

/* Whether owner, what a lock points at, is a process here that died. */
static int
lock_stale(const char *owner, const char *host)
{
	const char	*at = strchr(owner, '@'), *dot = strrchr(owner, '.');
	long	 pid;

	if (at == NULL || dot == NULL || dot < at ||
	    strlen(host) != (size_t)(dot - at - 1) ||
	    strncmp(at + 1, host, dot - at - 1) != 0)
		return (FALSE);
	pid = strtol(dot + 1, NULL, 10);
	return (pid > 0 && kill(pid, 0) == -1 && errno == ESRCH);
}

/* A change to bp: lock its file, or tell who has. */
void
lock_take(struct buffer *bp)
{
	static char	 host[HOST_NAME_MAX + 1], me[NFILEN];
	struct passwd	*pw;
	char	 path[NFILEN], owner[NFILEN];
	ssize_t	 n;

	if (!lock_on || singlefile || bp->b_locked || bp->b_fname[0] == '\0' ||
	    !lock_name(bp->b_fname, path, sizeof(path)))
		return;
	if (me[0] == '\0') {
		if (gethostname(host, sizeof(host) - 1) == -1)
			(void)strlcpy(host, "localhost", sizeof(host));
		pw = getpwuid(geteuid());
		(void)snprintf(me, sizeof(me), "%s@%s.%ld",
		    pw != NULL ? pw->pw_name : "unknown", host, (long)getpid());
	}
	if (symlink(me, path) == -1) {
		if (errno != EEXIST ||
		    (n = readlink(path, owner, sizeof(owner) - 1)) == -1)
			return;		/* no lock to be had here */
		owner[n] = '\0';
		if (strcmp(owner, me) != 0 && (!lock_stale(owner, host) ||
		    unlink(path) == -1 || symlink(me, path) == -1)) {
			dobeep();
			ewprintf("%s is locked by %s", bp->b_bname, owner);
			return;
		}
	}
	bp->b_locked = TRUE;
}

/* The changes to bp are saved or given up: let go of its file. */
void
lock_release(struct buffer *bp)
{
	char	 path[NFILEN];

	if (bp->b_locked && lock_name(bp->b_fname, path, sizeof(path)))
		(void)unlink(path);
	bp->b_locked = FALSE;
}

/* mg is about to die: let go of every file. */
void
lock_exit(void)
{
	struct buffer	*bp;

	for (bp = bheadp; bp != NULL; bp = bp->b_bufp)
		lock_release(bp);
}
