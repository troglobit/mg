/*	$OpenBSD: def.h,v 1.180 2023/04/21 13:39:37 op Exp $	*/

/* This file is in the public domain. */

/*
 * This file is the general header file for all parts
 * of the Mg display editor. It contains all of the
 * general definitions and macros. It also contains some
 * conditional compilation flags. All of the per-system and
 * per-terminal definitions are in special header files.
 */

#include	"config.h"

#if defined(__OpenBSD__) || defined(__NetBSD__) || defined(__FreeBSD__)
# include	<sys/queue.h>
# include	<sys/tree.h>
# ifdef __FreeBSD__
#  include	<libutil.h>
# else
#  include	<util.h>
# endif
#else /* __NotBSD__, DragonFly BSD, or macOS */
# include	"queue.h"
# include	"tree.h"
# if defined(__DragonFly__) || defined(__APPLE__)
#  include	<util.h>
# endif
#endif

#ifdef HAVE_PTY_H
# include	<pty.h>			/* openpty() et al. */
#endif

#ifdef HAVE_UTMP_H
# include	<utmp.h>		/* login_pty() on Linux */
#endif

#ifdef __sun
#include	<strings.h>
#include	<unistd.h>
#endif

#include	<signal.h>
#include	<sys/stat.h>
#include	<termios.h>		/* struct winsize et al. */

#ifndef HAVE_STRLCPY
size_t  strlcpy(char *dst, const char *src, size_t siz);
#endif

#ifndef HAVE_STRLCAT
size_t  strlcat(char *dst, const char *src, size_t siz);
#endif

#ifndef HAVE_SHQUOTE
size_t  shquote(const char *arg, char *buf, size_t bufsize);
#endif

#ifndef HAVE_STRTONUM
long long strtonum(const char *numstr, long long minval, long long maxval, const char **errstrp);
#endif

#ifndef HAVE_REALLOCARRAY
void   *reallocarray(void *optr, size_t nmemb, size_t size);
#endif

#ifndef HAVE_RECALLOCARRAY
void   *recallocarray(void *optr, size_t oldnmemb, size_t newnmemb, size_t size);
#endif

#ifndef HAVE_FPARSELN
char   *fparseln(FILE *, size_t *, size_t *, const char[3], int);
#define FPARSELN_UNESCESC	0x01
#define FPARSELN_UNESCCONT	0x02
#define FPARSELN_UNESCCOMM	0x04
#define FPARSELN_UNESCREST	0x08
#define FPARSELN_UNESCALL	0x0f
#endif

#ifndef HAVE_LOGIN_TTY
int	login_tty(int fd);
#endif

#ifndef HAVE_OPENPTY
int	openpty(int *amaster, int *aslave, char *name, struct termios *termp, struct winsize *winp);
#endif

#ifndef HAVE_FUTIMENS
int     futimens(int, const struct timespec[2]);
#endif

#ifndef __dead
#define __dead
#endif

#if defined(__APPLE__) || defined(__NetBSD__) 
#define st_atim st_atimespec
#define st_ctim st_ctimespec
#define st_mtim st_mtimespec
#endif

#ifndef LOGIN_NAME_MAX
# ifdef _POSIX_LOGIN_NAME_MAX
#  define LOGIN_NAME_MAX _POSIX_LOGIN_NAME_MAX
# else
#  define LOGIN_NAME_MAX 9
# endif
#endif

#ifndef DEFFILEMODE
#define DEFFILEMODE 0666
#endif

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL	SO_NOSIGPIPE
#endif

#include	"chrdef.h"

typedef int	(*PF)(int, int);	/* generally useful type */

/*
 * Table sizes, etc.
 */
#define NFILEN	1024		/* Length, file name.		 */
#define NBUFN	NFILEN		/* Length, buffer name.		 */
#define NLINE	256		/* Length, line.		 */
#define PBMODES 6		/* modes per buffer		 */
#define NPAT	80		/* Length, pattern.		 */
#define HUGE	1000		/* A rather large number.	 */
#define NSRCH	128		/* Undoable search commands.	 */
#define NXNAME	64		/* Length, extended command.	 */
#define NKNAME	20		/* Length, key names.		 */
#define NTIME	50		/* Length, timestamp string.	 */

/*
 * Universal.
 */
#define FALSE	0		/* False, no, bad, etc.		 */
#define NELEMS(a) (sizeof(a) / sizeof((a)[0]))
#define TRUE	1		/* True, yes, good, etc.	 */
#define ABORT	2		/* Death, ^G, abort, etc.	 */
#define UERROR	3		/* User Error.			 */
#define REVERT	4		/* Revert the buffer		 */

#define KCLEAR	2		/* clear echo area		 */

/*
 * These flag bits keep track of
 * some aspects of the last command. The CFCPCN
 * flag controls goal column setting. The CFKILL
 * flag controls the clearing versus appending
 * of data in the kill buffer.
 */
#define CFCPCN	0x0001		/* Last command was C-p or C-n	 */
#define CFKILL	0x0002		/* Last command was a kill	 */
#define CFINS	0x0004		/* Last command was self-insert	 */
#define CFINDT	0x0008		/* Last command was an indent cycle */
#define CFSHIFT	0x0010		/* Last command was a shifted move */
#define CFMARK	0x0020		/* Last command activated the mark */
#define CFBUFCYC 0x0040		/* Last command cycled buffers	 */
#define CFSETMARK 0x0080	/* Last command was set-mark	 */
#define CFRECENTER 0x0100	/* Last command was recenter-top-bottom */
#define CFWINLINE 0x0200	/* Last command was move-to-window-line-top-bottom */
#define CFDABBREV 0x0400	/* Last command was dabbrev-expand */
#define CFVISCN	0x0800		/* Last command moved by rows	 */

/*
 * File I/O.
 */
