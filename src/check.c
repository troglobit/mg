/* This file is in the public domain. */

/*
 * Checked saves, mg -c command: a buffer is written to a temporary
 * file next to its own, which takes the place of the file only when
 * the command, run on the temporary file, says it is good.  What a
 * failed check printed is shown in *check*, for next-error to step
 * through.
 *
 * The command is fixed by whoever started mg, so it runs in secure
 * mode too.
 */

#include <sys/stat.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "def.h"
#include "kbd.h"

#define CHECK_OUTPUT	(256 * 1024)	/* the most kept of what it prints */

const char	*check_command;		/* -c, NULL without it */

/*
 * The shell command to run: every %s of the -c command is the file,
 * passed as "$1", and it goes last when there is none.
 */
static char *
check_shell(void)
{
	const char	*p, *arg = "\"$1\"";
	char	*cmd;
	size_t	 n = 0, size = 2 * strlen(check_command) + 8;
	int	 named = FALSE;

	if ((cmd = malloc(size)) == NULL)
		return (NULL);
	for (p = check_command; *p != '\0'; p++) {
		if (p[0] == '%' && p[1] == 's') {
			n += strlcpy(cmd + n, arg, size - n);
			named = TRUE;
			p++;
		} else
			cmd[n++] = *p;
	}
	if (!named) {
		cmd[n++] = ' ';
		n += strlcpy(cmd + n, arg, size - n);
	}
	cmd[n] = '\0';
	return (cmd);
}

/*
 * Run the check in dir on tmp, and return its exit status, -1 when it
 * did not run to its end, as after C-g, which kills it.  What it
 * printed is returned through outp, to free.
 */
static int
check_run(const char *dir, const char *tmp, char **outp)
{
	struct pollfd	 pfd[2];
	FILE	*fp;
	pid_t	 pid;
	char	*argv[] = { "/bin/sh", "-c", NULL, "mg", (char *)tmp, NULL };
	char	*out, buf[4096];
	size_t	 len = 0;
	ssize_t	 n;

	*outp = NULL;
	if ((out = malloc(CHECK_OUTPUT + 1)) == NULL ||
	    (argv[2] = check_shell()) == NULL) {
		free(out);
		return (-1);
	}
	fp = runopen(dir, argv, &pid, RUN_STDERR | RUN_GROUP | RUN_TRUSTED);
	free(argv[2]);
	if (fp == NULL) {
		free(out);
		return (-1);
	}
	pfd[0].fd = fileno(fp);
	pfd[1].fd = STDIN_FILENO;
	pfd[0].events = pfd[1].events = POLLIN;
	for (;;) {
		if (ttpoll(pfd, 2, -1) == -1)
			break;
		if (pfd[1].revents != 0 && ttgetc() == CCHR('G'))
			(void)kill(-pid, SIGKILL);
		if (pfd[0].revents == 0)
			continue;
		if ((n = read(pfd[0].fd, buf, sizeof(buf))) <= 0)
			break;
		if ((size_t)n > CHECK_OUTPUT - len)
			n = CHECK_OUTPUT - len;
		memcpy(out + len, buf, n);
		len += n;
	}
	out[len] = '\0';
	*outp = out;
	return (runclose(fp, pid));
}

/*
 * Show out, what the check of fn in dir printed, in *check*, with the
 * name of fn for that of tmp.
 */
static void
check_show(const char *dir, const char *tmp, const char *fn, char *out,
    int status)
{
	struct buffer	*bp;
	struct maps_s	*mode;
	char	*at, *line, *next;

	if ((mode = name_mode("compile")) == NULL)
		mode = popmode("view");
	if ((bp = popbuffer("*check*", mode)) == NULL)
		return;
#ifdef ENABLE_COMPILE_GREP
	next_error_buf(bp);
#endif
	(void)strlcpy(bp->b_cwd, dir, sizeof(bp->b_cwd));
	(void)strlcat(bp->b_cwd, "/", sizeof(bp->b_cwd));
	/* the lines before the output, as compile has them */
	addlinef(bp, "cd %s", bp->b_cwd);
	addline(bp, (char *)check_command);
	addline(bp, "");
	for (line = out; line != NULL && *line != '\0'; line = next) {
		if ((next = strchr(line, '\n')) != NULL)
			*next++ = '\0';
		if ((at = strstr(line, tmp)) != NULL)
			addlinef(bp, "%.*s%s%s", (int)(at - line), line, fn,
			    at + strlen(tmp));
		else
			addline(bp, line);
	}
	addline(bp, "");
	if (status == -1)
		addline(bp, "Check did not run to its end");
	else
		addlinef(bp, "Check failed with code %d", status);
	(void)popshow(bp);
}

/*
 * Check the text of bp, about to be written to fn.  Returns FALSE when
 * the check failed, TRUE when it passed and the text is in fn, and
 * CHECK_WRITE when it passed and fn is still to be written, in place:
 * a file with more names, or of an owner that cannot be given to a new
 * file, is not replaced.
 */
int
check_write(struct buffer *bp, const char *fn, int eobnl)
{
	struct stat	 st;
	FILE	*fp;
	mode_t	 mask;
	char	 real[PATH_MAX], tmp[PATH_MAX], dir[NFILEN], base[NFILEN];
	char	*out;
	int	 fd, s, status, replace = TRUE;

	if (!secure_allowed(fn))
		return (FALSE);
	/* a link is followed, as a plain write of it would */
	if (realpath(fn, real) != NULL)
		fn = real;
	(void)xdirname(dir, fn, sizeof(dir));
	(void)xbasename(base, fn, sizeof(base));
	/* the name last: a check may go by the suffix */
	if (snprintf(tmp, sizeof(tmp), "%s/.mg-XXXXXX-%s", dir, base) >=
	    (int)sizeof(tmp) || (fd = mkstemps(tmp, strlen(base) + 1)) == -1) {
		dobeep();
		ewprintf("Cannot make a file for the check: %s",
		    strerror(errno));
		return (FALSE);
	}
	if (stat(fn, &st) == 0) {
		if (fchown(fd, st.st_uid, st.st_gid) == -1 || st.st_nlink > 1)
			replace = FALSE;
		(void)fchmod(fd, st.st_mode & 07777);
	} else {
		(void)umask(mask = umask(0));
		(void)fchmod(fd, DEFFILEMODE & ~mask);
	}
	s = FIOERR;
	if ((fp = fdopen(fd, "w")) != NULL) {
		s = ffputbuf(fp, bp, eobnl);
		if (fflush(fp) != 0 || fsync(fd) == -1)
			s = FIOERR;
		if (fclose(fp) != 0)
			s = FIOERR;
	} else
		(void)close(fd);
	if (s != FIOSUC) {
		(void)unlink(tmp);
		return (dobeep_msg("Cannot write the file for the check"));
	}

	ewprintf("Checking %s...", base);
	update(CMODE);
	status = check_run(dir, tmp, &out);
	if (status != 0) {
		check_show(dir, tmp, fn, out, status);
		dobeep();
		ewprintf("Check failed, file not written");
	} else if (replace && rename(tmp, fn) == 0) {
		free(out);
		ewprintf("Wrote %s", fn);
		return (TRUE);
	}
	free(out);
	(void)unlink(tmp);
	return (status == 0 ? CHECK_WRITE : FALSE);
}
