/*	$OpenBSD: spawn.c,v 1.11 2006/08/01 22:16:03 jason Exp $	*/

/* This file is in the public domain. */

/*
 * Spawn: suspend Mg, or run a program and read its output.
 * Assumes POSIX job control.
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "ttydef.h"
#include "def.h"

/*
 * This causes mg to send itself a stop signal.  It assumes the parent
 * shell supports POSIX job control.  If the terminal supports an alternate
 * screen, we will switch to it.
 */
int
spawncli(int f, int n)
{
	sigset_t	oset;

	if (secure)
		return (secure_denied());
	/* Very similar to what vttidy() does. */
	ttcolor(CTEXT);
	ttnowindow();
	ttmove(nrow - 1, 0);
	if (epresf != FALSE) {
		tteeol();
		epresf = FALSE;
	}
	if (ttcooked() == FALSE)
		return (FALSE);

	/* Exit application mode and tidy. */
	tttidy();
	ttflush();
	(void)sigprocmask(SIG_SETMASK, NULL, &oset);
	(void)kill(0, SIGTSTP);
	(void)sigprocmask(SIG_SETMASK, &oset, NULL);
	ttreinit();

	/* Force repaint. */
	sgarbf = TRUE;
	return (ttraw());
}

/*
 * Run argv in dir, or here when NULL, without a shell, and return its
 * standard output to read, with its errors too when flags has
 * RUN_STDERR.  It reads infd, or /dev/null when that is -1, which
 * also takes the errors not read, since they would mess up the
 * screen.  Close with runclose().
 */
FILE *
runopenin(const char *dir, char *const argv[], pid_t *pid, int flags,
    int infd)
{
	FILE *fp;
	int p[2], fd;

	if (secure && !(flags & RUN_TRUSTED)) {
		(void)secure_denied();
		return (NULL);
	}
	if (pipe(p) == -1)
		return (NULL);
	switch ((*pid = fork())) {
	case -1:
		close(p[0]);
		close(p[1]);
		return (NULL);
	case 0:
		close(p[0]);
		if (dup2(p[1], STDOUT_FILENO) == -1)
			_exit(1);
		close(p[1]);
		fd = open("/dev/null", O_RDWR);
		if (infd == -1)
			infd = fd;
		if (infd != -1)
			(void)dup2(infd, STDIN_FILENO);
		if (flags & RUN_STDERR)
			(void)dup2(STDOUT_FILENO, STDERR_FILENO);
		else if (fd != -1)
			(void)dup2(fd, STDERR_FILENO);
		if (fd > STDERR_FILENO)
			close(fd);
		if (infd > STDERR_FILENO)
			close(infd);
		if (dir != NULL && chdir(dir) == -1)
			_exit(1);
		if (flags & RUN_GROUP)
			(void)setpgid(0, 0);
		execvp(argv[0], argv);
		_exit(127);
	}
	close(p[1]);
	/* also here, for a kill of the group right away to find it */
	if (flags & RUN_GROUP)
		(void)setpgid(*pid, *pid);
	if ((fp = fdopen(p[0], "r")) == NULL) {
		close(p[0]);
		(void)waitpid(*pid, NULL, 0);
	}
	return (fp);
}

FILE *
runopen(const char *dir, char *const argv[], pid_t *pid, int flags)
{
	return (runopenin(dir, argv, pid, flags, -1));
}

/*
 * Close a stream from runopen() and reap the program, returning its
 * exit status, or -1 when it did not exit normally.
 */
int
runclose(FILE *fp, pid_t pid)
{
	int status;

	fclose(fp);
	while (waitpid(pid, &status, 0) == -1)
		if (errno != EINTR)
			return (-1);
	return (WIFEXITED(status) ? WEXITSTATUS(status) : -1);
}

/*
 * Run argv in dir, see runopen(), and add the lines it prints, errors
 * included, to bp, or drop them when bp is NULL.  Returns its exit
 * status, or -1 when it did not run or exit.
 */
int
runbuf(const char *dir, char *const argv[], struct buffer *bp)
{
	FILE	*fp;
	pid_t	 pid;
	char	*line = NULL;
	size_t	 cap = 0;
	ssize_t	 len;

	if ((fp = runopen(dir, argv, &pid, RUN_STDERR)) == NULL)
		return (-1);
	while ((len = getline(&line, &cap, fp)) != -1) {
		if (bp == NULL)
			continue;
		if (len > 0 && line[len - 1] == '\n')
			line[len - 1] = '\0';
		addline(bp, line);
	}
	free(line);
	return (runclose(fp, pid));
}