#define FIOSUC	0		/* Success.			 */
#define FIOFNF	1		/* File not found.		 */
#define FIOEOF	2		/* End of file.			 */
#define FIOERR	3		/* Error.			 */
#define FIOLONG 4		/* long line partially read	 */
#define FIODIR  5		/* File is a directory		 */
#define FIOGZIP 6		/* File is gzipped (read-only)   */

/*
 * Display colors.
 */
#define CNONE	0		/* Unknown color.		 */
#define CTEXT	1		/* Text color.			 */
#define CMODE	2		/* Mode line color.		 */

/*
 * Flags for keyboard invoked functions.
 */
#define FFUNIV		1	/* universal argument		 */
#define FFNEGARG	2	/* negative only argument	 */
#define FFOTHARG	4	/* other argument		 */
#define FFARG		7	/* any argument			 */
#define FFRAND		8	/* Called by other function	 */

/*
 * Flags for "eread".
 */
#define EFFUNC	0x0001		/* Autocomplete functions.	 */
#define EFBUF	0x0002		/* Autocomplete buffers.	 */
#define EFFILE	0x0004		/* " files (maybe someday)	 */
#define EFLIST	0x0080		/* Autocomplete a list, eread_list() */
#define EFAUTO	0x0087		/* Some autocompletion on	 */
#define EFCMD	0x0100		/* TAB completes the file name at dot */
#define EFNEW	0x0008		/* New prompt.			 */
#define EFCR	0x0010		/* Echo CR at end; last read.	 */
#define EFDEF	0x0020		/* buffer contains default args	 */
#define EFNUL	0x0040		/* Null Minibuffer OK		 */

/*
 * Direction of insert into kill ring
 */
#define KNONE	0x00
#define KFORW	0x01		/* forward insert into kill ring */
#define KBACK	0x02		/* Backwards insert into kill ring */
#define KREG	0x04		/* This is a region-based kill */

#define MAX_TOKEN 64

#define	BUFSIZE	128	/* Size of command argument buffers  */
/*
 * Previously from sysdef.h
 */
typedef int	RSIZE;		/* Type for file/region sizes    */
typedef short	KCHAR;		/* Type for internal keystrokes  */

/*
 * This structure holds the starting position
 * (as a line/offset pair) and the number of characters in a
 * region of a buffer. This makes passing the specification
 * of a region around a little bit easier.
 */
struct region {
	struct line	*r_linep;	/* Origin line address.		 */
	int		 r_offset;	/* Origin line offset.		 */
	int		 r_lineno;	/* Origin line number		 */
	RSIZE		 r_size;	/* Length in characters.	 */
};

/*
 * Where dot and mark are, by line number and offset, so a command
 * that moves them, or rewrites the lines they are on, can put them
 * back as far as the lines still reach.
 */
struct regionpos {
	int	 dotline, doto, markline, marko;
};


/*
 * All text is kept in circularly linked
 * lists of "line" structures. These begin at the
 * header line (which is the blank line beyond the
 * end of the buffer). This line is pointed to by
 * the "buffer" structure. Each line contains the number of
 * bytes in the line (the "used" size), the size
 * of the text array, and the text. The end of line
 * is not stored as a byte; it's implied. Future
 * additions will include update hints, and a
 * list of marks into the line.
 */
struct line {
	struct line	*l_fp;		/* Link to the next line	 */
	struct line	*l_bp;		/* Link to the previous line	 */
	int		 l_size;	/* Allocated size		 */
	int		 l_used;	/* Used size			 */
	char		*l_text;	/* Content of the line		 */
	char		 l_hidden;	/* Folded away, see foldreveal() */
};
#define lhidden(lp)	((lp)->l_hidden)

/*
 * The rationale behind these macros is that you
 * could (with some editing, like changing the type of a line
 * link from a "struct line *" to a "REFLINE", and fixing the commands
 * like file reading that break the rules) change the actual
 * storage representation of lines to use something fancy on
 * machines with small address spaces.
 */
#define lforw(lp)	((lp)->l_fp)
#define lback(lp)	((lp)->l_bp)
#define lgetc(lp, n)	(CHARMASK((lp)->l_text[(n)]))
#define lputc(lp, n, c) ((lp)->l_text[(n)]=(c))
#define llength(lp)	((lp)->l_used)
#define ltext(lp)	((lp)->l_text)

/*
 * All repeated structures are kept as linked lists of structures.
 * All of these start with a LIST structure (except lines, which
 * have their own abstraction). This will allow for
 * later conversion to generic list manipulation routines should
 * I decide to do that. It does mean that there are four extra
 * bytes per window. I feel that this is an acceptable price,
 * considering that there are usually only one or two windows.
 */
struct list {
	union {
		struct mgwin	*l_wp;
		struct buffer	*x_bp;	/* l_bp is used by struct line */
		struct list	*l_nxt;
	} l_p;
	char *l_name;
};

/*
 * Usual hack - to keep from uglifying the code with lotsa
 * references through the union, we #define something for it.
 */
#define l_next	l_p.l_nxt

/*
 * There is a window structure allocated for
 * every active display window. The windows are kept in a
 * big list, in top to bottom screen order, with the listhead at
 * "wheadp". Each window contains its own values of dot and mark.
 * The flag field contains some bits that are set by commands
 * to guide redisplay; although this is a bit of a compromise in
 * terms of decoupling, the full blown redisplay is just too
 * expensive to run for every input character.
 */
struct mgwin {
	struct list	 w_list;	/* List header			*/
	struct buffer	*w_bufp;	/* Buffer displayed in window	*/
	struct line	*w_linep;	/* Top line in the window	*/
	struct line	*w_dotp;	/* Line containing "."		*/
	struct line	*w_markp;	/* Line containing "mark"	*/
	int		 w_doto;	/* Byte offset for "."		*/
	int		 w_marko;	/* Byte offset for "mark"	*/
	int		 w_toprow;	/* Origin 0 top row of window	*/
	int		 w_ntrows;	/* # of rows of text in window	*/
	int		 w_leftcol;	/* Origin 0 left column		*/
	int		 w_ntcols;	/* # of columns in window	*/
	int		 w_frame;	/* #lines to reframe by.	*/
	char		 w_rflag;	/* Redisplay Flags.		*/
	char		 w_flag;	/* Flags.			*/
	struct line	*w_wrapline;	/* top line, when begun at ...	*/
	int		 w_wrapo;	/* ... this offset, a row of it	*/
	int		 w_dotline;	/* current line number of dot	*/
	int		 w_markline;	/* current line number of mark	*/
	int		 w_markact;	/* mark active, region is shown	*/
	int		 w_rect;	/* the region is a rectangle	*/
};
#define w_wndp	w_list.l_p.l_wp
#define w_name	w_list.l_name

