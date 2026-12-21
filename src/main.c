/*	$OpenBSD: main.c,v 1.94 2023/03/30 19:01:25 op Exp $	*/

/* This file is in the public domain. */

/*
 *	Mainline.
 */

#include <err.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"
#include "macro.h"

#ifdef  MGLOG
#include "log.h"
#endif

int		 thisflag;			/* flags, this command	*/
int		 lastflag;			/* flags, last command	*/
int		 curgoal;			/* goal column		*/
int		 startrow;			/* row to start		*/
int		 startcol;			/* col to start		*/
int		 doaudiblebell;			/* audible bell toggle	*/
int		 dovisiblebell;			/* visible bell toggle	*/
int		 dblspace;			/* sentence end #spaces	*/
int		 allbro;			/* all buffs read-only	*/
int		 batch;				/* for regress tests	*/
int		 secure;			/* -S: no exec, no rc	*/
int		 singlefile;			/* -s: argv files only	*/
int		 inrc;				/* reading the startup file */
struct buffer	*curbp;				/* current buffer	*/
struct buffer	*bheadp;			/* BUFFER list head	*/
struct mgwin	*curwp;				/* current window	*/
struct mgwin	*wheadp;			/* MGWIN listhead	*/
struct vhead	 varhead;			/* Variable list head	*/
char		 pat[NPAT];			/* pattern		*/

static void	 edinit(struct buffer *);
static void	 pty_init(void);
static void	 tty_use(const char *);
extern void	 closetags(void);

static __dead void
usage(int code)
{
	FILE	*fp = code ? stderr : stdout;

	fprintf(fp, "Usage: %s [-hnqRsSv] [-b file] [-c command] [-f mode]\n"
	    "          [-t tty] [-u file] [+line[:col]] [file ...]\n", PACKAGE_TARNAME);
	if (code) {
		fprintf(fp, "Try '%s -h' for more information.\n",
		    PACKAGE_TARNAME);
		exit(code);
	}
	fputs("\n"
	    "Options:\n"
	    "  -b file      Batch mode: run the commands in file, then exit\n"
	    "  -c command   Check each save: write the file only when command,\n"
	    "               run on a copy with the new text for %s, succeeds\n"
	    "  -f mode      Run the command mode, like auto-fill-mode, in each\n"
	    "               buffer made from the command line\n"
	    "  -h           Show this help text and exit\n"
	    "  -n           No backup files\n"
	    "  -q           Do not read the startup file, ~/.mg\n"
	    "  -R           Open the files read-only\n"
	    "  -s           Single-file mode: only the files named here can be opened\n"
	    "  -S           Secure mode: commands that start a program are refused\n"
	    "  -t tty       Use the terminal tty, like /dev/pts/3, for screen and\n"
	    "               keys, for debugging mg in gdb\n"
	    "  -u file      Read file as the startup file, instead of ~/.mg\n"
	    "  -v           Show the version and exit\n"
	    "  +line[:col]  Go to line, and column, in the file after it; a\n"
	    "               negative line counts from the end\n"
	    "\n"
	    "Environment:\n"
	    "  MGSECURE     Set for secure mode, as -S\n"
	    "\n", fp);
#ifdef ENABLE_HELP
	fputs("In mg, C-h q shows quick help, C-h t the tutorial, and C-x C-c\n"
	    "quits.  ", fp);
#else
	fputs("In mg, C-x C-c quits.  ", fp);
#endif
	fputs("See mg(1) for all of the commands and keys.\n"
	    "\n"
	    "Bug report address: " PACKAGE_BUGREPORT "\n", fp);
	exit(0);
}

