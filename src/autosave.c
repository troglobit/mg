/* This file is in the public domain. */

/*
 * Auto-save: a buffer with unsaved changes is written to #name# next
 * to its file every ASAVE_SECS seconds, and when mg is about to die
 * with a signal or a lost terminal.  Saving the buffer, or giving its
 * changes up, removes the file again; when one is left behind,
 * recover-this-file reads it back.
 */

#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "def.h"

#define ASAVE_SECS	30

/* b_asave */
#define BASDIRTY	1	/* changed since it was auto-saved */
#define BASFILE		2	/* has an auto-save file */

static int	 asave_on = TRUE;
static time_t	 asave_due;		/* 0 when there is nothing to do */
static volatile sig_atomic_t	 asave_signal;

int
autosavemode(int f, int n)
{
	asave_on = (f & FFARG) ? n > 0 : !asave_on;
	ewprintf("Auto-save mode %sabled", asave_on ? "en" : "dis");
	return (TRUE);
}

/* The name of the auto-save file for fname: #name# in its directory. */
static int
asave_name(const char *fname, char *path, size_t size)
{
	const char	*base = strrchr(fname, '/');

	if (base == NULL)
		return (FALSE);
	base++;
	return (snprintf(path, size, "%.*s#%s#", (int)(base - fname), fname,
	    base) < (int)size);
}

/* The changes to a buffer are saved or given up: remove its file. */
void
autosave_forget(struct buffer *bp)
{
	char	 path[NFILEN];

	lock_release(bp);
	if ((bp->b_asave & BASFILE) &&
	    asave_name(bp->b_fname, path, sizeof(path)))
		(void)unlink(path);
	bp->b_asave = 0;
}

/* A buffer changed: it is auto-saved ASAVE_SECS from the first time. */
void
autosave_changed(struct buffer *bp)
{
	bp->b_asave |= BASDIRTY;
	if (asave_due == 0 && bp->b_fname[0] != '\0')
		asave_due = time(NULL) + ASAVE_SECS;
}

/*
 * Write bp to its auto-save file, readable by the user alone.  It is
 * not tried again until the buffer changes, also when it fails, as
 * in a directory that cannot be written.
 */
static void
asave_write(struct buffer *bp)
{
	FILE	*fp;
	char	 path[NFILEN];
	int	 fd;

	bp->b_asave &= ~BASDIRTY;
	if (!asave_name(bp->b_fname, path, sizeof(path)) ||
	    (fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW,
	    0600)) == -1)
		return;
	if ((fp = fdopen(fd, "w")) == NULL) {
		(void)close(fd);
		return;
	}
	bp->b_asave |= BASFILE;
	(void)ffputbuf(fp, bp, FALSE);
	(void)fclose(fp);
}

/*
 * Auto-save every buffer that needs it, and remove the file of one
 * that is no longer modified, as after an undo.  Not in single-file
 * mode, where only the files named may be written.
 */
void
autosave_all(void)
{
	struct buffer	*bp;

	asave_due = 0;
	if (!asave_on || singlefile)
		return;
	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		if (!(bp->b_flag & BFCHG))
			autosave_forget(bp);
		else if ((bp->b_asave & BASDIRTY) && bp->b_fname[0] != '\0')
			asave_write(bp);
	}
}

/* Milliseconds until the next auto-save, 0 when none is due. */
int
autosave_wait(void)
{
	time_t	 now;

	if (asave_due == 0)
		return (0);
	now = time(NULL);
	return (asave_due > now ? (asave_due - now) * 1000 : 1);
}

/* Auto-save when it is time to, and die when a signal said so. */
void
autosave_check(void)
{
	if (asave_signal) {
		autosave_all();
		lock_exit();
		compile_killall();
		if (asave_signal != SIGHUP)
			vttidy();
		exit(1);
	}
	if (asave_due != 0 && time(NULL) >= asave_due)
		autosave_all();
}

/* On the way out: the changes left were given up. */
void
autosave_exit(void)
{
	struct buffer	*bp;

	for (bp = bheadp; bp != NULL; bp = bp->b_bufp)
		autosave_forget(bp);
}

/*
 * The auto-save file of fname, when it has one that is newer than the
 * file itself.
 */
static int
asave_found(const char *fname, char *path, size_t size)
{
	struct stat	 as, st;

	if (!asave_name(fname, path, size) || stat(path, &as) == -1 ||
	    !S_ISREG(as.st_mode))
		return (FALSE);
	return (stat(fname, &st) == -1 || as.st_mtime >= st.st_mtime);
}

/* Tell about the auto-save file of the file just read, if any. */
void
autosave_notice(const char *fname)
{
	char	 path[NFILEN];

	if (asave_found(fname, path, sizeof(path)))
		ewprintf("%s has auto-save data; consider "
		    "M-x recover-this-file", fname);
}

/*
 * Replace the text of the buffer with its auto-save file.  The buffer
 * is modified after it; saving it removes the auto-save file.
 */
int
recoverfile(int f, int n)
{
	struct mgwin	*wp;
	struct undo_rec	*rec;
	char	 path[NFILEN], prompt[NFILEN + 32];
	int	 s, undo;

	if (curbp->b_flag & BFREADONLY)
		return (dobeep_msg("Buffer is read-only"));
	if (curbp->b_fname[0] == '\0' ||
	    !asave_found(curbp->b_fname, path, sizeof(path)))
		return (dobeep_msg("No auto-save data for this buffer"));
	(void)snprintf(prompt, sizeof(prompt), "Recover auto-save file %s",
	    path);
	if ((s = eyorn(prompt)) != TRUE)
		return (s);

	/* a new text: the undo records and the windows start over */
	curbp->b_flag &= ~BFCHG;
	while ((rec = TAILQ_FIRST(&curbp->b_undo)) != NULL) {
		TAILQ_REMOVE(&curbp->b_undo, rec, next);
		free_undo_record(rec);
	}
	if ((s = bclear(curbp)) != TRUE)
		return (s);
	undo = undo_enable(FFRAND, 0);
	s = insertfile(path, NULL, FALSE);
	(void)undo_enable(FFRAND, undo);
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp) {
		if (wp->w_bufp != curbp)
			continue;
		wp->w_dotp = wp->w_linep = bfirstlp(curbp);
		wp->w_doto = 0;
		wp->w_dotline = 1;
		wp->w_markp = NULL;
		wp->w_marko = 0;
		wp->w_markact = FALSE;
		wp->w_rect = FALSE;
		wp->w_rflag |= WFFULL | WFMODE;
	}
	curbp->b_flag |= BFCHG;
	curbp->b_asave = BASFILE;
	lock_take(curbp);
	return (s);
}

static void
asave_handler(int sig)
{
	asave_signal = sig;
}

void
autosave_init(void)
{
	struct sigaction	 sa = { .sa_handler = asave_handler };

	(void)sigaction(SIGHUP, &sa, NULL);
	(void)sigaction(SIGTERM, &sa, NULL);
}