/*
 * Window redisplay flags are set by command processors to
 * tell the display system what has happened to the buffer
 * mapped by the window. Setting "WFFULL" is always a safe thing
 * to do, but it may do more work than is necessary. Always try
 * to set the simplest action that achieves the required update.
 * Because commands set bits in the "w_flag", update will see
 * all change flags, and do the most general one.
 */
#define WFFRAME 0x01			/* Force reframe.		 */
#define WFMOVE	0x02			/* Movement from line to line.	 */
#define WFEDIT	0x04			/* Editing within a line.	 */
#define WFFULL	0x08			/* Do a full display.		 */
#define WFMODE	0x10			/* Update mode line.		 */

/*
 * Variable structure.
 */
struct varentry {
	SLIST_ENTRY(varentry) entry;
	char	 v_buf[BUFSIZE];
	char	*v_name;
	char	*v_vals;
	int	 v_count;
};
SLIST_HEAD(vhead, varentry);

/*
 * Window flags
 */
#define WNONE  0x00 			/* No special window options.	*/
#define WEPHEM 0x01 			/* Window is ephemeral.	 	*/
#define WPOPUP 0x02 			/* Window was made for a pop-up.*/

struct undo_rec;
TAILQ_HEAD(undoq, undo_rec);

/*
 * Previously from sysdef.h
 * Only used in struct buffer.
 */
struct fileinfo {
        uid_t           fi_uid;
        gid_t           fi_gid;
        mode_t          fi_mode;
        struct timespec fi_mtime;       /* Last modified time */
        off_t           fi_size;        /* Size the buffer reflects */
        dev_t           fi_dev;
        ino_t           fi_ino;
};

/*
 * Text is kept in buffers. A buffer header, described
 * below, exists for every buffer in the system. The buffers are
 * kept in a big list, so that commands that search for a buffer by
 * name can find the buffer header. There is a safe store for the
 * dot and mark in the header, but this is only valid if the buffer
 * is not being displayed (that is, if "b_nwnd" is 0). The text for
 * the buffer is kept in a circularly linked list of lines, with
 * a pointer to the header line in "b_headp".
 */
struct buffer {
	struct list	 b_list;	/* buffer list pointer		 */
	struct buffer	*b_altb;	/* Link to alternate buffer	 */
	struct line	*b_dotp;	/* Link to "." line structure	 */
	struct line	*b_markp;	/* ditto for mark		 */
	struct line	*b_headp;	/* Link to the header line	 */
	struct maps_s	*b_modes[PBMODES]; /* buffer modes		 */
	int		 b_doto;	/* Offset of "." in above line	 */
	int		 b_marko;	/* ditto for the "mark"		 */
	short		 b_nmodes;	/* number of non-fundamental modes */
	char		 b_nwnd;	/* Count of windows on buffer	 */
	int		 b_flag;	/* Flags			 */
	char		 b_fname[NFILEN]; /* File name			 */
	char		 b_cwd[NFILEN]; /* working directory		 */
	char		*b_nlseq;	/* Newline sequence of chars	 */
	char		*b_nlchr;	/* 1st newline character	 */
	/* writes the buffer in place of ffputbuf(), or NULL */
	int		(*b_put)(FILE *, struct buffer *);
	int		 b_tabw;	/* Width of a tab character	 */
	int		 b_fillcol;	/* Column auto-fill wraps at	 */
	struct fileinfo	 b_fi;		/* File attributes		 */
	struct undoq	 b_undo;	/* Undo actions list		 */
	struct undo_rec *b_undoptr;
	int		 b_dotline;	/* Line number of dot */
	int		 b_markline;	/* Line number of mark */
	int		 b_lines;	/* Number of lines in file	*/
	char		 b_vc[40];	/* "Git-main", see vcstate()	 */
	char		 b_asave;	/* Auto-save state, autosave.c	 */
	char		 b_locked;	/* Has the lock on its file	 */
};
#define b_bufp	b_list.l_p.x_bp
#define b_bname b_list.l_name

/* Some helper macros, in case they ever change to functions */
#define bfirstlp(buf)	(lforw((buf)->b_headp))
#define blastlp(buf)	(lback((buf)->b_headp))

#define BFCHG	0x01			/* Changed.			 */
#define BFBAK	0x02			/* Need to make a backup.	 */
#define BFNOTAB 0x04			/* no tab mode			 */
#define BFOVERWRITE 0x08		/* overwrite mode		 */
#define BFREADONLY  0x10		/* read only mode		 */
#define BFDIRTY     0x20		/* Buffer was modified elsewhere */
#define BFIGNDIRTY  0x40		/* Ignore modifications 	 */
#define BFDIREDDEL  0x80		/* Dired has a deleted 'D' file	 */
#define BFHARDTAB   0x100		/* Tabs were asked for, by name	 */
#define BFWORDWRAP  0x200		/* Wrapped rows break at blanks	 */
/*
 * This structure holds information about recent actions for the Undo command.
 */
struct undo_rec {
	TAILQ_ENTRY(undo_rec) next;
	enum {
		INSERT = 1,
		DELETE,
		BOUNDARY,
		MODIFIED,
		DELREG
	} type;
	struct region	 region;
	int		 pos;
	char		*content;
};

/*
 * Prototypes.
 */