int
main(int argc, char **argv)
{
	FILE		*ffp;
	char		 file[NFILEN];
	char		*cp, *conffile = NULL, *init_fcn_name = NULL;
	char		*batchfile = NULL;
	PF		 init_fcn = NULL;
	int	 	 o, i, nfiles;
	int	  	 nobackups = 0;
	int		 noinit = 0;
	char		*ttydev = NULL;
	struct buffer	*bp = NULL;
	struct mgwin	*wp, *selwp;

#ifdef __OpenBSD__
	if (pledge("stdio rpath wpath cpath fattr chown getpw tty proc exec", NULL) == -1)
		err(1, "pledge");
#endif

	if (getenv("MGSECURE") != NULL)
		secure = 1;

	while ((o = getopt(argc, argv, "hnqRsSvb:c:f:t:u:")) != -1)
		switch (o) {
		case 'b':
			batch = 1;
			batchfile = optarg;
			break;
		case 'c':
			check_command = optarg;
			break;
		case 'R':
			allbro = 1;
			break;
		case 's':
			singlefile = 1;
			nobackups = 1;
			break;
		case 'S':
			secure = 1;
			break;
		case 'n':
			nobackups = 1;
			break;
		case 'q':
			noinit = 1;
			break;
		case 'v':
			printf("%s\n", PACKAGE_STRING);
			exit(0);
		case 'f':
			if (init_fcn_name != NULL)
				errx(1, "cannot specify more than one "
				    "initial function");
			init_fcn_name = optarg;
			break;
		case 'h':
			usage(0);
			break;
		case 't':
			ttydev = optarg;
			break;
		case 'u':
			conffile = optarg;
			break;
		default:
			usage(1);
			break;
		}

	if (batch && (conffile != NULL)) {
                fprintf(stderr, "%s: -b and -u are mutually exclusive.\n",
                    PACKAGE_NAME);
                exit(1);
	}
	if ((secure || singlefile) && (batch || conffile != NULL))
		errx(1, "-b and -u are not allowed with -s or -S");
	if (noinit && conffile != NULL)
		errx(1, "-q and -u are mutually exclusive");
	if (ttydev != NULL && batch)
		errx(1, "-b and -t are mutually exclusive");
	if (ttydev != NULL)
		tty_use(ttydev);
	if (batch) {
		pty_init();
		conffile = batchfile;
	}
	if (secure || singlefile || (noinit && conffile == NULL))
		ffp = NULL;
	else if ((ffp = startupfile(NULL, conffile, file, sizeof(file))) == NULL &&
	    conffile != NULL) {
		fprintf(stderr, "%s: Problem with file: %s\n", PACKAGE_NAME,
		    conffile);
		exit(1);
	}

	argc -= optind;
	argv += optind;

	setlocale(LC_CTYPE, "");
	utf8_init();

	maps_init();		/* Keymaps and modes.		*/
	funmap_init();		/* Functions.			*/
	autosave_init();

#ifdef  MGLOG
	if (!mgloginit())
		errx(1, "Unable to create logging environment.");
#endif

	/*
	 * This is where we initialize standalone extensions that should
	 * be loaded dynamically sometime in the future.
	 */
	{
		extern void grep_init(void);
		extern void dired_init(void);
		extern void cmode_init(void);
		extern void confmode_init(void);
		extern void diffmode_init(void);
		extern void gitmode_init(void);
		extern void gomode_init(void);
		extern void textmode_init(void);
		extern void yamlmode_init(void);
		extern void kconfigmode_init(void);
		extern void rstmode_init(void);
		extern void awkmode_init(void);
		extern void orgmode_init(void);
		extern void hexlmode_init(void);
		extern void dtsmode_init(void);
		extern void jsonmode_init(void);
		extern void shmode_init(void);
		extern void mdmode_init(void);
		extern void nroffmode_init(void);
		extern void m4mode_init(void);
		extern void cmakemode_init(void);
		extern void mkmode_init(void);
		extern void pymode_init(void);
		extern void yangmode_init(void);
		extern void autorevert_init(void);
		extern void vc_init(void);
		extern void project_init(void);
		extern void conflict_init(void);

		conflict_init();
		mouse_init();
#ifdef ENABLE_MENU
		menu_init();
#endif
		link_init();
		clip_init();
		paste_init();
#ifdef ENABLE_AUTOREVERT
		autorevert_init();
#endif
#ifdef ENABLE_DIRED
		dired_init();
#endif
#ifdef ENABLE_COMPILE_GREP
		grep_init();
#endif
#ifdef ENABLE_VC
		vc_init();
#endif
#ifdef ENABLE_PROJECT
		project_init();
#endif
#ifdef ENABLE_CMODE
		cmode_init();
#endif
#ifdef MODE_CONF
		confmode_init();
#endif
#ifdef MODE_DIFF
		diffmode_init();
#endif
#ifdef MODE_GIT
		gitmode_init();
#endif
#ifdef MODE_GO
		gomode_init();
#endif
#ifdef MODE_TEXT
		textmode_init();
#endif
#ifdef MODE_YAML
		yamlmode_init();
#endif
#ifdef MODE_JSON
		jsonmode_init();
#endif
#ifdef MODE_DTS
		dtsmode_init();
#endif
#ifdef MODE_HEXL
		hexlmode_init();
#endif
#ifdef MODE_KCONFIG
		kconfigmode_init();
#endif
#ifdef MODE_SH
		shmode_init();
#endif
#ifdef MODE_MARKDOWN
		mdmode_init();
#endif
#ifdef MODE_AWK
		awkmode_init();
#endif
#ifdef MODE_RST
		rstmode_init();
#endif
#ifdef MODE_ORG
		orgmode_init();
#endif
#ifdef MODE_NROFF
		nroffmode_init();
#endif
#ifdef MODE_M4
		m4mode_init();
#endif
#ifdef MODE_CMAKE
		cmakemode_init();
#endif
#ifdef MODE_MAKE
		mkmode_init();
#endif
#ifdef MODE_PYTHON
		pymode_init();
#endif
#ifdef MODE_YANG
		yangmode_init();
#endif
	}

	if (init_fcn_name &&
	    (init_fcn = name_function(init_fcn_name)) == NULL)
		errx(1, "Unknown function `%s'", init_fcn_name);

	vtinit();		/* Virtual terminal.		*/
	dirinit();		/* Get current directory.	*/
	edinit(bp);		/* Buffers, windows.		*/
	ttykeymapinit();	/* Symbols, bindings.		*/
	bellinit();		/* Audible and visible bell.	*/
	dblspace = 1;		/* two spaces for sentence end. */

	/*
	 * doing update() before reading files causes the error messages from
	 * the file I/O show up on the screen.	(and also an extra display of
	 * the mode line if there are files specified on the command line.)
	 */
	update(CMODE);

	/* user startup file. */
	if (ffp != NULL) {
		inrc = 1;
		(void)load(ffp, file);
		inrc = 0;
		ffclose(ffp, NULL);
	}

	if (batch) {
		vttidy();
		return (0);
	}

	/*
	 * Now ensure any default buffer modes from the startup file are
	 * given to any files opened when parsing the startup file.
	 * Note *scratch* will also be updated.
	 */
	for (bp = bheadp; bp != NULL; bp = bp->b_bufp) {
		bp->b_flag = defb_flag;
		bp->b_tabw = defb_tabw;
		bp->b_fillcol = defb_fillcol;
		bp->b_nmodes = defb_nmodes;
		for (i = 0; i <= defb_nmodes; i++) {
                	bp->b_modes[i] = defb_modes[i];
        	}
	}
	/* the modes were drawn before the startup file was read */
	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		wp->w_rflag |= WFMODE;

	/* Force FFOTHARG=1 so that this mode is enabled, not simply toggled */
	if (init_fcn)
		init_fcn(FFOTHARG, 1);

	if (nobackups)
		makebkfile(FFARG, 0);

	for (nfiles = 0, i = 0; i < argc; i++) {
		if (argv[i][0] == '+' && strlen(argv[i]) >= 2) {
			long long lval;
			const char *errstr;

			lval = strtonum(&argv[i][1], INT_MIN, INT_MAX, &errstr);
			if (argv[i][1] == '\0' || errstr != NULL) {
				/* Maybe +LINE:COLUMN format */
				char *colon;

				colon = strchr(&argv[i][1], ':');
				if (colon != NULL && colon != &argv[i][1]) {
					*colon = '\0';
					lval = strtonum(&argv[i][1],
					    INT_MIN, INT_MAX, &errstr);
					if (errstr != NULL)
						goto notnum;
					startrow = lval;
					colon++;
					if (*colon != '\0') {
						lval = strtonum(colon,
						    0, INT_MAX, &errstr);
						if (errstr == NULL)
							startcol = (int)lval;
					}
					continue;
				}
				goto notnum;
			}
			startrow = lval;
		} else {
notnum:
			cp = adjustname(argv[i], FALSE);
			if (cp != NULL) {
				if (singlefile)
					secure_allow(cp);
				if (nfiles == 1)
					splitwind(0, 1);

				if (fisdir(cp) == TRUE) {
					(void)do_dired(cp);
					continue;
				}
				if ((curbp = findbuffer(cp)) == NULL) {
					vttidy();
					errx(1, "Can't find current buffer!");
				}
				(void)showbuffer(curbp, curwp, 0);
				if (readin(cp) != TRUE)
					killbuffer(curbp);
				else {
					/* Ensure enabled, not just toggled */
					if (init_fcn_name)
						init_fcn(FFOTHARG, 1);
					nfiles++;
				}
				if (allbro)
					curbp->b_flag |= BFREADONLY;
			}
		}
	}

	if (nfiles > 2)
		(void)showbuflist();

	update(CMODE);

	/* The files just read report their line counts over it, issue #41 */
	loadreport();

	helpstartup();

	/* fake last flags */
	thisflag = 0;
	for (;;) {
		if (epresf == KCLEAR)
			eerase();
		if (epresf == TRUE)
			epresf = KCLEAR;
		if (winch_flag) {
			do_redraw(0, 0, TRUE);
			winch_flag = 0;
		}
		searchhl(NULL, NULL, 0, 0);
		update(CMODE);
		lastflag = thisflag;
		thisflag = 0;
		selwp = curwp;

		switch (doin()) {
		case TRUE:
			break;
		case ABORT:
			ewprintf("Quit");
			/* FALLTHRU */
		case FALSE:
		default:
			macrodef = FALSE;
		}
		clipsend();

		/*
		 * The first unshifted command drops a shift selection,
		 * in the window it was made in: the command may have
		 * switched away from it, or deleted it.
		 */
		if ((lastflag & CFSHIFT) != 0 &&
		    (thisflag & (CFSHIFT | CFMARK)) == 0)
			for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
				if (wp == selwp)
					mark_deactivate(wp);
	}
}