/* tty.c X */
void		 ttinit(void);
void		 ttreinit(void);
void		 ttmodes(int);
void		 tttidy(void);
void		 ttmove(int, int);
void		 tteeol(void);
void		 tteeop(void);
void		 ttbeep(void);
void		 ttinsl(int, int, int);
void		 ttdell(int, int, int);
void		 ttwindow(int, int);
void		 ttnowindow(void);
void		 ttcolor(int);
void		 ttattr(int, int);
void		 ttemph(int);
void		 ttresize(void);

extern volatile sig_atomic_t winch_flag;

/* ttyio.c */
void		 ttopen(void);
int		 ttraw(void);
void		 ttclose(void);
int		 ttcooked(void);
int		 ttputc(int);
int		 ttputcell(int);
void		 ttflush(void);
int		 ttgetc(void);
struct pollfd;
int		 ttwait(int);
int		 ttpoll(struct pollfd *, int, int);
int		 charswaiting(void);

/* dir.c */
void		 dirinit(void);
int		 changedir(int, int);
int		 showcwdir(int, int);
int		 getcwdir(char *, size_t);
int		 make_dir(int, int);
int		 do_makedir(char *);
int		 ask_makedir(void);

/* dired.c */
struct buffer	*dired_(char *);
int		 dired_jump(int, int);
int 		 do_dired(char *);
int		 visitfile(char *);

/* file.c X */
int		 fileinsert(int, int);
int		 filevisit(int, int);
int		 filevisitalt(int, int);
int		 filevisitro(int, int);
int		 poptofile(int, int);
int		 readin(char *);
void		 automode(const char *);
int		 insertfile(char *, char *, int);
int		 filewrite(int, int);
int		 filesave(int, int);
int		 buffsave(struct buffer *);
int		 makebkfile(int, int);
int		 reqnewline(int, int);
int		 writeout(FILE **, struct buffer *, char *);
void		 upmodes(struct buffer *);
size_t		 xbasename(char *, const char *, size_t);
size_t		 xdirname(char *, const char *, size_t);
int		 do_filevisitalt(char *);

/* line.c X */
struct line	*lalloc(int);
void		 foldreveal(struct buffer *, struct line *);
int		 foldrange(struct buffer *, struct line *,
		     const struct line *, int);
int		 lrealloc(struct line *, int);
void		 lappend(struct buffer *, struct line *);
int		 lsettext(struct line *, const char *, int);
void		 lfree(struct line *);
void		 lchange(int);
int		 linsert(int, int);
int		 insstr(const char *);
int		 insbytes(const char *, int);
int		 lnewline_at(struct line *, int);
int		 lnewline(void);
int		 ldelete(RSIZE, int);
int		 ldelnewline(void);
int		 lreplace(RSIZE, char *);
char *		 linetostr(const struct line *);
int		 setcasereplace(int, int);

/* yank.c X */

void		 kdelete(void);
int		 kinsert(int, int);
int		 kremove(int);
int		 kchunk(char *, RSIZE, int);
int		 killline(int, int);
int		 yank(int, int);
int		 clipmode(int, int);
void		 clipsend(void);
void		 clip_init(void);

/* window.c X */
struct mgwin	*new_window(struct buffer *);
int		 reposition(int, int);
int		 recentertb(int, int);
int		 movetowinline(int, int);
int		 movetowinlinetb(int, int);
int		 redraw(int, int);
int		 do_redraw(int, int, int);
int		 nextwind(int, int);
int		 prevwind(int, int);
int		 onlywind(int, int);
int		 splitwind(int, int);
int		 splitwindh(int, int);
struct mgwin	*splitpop(int);
int		 balancewind(int, int);
int		 wintop(int);
extern int	 wtoprow;
int		 moveseam(int, int, int);
int		 enlargewindh(int, int);
int		 resizewindleft(int, int);
int		 resizewindright(int, int);
int		 resizewindup(int, int);
int		 resizewinddown(int, int);
int		 shrinkwindh(int, int);
int		 windmoveleft(int, int);
int		 windmoveright(int, int);
int		 windmoveup(int, int);
int		 windmovedown(int, int);
int		 enlargewind(int, int);
int		 shrinkwind(int, int);
int		 delwind(int, int);

/* buffer.c */
int		 settabw(int, int);
int		 togglereadonly(int, int);
int		 togglereadonlyall(int, int);
int		 prevbuffer(int, int);
int		 nextbuffer(int, int);
struct buffer   *bfind(const char *, int);
int		 poptobuffer(int, int);
int		 killbuffer(struct buffer *);
int		 killbuffer_cmd(int, int);
int		 killcurbuf(int, int);
int		 renamebuf(int, int);
int		 savebuffers(int, int);
int		 listbuffers(int, int);
int		 showbuflist(void);
int		 addlinef(struct buffer *, char *, ...);
int		 bufappend(struct buffer *, const char *, size_t);
void		 bufeob(struct buffer *);
#define	 addline(bp, text)	addlinef(bp, "%s", text)
int		 anycb(int);
int		 bclear(struct buffer *);
int		 showbuffer(struct buffer *, struct mgwin *, int);
int		 augbname(char *, const char *, size_t);
int		 uniqbname(char *, size_t, size_t);
int		 setbname(struct buffer *, const char *);
struct mgwin    *popbuf(struct buffer *, int);
int		 bufferinsert(int, int);
int		 usebuffer(int, int);
int		 usebufname(const char *);
int		 notmodified(int, int);
int		 popbuftop(struct buffer *, int);
struct mgwin	*bufwind(struct buffer *);
struct buffer	*popbuffer(const char *, struct maps_s *);
struct mgwin	*popshow(struct buffer *);
int		 popclose(struct buffer *, struct mgwin *);
struct maps_s	*popmode(const char *);
int		 popselect(struct buffer *);
int		 popdone(struct buffer *);
int		 pophide(struct buffer *);
int		 getbufcwd(char *, size_t);
int		 checkdirty(struct buffer *);
int		 revertbuffer(int, int);
int		 revertbp(struct buffer *);
int		 diffbuffer(int, int);
struct buffer	*findbuffer(char *);

/* display.c */
int		 vtresize(int, int, int);
void		 vtinit(void);
void		 vttidy(void);
void		 update(int);
int		 linenotoggle(int, int);
int		 colnotoggle(int, int);
extern int	 timesh;
int		 timetoggle(int, int);
int		 timeupdate(void);
int		 visualmark(int, int);
int		 fontlock(int, int);
int		 fontlocked(void);
int		 vtover(int, int, const char *, int, int, int);
typedef int	(*matchfn)(struct line *, int, int *, int *);
void		 searchhl(matchfn, struct line *, int, int);
int		 searchhltoggle(int, int);
int		 linerows(struct line *, struct mgwin *);
int		 topoff(struct mgwin *);
int		 toprows(struct mgwin *);
void		 settop(struct mgwin *, struct line *, int);
int		 dotshown(struct mgwin *);
int		 rowend(struct line *, struct mgwin *, int);
int		 rowstart(struct line *, struct mgwin *, int);
int		 rowcol(struct line *, struct mgwin *, int, int);
int		 rowbyte(struct line *, struct mgwin *, int, int);
int		 winpos(struct mgwin *, int, int, struct line **);

/* echo.c X */
void		 eerase(void);
PF		 mbkey(int *);
int		 eyorn(const char *);
int		 eynorr(const char *);
int		 eyesno(const char *);
int		 useshortanswers(int, int);
void		 ewprintf(const char *fmt, ...);
char		*eread(const char *, char *, size_t, int, ...)
				__attribute__((__format__ (printf, 1, 5)));
void		 eread_list(struct list *(*)(const char *));
struct list	*eread_listed(const char *);
void		 eread_dir(const char *);
int		 getxtra(struct list *, struct list *, int, int);
void		 free_file_list(struct list *);
int		 list_push(struct list **, const char *);

/* fileio.c */
int		 ffropen(FILE **, const char *, struct buffer *);
void		 ffstat(FILE *, struct buffer *);
int		 ffwopen(FILE **, const char *, struct buffer *);
int		 ffclose(FILE *, struct buffer *);
void		 ffgzclose(FILE *);
int		 isgzip(const char *);
int		 ffputbuf(FILE *, struct buffer *, int);
int		 ffgetline(FILE *, char *, int, int *);
int		 fbackupfile(const char *);
char		*adjustname(const char *, int);
FILE		*startupfile(char *, char *, char *, size_t);
int		 copy(char *, char *);
struct list	*make_file_list(char *);
const char	*findup(const char *, const char *const [], char *, size_t);
#ifndef fisdir
int		 fisdir(const char *);
#endif
int		 fchecktime(struct buffer *);
int		 fupdstat(struct buffer *);
int		 backuptohomedir(int, int);
int		 toggleleavetmp(int, int);
char		*expandtilde(const char *);

/* kbd.c X */
int		 do_meta(int, int);
int		 bsmap(int, int);
void		 ungetkey(int);
void		 ungetesc(void);
#define PASTE_START	1	/* ungetpaste() */
#define PASTE_END	2
int		 ungetpaste(void);
int		 getkey(int);
int		 doin(void);
int		 rescan(int, int);
int		 universal_argument(int, int);
int		 digit_argument(int, int);
int		 negative_argument(int, int);
int		 ask_selfinsert(int, int);
int		 selfinsert(int, int);
int		 quote(int, int);

/* main.c */
int		 ctrlg(int, int);
int		 quit(int, int);

/* ttyio.c */
void		 panic(char *);

/* cinfo.c */
char		*getkeyname(char  *, size_t, int);
void		 keyseqname(char *, size_t, const KCHAR *, int);

/* syntax.c */
#define SYN_NONE	0
#define SYN_COMMENT	1
#define SYN_KEYWORD	2
#define SYN_TYPE	3
#define SYN_STRING	4
#define SYN_NUMBER	5
#define SYN_PREPROC	6
#define SYN_HEADING	7
#define SYN_QUOTE	8
#define SYN_MATCH	9	/* search match, display only	*/
#define SYN_LINK	10	/* a URL, display only		*/
#define SYN_BOLD	11	/* bold and underlined text of	*/
#define SYN_ULINE	12	/* a formatted manual page	*/

/* what the yang rules leave open at the end of a line */
#define YANG_COMMENT	1
#define YANG_DQUOTE	2
#define YANG_SQUOTE	3
#define YANG_LEX	3	/* mask for the above		*/

struct syntax;
#ifdef ENABLE_SYNTAX
const struct syntax *syntax_lookup(struct buffer *);
int		 syn_multiline(struct buffer *);
int		 syn_comment(struct buffer *, const char **, const char **,
		     const char **);
int		 matchat(const struct line *, int, const char *);
int		 syn_parse(const struct syntax *, const struct line *,
		     int, char *);
int		 syn_state(const struct syntax *, struct buffer *,
		     struct line *);
int		 syn_verbatim(struct buffer *, struct line *, int *);
int		 syn_class(struct buffer *, struct line *, int);
void		 syn_annotate(const struct syntax *);
#else
/* without the engine, no buffer has syntax rules */
#define syntax_lookup(bp)		NULL
#define syn_multiline(bp)		0
#define syn_verbatim(bp, lp, st)	((void)(st), 0)
#define syn_state(sy, bp, lp)		0
#define syn_class(bp, lp, o)		SYN_NONE
#define syn_annotate(sy)		do { } while (0)
#define syn_parse(sy, lp, st, attr)	((void)(st), 0)
#endif
int		 man_parse(const struct line *, int, char *);
int		 rst_adornment(const struct line *);
int		 org_stars(const struct line *);

/* what git format-patch --cover-letter leaves for the subject and blurb */
#define MAIL_SUBJECT	"*** SUBJECT HERE ***"
#define MAIL_BLURB	"*** BLURB HERE ***"