/*
 * Initialize default buffer and window. Default buffer is called *scratch*.
 */
static void
edinit(struct buffer *bp)
{
	struct mgwin	*wp;

	bheadp = NULL;
	bp = bfind("*scratch*", TRUE);		/* Text buffer.          */
	if (bp == NULL)
		panic("edinit");

	wp = new_window(bp);
	if (wp == NULL)
		panic("edinit: Out of memory");

	curbp = bp;				/* Current buffer.	 */
	wheadp = wp;
	curwp = wp;
	wp->w_wndp = NULL;			/* Initialize window.	 */
	wp->w_linep = wp->w_dotp = bp->b_headp;
	wp->w_ntrows = nrow - 2;		/* 2 = mode, echo.	 */
	wp->w_rflag = WFMODE | WFFULL;		/* Full.		 */
}

/*
 * Use the terminal dev, for -t, instead of the one mg was started in,
 * which keeps its errors.
 */
static void
tty_use(const char *dev)
{
	int	 fd;

	/* not to wait for the carrier of a serial line */
	if ((fd = open(dev, O_RDWR | O_NOCTTY | O_NONBLOCK)) == -1)
		err(1, "%s", dev);
	if (!isatty(fd))
		errx(1, "%s: not a terminal", dev);
	if (fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) & ~O_NONBLOCK) == -1)
		err(1, "%s", dev);
	if (dup2(fd, STDIN_FILENO) == -1 || dup2(fd, STDOUT_FILENO) == -1)
		err(1, "%s", dev);
	if (fd > STDOUT_FILENO)
		close(fd);
}

/*
 * Create pty for batch mode.
 */
static void
pty_init(void)
{
	struct winsize	 ws;
	int		 master;
	int		 slave;

	memset(&ws, 0, sizeof(ws));
	ws.ws_col = 80,
	ws.ws_row = 24;

	openpty(&master, &slave, NULL, NULL, &ws);
	login_tty(slave);

	return;
}

/*
 * Quit command.  If an argument, always quit.  Otherwise confirm if a buffer
 * has been changed and not written out.  Normally bound to "C-x C-c".
 */
int
quit(int f, int n)
{
	int	 s;

	if ((s = anycb(FALSE)) == ABORT)
		return (ABORT);
	if (s == FIOERR || s == UERROR)
		return (FALSE);
	if (s == FALSE
	    || eyesno("Modified buffers exist; really exit") == TRUE) {
		compile_killall();
		autosave_exit();
		vttidy();
#ifdef ENABLE_CTAGS
		closetags();
#endif
		exit(0);
	}
	return (TRUE);
}

/*
 * User abort.  Should be called by any input routine that sees a C-g to abort
 * whatever C-g is aborting these days. Currently does nothing.
 */
int
ctrlg(int f, int n)
{
	mark_deactivate(curwp);
	return (ABORT);
}