/* autosave.c */
int		 autosavemode(int, int);
int		 recoverfile(int, int);
void		 autosave_init(void);
void		 autosave_changed(struct buffer *);
void		 autosave_forget(struct buffer *);
void		 autosave_all(void);
int		 autosave_wait(void);
void		 autosave_check(void);
void		 autosave_exit(void);
void		 autosave_notice(const char *);

/* check.c */
#define CHECK_WRITE	2	/* check_write(): passed, not written */
extern const char	*check_command;
int		 check_write(struct buffer *, const char *, int);

/* conflict.c */
int		 conflict_marker(const struct line *);

/* dabbrev.c */
int		 dabbrev(int, int);

/* editorconfig.c */
int		 ecmode(int, int);
void		 ec_apply(const char *);

/* link.c */
#define LINK_STOP	" \t\"'`<>()[]{}|,;"	/* what ends a link */
#define LINK_TRIM	".:!?"			/* not the last of one */
void		 link_init(void);
int		 ffap(int, int);

/* lock.c */
int		 lockmode(int, int);
void		 lock_take(struct buffer *);
void		 lock_release(struct buffer *);
void		 lock_exit(void);

/* mouse.c */
void		 mouse_init(void);
void		 mouse_tty(int);
void		 mouse_skip(void);
int		 mouseevent(int, int);

/* outline.c */
struct outline {
	struct line	*lp;		/* the line of a heading */
	int		 line;		/* and its number */
	int		 level;
};
int		 outline_heads(struct outline **,
		     int (*)(const struct line *, int));
int		 outline_go(int, int (*)(struct outline **));
int		 outline_fold(int (*)(struct outline **));
int		 outline_foldall(int (*)(struct outline **));
int		 outline_list(int (*)(struct outline **));

/* hexlmode.c */
#define HEXL_BYTES	16	/* bytes on a line */
#define HEXL_HEX	10	/* column of the first hex digit */
#define HEXL_TEXT	51	/* column of the first character */
void		 hexl_forget(struct buffer *);

/* menu.c */
void		 menu_init(void);
int		 menu_baropen(int, int);
int		 menu_run(int);
int		 menu_draw(int *, int *);
int		 menu_mouse(int, int, int, int);

/* paste.c */
void		 paste_init(void);
void		 paste_tty(int);
char		*paste_read(size_t *);
int		 paste_drop(void);
size_t		 paste_line(const char *, size_t, size_t *);
int		 bracketed_paste(int, int);

/* register.c */
int		 pointtoreg(int, int);
int		 jumptoreg(int, int);
int		 copytoreg(int, int);
int		 insertreg(int, int);

/* rect.c */
int		 rectmode(int, int);
int		 killrect(int, int);
int		 delrect(int, int);
int		 copyrect(int, int);
int		 yankrect(int, int);
int		 openrect(int, int);
int		 clearrect(int, int);
int		 stringrect(int, int);
int		 rect_yankpending(void);
void		 rect_forget(void);

/* utf8.c */
void		 utf8_init(void);
int		 utf8_iscont(int);
int		 utf8_isword(const char *, int);
int		 utf8_seqlen(int);
int		 utf8_decode(const char *, int, int *);
int		 utf8_get(const struct line *, int, int *);
int		 utf8_width(int);

/* basic.c */
int		 gotobol(int, int);
int		 backchar(int, int);
int		 gotoeol(int, int);
int		 forwchar(int, int);
void		 bytesback(int);
void		 bytesforw(int);
int		 gotobob(int, int);
int		 gotoeob(int, int);
void		 wineob(struct mgwin *);
int		 forwline(int, int);
int		 backline(int, int);
int		 prevhist(int, int);
int		 nexthist(int, int);
void		 setgoal(void);
int		 getgoal(struct line *);
int		 forwpage(int, int);
int		 backpage(int, int);
int		 forw1page(int, int);
int		 back1page(int, int);
int		 pagenext(int, int);
void		 isetmark(void);
void		 mark_deactivate(struct mgwin *);
int		 setmark(int, int);
int		 clearmark(int, int);
int		 swapmark(int, int);
int		 gotoline(int, int);
int		 gotochar(int, int);
int		 movetocol(int, int);
int		 setlineno(int);

/* comment.c X */
int		 commentdwim(int, int);
int		 commentregion(int, int);
int		 uncommentregion(int, int);
int		 commentline(int, int);
int		 setcommentcol(int, int);

/* util.c X */
int		 ntabstop(int, int);
int		 showcpos(int, int);
int		 getcolpos(struct mgwin *);
int		 charcols(const struct line *, int, int, int, int *);
int		 linecols(const struct line *, int);
int		 bytecol(const struct line *, int, int);
int		 colbyte(const struct line *, int, int, int *);
int		 twiddle(int, int);
int		 openline(int, int);
int		 enewline(int, int);
int		 deblank(int, int);
int		 justone(int, int);
int		 delwhite(int, int);
int		 delleadwhite(int, int);
RSIZE		 forwbytes(struct line *, int, int);
int		 wscleanup(int, int);
int		 deltrailwhite(int, int);
int		 lfindent(int, int);
int		 indent(int, int);
int		 setindent(int);
int		 lineindent(const struct line *, int *);
int		 prevlineindent(struct line **);
void		 linecode(struct line *, char *);
int		 bracketnet(struct line *, const char *, const char *,
		     int *);
int		 bracketindent(const char *, const char *);
int		 indentnewline(PF);
int		 indentinsert(PF);
int		 forwdel(int, int);
int		 backdel(int, int);
int		 space_to_tabstop(int, int);
int		 backtoindent(int, int);
int		 joinline(int, int);

/* tags.c X */
int		 findtag(int, int);
int		 findtagother(int, int);
int		 tagsapropos(int, int);
void		 xrefclear(void);
int		 xrefadd(const char *, const char *, int, const char *,
		     const char *);
int		 xreflist(const char *, const char *);
int		 xrefstep(int, int);
int 		 poptag(int, int);
#ifdef ENABLE_CTAGS
void		 tagmark(void);
#else
static inline void tagmark(void) { }
#endif
int		 tagsvisit(int, int);
int		 curtoken(int, int, char *);
struct list	*complete_tag_list(const char *);

/* cscope.c */
int		 cssymbol(int, int);
int		 csdefinition(int, int);
int		 csfuncalled(int, int);
int		 cscallerfuncs(int, int);
int		 csfindtext(int, int);
int		 csegrep(int, int);
int		 csfindfile(int, int);
int		 csfindinc(int, int);
int		 csnextfile(int, int);
int		 csnextmatch(int, int);
int		 csprevfile(int, int);
int		 csprevmatch(int, int);
int		 cscreatelist(int, int);
int		 cssetdir(int, int);
int		 csindex(int, int);
int		 csassign(int, int);

/* extend.c X */
int		 insert(int, int);
int		 bindtokey(int, int);
int		 localbind(int, int);
int		 redefine_key(int, int);
int		 unbindtokey(int, int);
int		 localunbind(int, int);
int		 extend(int, int);
int		 evalexpr(int, int);
int		 evalbuffer(int, int);
int		 evalfile(int, int);
int		 load(FILE *, const char *);
void		 loadreport(void);
int		 excline(char *, int, int);
char		*skipwhite(char *);

/* help.c X */
#ifdef ENABLE_HELP
extern const char	*hlp;
extern int		 helpsh;
int		 helptoggle(int, int);
void		 helpstartup(void);
int		 desckey(int, int);
int		 describekey(int, int);
int		 whereiscmd(int, int);
void		 whereis(PF, char *, size_t);
int		 wallchart(int, int);
int		 help_help(int, int);
int		 apropos_command(int, int);
int		 quickhelp(int, int);
void		 quickresize(void);
int		 tutorial(int, int);
#else
#define helpstartup()		do {} while (0)
#define quickresize()		do {} while (0)
#endif

/* paragraph.c X */
int		 gotobop(int, int);
int		 gotoeop(int, int);
int		 fillpara(int, int);
int		 bufcols(const char *, int);
int		 fillto(struct line *, const char *, int);
int		 blankline(const struct line *);
int		 fillregion(int, int);
int		 forwsentence(int, int);
int		 backsentence(int, int);
int		 killsentence(int, int);
int		 backkillsentence(int, int);
int		 killpara(int, int);
int		 fillword(int, int);
int		 setfillcol(int, int);
int		 markpara(int, int);
int		 transposepara(int, int);
int		 sentencespace(int, int);

/* word.c X */
int		 backword(int, int);
int		 forwword(int, int);
int		 upperword(int, int);
int		 lowerword(int, int);
int		 capword(int, int);
int		 delfword(int, int);
int		 delbword(int, int);
int		 inword(void);
int		 transposeword(int, int);

/* region.c X */
int		 regionlines(int (*)(int, int));
int		 indentrigidly(int, int);
int		 linesregion(struct region *);
void		 savepos(struct regionpos *);
void		 restorepos(const struct regionpos *);
int		 editable(void);
int		 sortlines(int, int);
int		 reverseregion(int, int);
int		 deldupelines(int, int);
int		 tabify(int, int);
int		 untabify(int, int);
int		 deltrailws(int, int);
int		 transposelines(int, int);
int		 killregion(int, int);
int		 delselmode(int, int);
int		 delsel(PF, int, int);
void		 delsel_add(PF, int);

#ifdef ENABLE_IDO
/* ido.c */
extern int	 ido_mode;
int		 idomode(int, int);
int		 ido_start(int, char *);
void		 ido_stop(void);
int		 ido_match(const char *);
const char	*ido_selected(void);
int		 ido_nmatch(void);
const char	*ido_matchname(int);
int		 ido_rotated(void);
void		 ido_rotate(int);
int		 ido_common(const char *, char *, size_t);
void		 ido_list(char *, size_t);
const char	*ido_dir(void);
int		 ido_enter(const char *);
int		 ido_updir(void);
int		 ido_slash(char *);
#endif /* ENABLE_IDO */
int		 copyregion(int, int);
int		 lowerregion(int, int);
int		 upperregion(int, int);
int		 prefixregion(int, int);
int		 setprefix(int, int);
int		 region_get_data(struct region *, char *, int);
void		 region_put_data(const char *, int);
char		*regiontext(int *);
int		 markbuffer(int, int);
int		 piperegion(int, int);
int		 shellcommand(int, int);
int		 shellprompt(int, const char *);
int		 pipeio(const char *, const char * const, char * const[],
		     char * const, int, struct buffer *);

/* search.c X */
int		 forwsearch(int, int);
int		 backsearch(int, int);
int		 searchagain(int, int);
int		 forwisearch(int, int);
int		 backisearch(int, int);
int		 queryrepl(int, int);
int		 forwsrch(void);
int		 backsrch(void);
int		 readpattern(const char *, char *);
int		 readrepl(const char *, const char *, char *, char *, char *,
		     char *);
int		 zapuptochar(int, int);
int		 zaptochar(int, int);
int		 zap(int, int);

/* spawn.c X */
int		 spawncli(int, int);
#define RUN_STDERR	0x01	/* runopen() passes on errors too */
#define RUN_GROUP	0x02	/* in a process group of its own */
#define RUN_TRUSTED	0x04	/* not the user's command: also with -S */
FILE		*runopen(const char *, char *const [], pid_t *, int);
FILE		*runopenin(const char *, char *const [], pid_t *, int, int);
int		 runclose(FILE *, pid_t);
int		 runbuf(const char *, char *const [], struct buffer *);

/* ttykbd.c X */
void		 ttykeymapinit(void);
const char	*ttykeyname(const KCHAR *, int, int *);
void		 ttykeymaptidy(void);

/* match.c X */
int		 showmatch(int, int);

/* version.c X */
int		 showversion(int, int);

/* macro.c X */
int		 definemacro(int, int);
int		 finishmacro(int, int);
int		 executemacro(int, int);
int		 endorexecmacro(int, int);
int		 applymacro(int, int);

/* modes.c X */
int		 indentmode(int, int);
int		 buf_hasmode(struct buffer *, const char *);
int		 fillmode(int, int);
int		 wrapmode(int, int);
int		 wordwrap(int, int);
int		 visuallinemode(int, int);

/* visual.c */
int		 visbol(int, int);
int		 viseol(int, int);
int		 viskill(int, int);
int		 visforw(int, int);
int		 visback(int, int);
PF		 visualremap(PF);
int		 linummode(int, int);
int		 changemode(int, int, char *);
struct maps_s	*buf_major(struct buffer *);
void		 modetabw(int);
void		 modeflag(int, int);
void		 modefillcol(int);
int		 notabmode(int, int);
int		 overwrite_mode(int, int);
int		 set_default_mode(int,int);

/* autorevert.c X */
#ifdef ENABLE_AUTOREVERT
int		 autorevertmode(int, int);
int		 setautorevertint(int, int);
int		 tailmode(int, int);
int		 autorevert_wait(void);
int		 autorevert_check(void);
#else
#define autorevert_wait()	0
#define autorevert_check()	FALSE
#endif

#ifdef REGEX
/* re_search.c X */
int		 re_forwsearch(int, int);
int		 re_backsearch(int, int);
int		 re_searchagain(int, int);
int		 re_queryrepl(int, int);
int		 re_repl(int, int);
int		 replstr(int, int);
int		 setcasefold(int, int);
int		 delmatchlines(int, int);
int		 delnonmatchlines(int, int);
int		 cntmatchlines(int, int);
int		 cntnonmatchlines(int, int);
#endif	/* REGEX */

/* undo.c X */
void		 free_undo_record(struct undo_rec *);
int		 undo_dump(int, int);
int		 undo_enabled(void);
int		 undo_enable(int, int);
int		 undo_add_boundary(int, int);
void		 undo_add_modified(void);
int		 undo_add_insert(struct line *, int, int);
int		 undo_add_delete(struct line *, int, int, int);
int		 undo_boundary_enable(int, int);
int		 undo_add_change(struct line *, int, int);
int		 undo(int, int);

/* autoexec.c X */
int		 auto_execute(int, int);
PF		*find_autoexec(const char *, int *);
#define AUTO_NAMED	0x01	/* a built-in pattern set the major mode */
#define AUTO_USER	0x02	/* one of the user's did */
int		 add_autoexec(const char *, const char *);
void		 content_execute(int);

/* cmode.c X */
int		 cmode(int, int);
int		 cxxmode(int, int);
int		 cc_brace(int, int);
int		 cc_char(int, int);
int		 cc_tab(int, int);
int		 cc_indent(int, int);
int		 cc_lfindent(int, int);

/* grep.c X */
/* the lines compile_mode() puts before the output: cd, command, blank */
#define COMPILE_HEAD	3
#define COMPILE_JOBS	4	/* commands running at once */
#ifdef ENABLE_COMPILE_GREP
int		 next_error(int, int);
int		 previous_error(int, int);
void		 next_error_buf(struct buffer *);
int		 globalwd(void);
int		 globalwdtoggle(int, int);
int		 compile(int, int);
int		 compile_span(const struct line *, int *, int *, int *);
int		 compile_fds(struct pollfd *);
int		 compile_output(void);
void		 compile_kill(struct buffer *);
void		 compile_killall(void);
#else
static inline int globalwd(void) { return FALSE; }
static inline int compile_fds(struct pollfd *pfd) { return 0; }
static inline int compile_output(void) { return FALSE; }
static inline void compile_kill(struct buffer *bp) { }
static inline void compile_killall(void) { }
#endif
int		 compile_command(int, const char *, const char *);
int		 compile_prompt(int, const char *);
int		 compile_run(const char *, const char *, const char *);

/* vc.c X */
#ifdef ENABLE_VC
void		 vcstate(struct buffer *);
#else
static inline void vcstate(struct buffer *bp) { }
#endif

/* bell.c */
void		 bellinit(void);
int		 toggleaudiblebell(int, int);
int		 togglevisiblebell(int, int);
int		 dobeep_num(const char *, int);
int		 dobeep_msgs(const char *, const char *);
int		 dobeep_msg(const char *);
void		 dobeep(void);

/* interpreter.c */
int		 foundparen(char *, int, int);
void		 cleanup(void);

/*
 * Externals.
 */
extern struct buffer	*bheadp;
extern struct buffer	*curbp;
extern struct mgwin	*curwp;
extern struct mgwin	*wheadp;
extern struct vhead	 varhead;
extern int		 thisflag;
extern int		 lastflag;
extern int		 curgoal;
extern int		 startrow;
extern int		 startcol;
extern int		 epresf;
extern int		 sgarbf;
extern int		 nrow;
extern int		 ncol;
extern int		 ttrow;
extern int		 ttcol;
extern int		 tttop;
extern int		 ttbot;
extern int		 tthue;
extern int		 defb_nmodes;
extern int		 defb_flag;
extern int		 defb_tabw;
extern int		 defb_fillcol;
extern int		 doaudiblebell;
extern int		 dovisiblebell;
extern int		 dblspace;
extern int		 allbro;
extern int		 utf8_mode;
extern int		 batch;
extern int		 secure;
extern int		 singlefile;
int		 secure_denied(void);
void		 secure_allow(const char *);
int		 secure_allowed(const char *);
extern int		 inrc;
extern char	 	 cinfo[];
extern char		*keystrings[];
extern char		 pat[NPAT];
extern char		 prompt[];
extern int		 tceeol;
extern int		 tcinsl;
extern int		 tcdell;
extern int		 rptcount;	/* successive invocation count */

/*
 * Extensions.
 */
extern int		 shownlprompt;
int			 togglenewlineprompt(int, int);
