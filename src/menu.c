/* This file is in the public domain. */

/*
 * The menu bar.  F10 and M-` open it over the top row of the screen:
 * the arrow keys, or the keys that move dot, go between the menus and
 * their items, RET runs the item, and the letter underlined in a
 * title or an item picks it.  C-g, F10 or ESC ESC close the menu.
 * menu-bar-mode keeps the bar on the top row, where the mouse opens
 * it.  The key shown for an item is the one it is bound to now, and
 * the echo line says what the selected item does.  The major mode of
 * the buffer can add a menu of its own, before Help.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "def.h"
#include "kbd.h"
#include "funmap.h"
#include "macro.h"

#define MENU_ITEMS	16	/* most items of a menu */
#define MENU_KEYSZ	24	/* room for the key of an item */

/*
 * An & in a label is before its hot letter.  An item without a
 * command is a line across the menu, and one whose command is not
 * built in is left out.  The hint is for the echo line.
 */
struct item {
	const char	*label;
	const char	*cmd;
	const char	*hint;
};

struct menu {
	const char	*title;
	const char	*mode;		/* the major mode it is for, or NULL */
	struct item	 item[MENU_ITEMS];
};

static int
linum_on(void)
{
	return (buf_hasmode(curbp, "linum"));
}

static int
bar_on(void)
{
	return (wtoprow != 0);
}

/* The commands that turn something on and off, which get a mark. */
static const struct {
	const char	*cmd;
	int		(*on)(void);
} toggles[] = {
	{ "display-line-numbers-mode", linum_on },
	{ "font-lock-mode", fontlocked },
	{ "menu-bar-mode", bar_on },
};

#define LINE	{ "-", NULL, NULL }

static const struct menu menus[] = {
	{ "&File", NULL, {
		{ "&Open...", "find-file", "Open a file, or start a new one" },
		{ "Open &Directory...", "dired",
		    "List a directory, to work on its files" },
		{ "&Insert File...", "insert-file",
		    "Insert a file at the cursor" },
		LINE,
		{ "&Save", "save-buffer", "Save the buffer to its file" },
		{ "Save &As...", "write-file",
		    "Save the buffer to another file" },
		{ "Save A&ll", "save-some-buffers",
		    "Save every changed buffer, asking for each" },
		{ "&Revert", "revert-buffer",
		    "Read the file again, dropping the changes" },
		LINE,
		{ "&Close", "kill-buffer", "Close a buffer" },
		{ "E&xit", "save-buffers-kill-emacs",
		    "Offer to save the buffers, then leave" },
	} },
	{ "&Edit", NULL, {
		{ "&Undo", "undo", "Take back the last change" },
		LINE,
		{ "Cu&t", "kill-region",
		    "Cut the text between mark and cursor" },
		{ "&Copy", "copy-region-as-kill",
		    "Copy the text between mark and cursor" },
		{ "&Paste", "yank", "Insert the text last cut or copied" },
		{ "Select &All", "mark-whole-buffer", "Mark the whole buffer" },
		LINE,
		{ "Cut &Rectangle", "kill-rectangle",
		    "Cut the columns between mark and cursor" },
		{ "Copy R&ectangle", "copy-rectangle-as-kill",
		    "Copy the columns between mark and cursor" },
		{ "Paste Rectan&gle", "yank-rectangle",
		    "Insert the rectangle last cut or copied" },
		LINE,
		{ "Co&mment", "comment-dwim",
		    "Comment the region out or in, or start a comment" },
		{ "&Fill Paragraph", "fill-paragraph",
		    "Wrap the paragraph at the fill column" },
	} },
	{ "&Search", NULL, {
		{ "&Find...", "isearch-forward", "Search forward as you type" },
		{ "Find &Backward...", "isearch-backward",
		    "Search backward as you type" },
		{ "&Replace...", "query-replace",
		    "Replace text, asking at each match" },
		LINE,
		{ "&Go to Line...", "goto-line", "Go to a line by its number" },
		{ "Find &Tag...", "find-tag",
		    "Go to where a name is defined, from the tags file" },
		LINE,
		{ "Gre&p...", "grep", "Run grep and list the matches" },
		{ "&Next Error", "next-error",
		    "Go to the next match or compile error" },
	} },
	{ "&View", NULL, {
		{ "&Buffer List", "list-buffers", "List the buffers" },
		LINE,
		{ "&Split Window", "split-window-below",
		    "Split the window in two, one above the other" },
		{ "Split Side by Si&de", "split-window-right",
		    "Split the window in two, side by side" },
		{ "&One Window", "delete-other-windows",
		    "Close every window but this one" },
		{ "O&ther Window", "other-window", "Go to the next window" },
		LINE,
		{ "&Line Numbers", "display-line-numbers-mode",
		    "Number the lines of this buffer" },
		{ "Syntax &Colors", "font-lock-mode",
		    "Color the text by its syntax" },
		{ "&Menu Bar", "menu-bar-mode",
		    "Keep the menu bar on the top row" },
	} },
	{ "&Tools", NULL, {
		{ "&Compile...", "compile",
		    "Run a build command and list its errors" },
		{ "&Shell Command...", "shell-command",
		    "Run a shell command and show what it prints" },
		LINE,
		{ "&Diff", "vc-diff",
		    "Show how the file differs from its last commit" },
		{ "&Log", "vc-print-log", "Show the commits of the file" },
		{ "&Annotate", "vc-annotate",
		    "Show the commit behind each line" },
		{ "Commit, &Next Action", "vc-next-action",
		    "Register the file, or commit its changes" },
		LINE,
		{ "Project &Find File...", "project-find-file",
		    "Open a file of the project" },
		{ "Project &Grep...", "project-find-regexp",
		    "Search the files of the project" },
		{ "Cscope Find S&ymbol...", "cscope-find-this-symbol",
		    "List the uses of a symbol" },
		LINE,
		{ "&Record Macro", "start-kbd-macro",
		    "Start recording the keys you type" },
		{ "S&top Recording", "end-kbd-macro", "Stop recording" },
		{ "&Play Macro", "call-last-kbd-macro",
		    "Type the recorded keys again" },
	} },
	{ "&Markdown", "markdown", {
		{ "&Next Heading", "markdown-next-heading",
		    "Go to the next heading" },
		{ "&Previous Heading", "markdown-previous-heading",
		    "Go to the previous heading" },
		{ "&Outline", "markdown-outline",
		    "List the headings, to jump to one" },
		LINE,
		{ "&Fold Section", "markdown-toggle-fold",
		    "Hide the section under its heading, or show it" },
		{ "Fold &All", "markdown-fold-all",
		    "Hide every section, or show them all" },
		LINE,
		{ "New List &Item", "markdown-insert-list-item",
		    "Start a new item in the list" },
		{ "&Tick Task", "markdown-toggle-checkbox",
		    "Tick the task on this line, or untick it" },
		{ "Align Ta&ble, Fill", "markdown-fill-paragraph",
		    "Align the table at the cursor, or fill the paragraph" },
	} },
	{ "&Go", "go", {
		{ "&Format", "go-fmt", "Run gofmt on the buffer" },
		LINE,
		{ "&Build", "go-build", "Run go build and list its errors" },
		{ "&Vet", "go-vet", "Run go vet and list what it finds" },
		{ "&Test", "go-test", "Run go test and list the failures" },
		{ "&Run", "go-run", "Run the program" },
	} },
	{ "&Nroff", "nroff", {
		{ "Pre&view", "nroff-view", "Show the formatted manual page" },
		LINE,
		{ "&Next Section", "nroff-next-section",
		    "Go to the next section heading" },
		{ "&Previous Section", "nroff-previous-section",
		    "Go to the previous section heading" },
		{ "Next &Text Line", "nroff-forward-text-line",
		    "Go to the next line of text, past the requests" },
		{ "Previous Text &Line", "nroff-backward-text-line",
		    "Go to the previous line of text" },
		{ "&Count Text Lines", "nroff-count-text-lines",
		    "Count the lines of text in the region" },
	} },
	{ "&Org", "org", {
		{ "&Fold Section", "org-cycle",
		    "Hide the section under its heading, or show it" },
		{ "Fold &All", "org-global-cycle",
		    "Hide every section, or show them all" },
		LINE,
		{ "&Next Heading", "org-next-visible-heading",
		    "Go to the next heading" },
		{ "&Previous Heading", "org-previous-visible-heading",
		    "Go to the previous heading" },
		{ "&Go to Heading...", "org-goto",
		    "List the headings, to jump to one" },
		LINE,
		{ "New &Heading or Item", "org-meta-return",
		    "Start a new heading, or a new item in a list" },
		{ "&TODO, DONE", "org-todo",
		    "Step the heading through TODO and DONE" },
		{ "Tick &Check Box", "org-ctrl-c-ctrl-c",
		    "Tick the check box on this line, or untick it" },
		{ "P&romote", "org-do-promote", "Move the heading up a level" },
		{ "&Demote", "org-do-demote", "Move the heading down a level" },
		{ "Move Subtree &Up", "org-move-subtree-up",
		    "Move the heading and all under it past the one before" },
		{ "Move Subtree Do&wn", "org-move-subtree-down",
		    "Move the heading and all under it past the one after" },
	} },
	{ "He&xl", "hexl", {
		{ "&Go to Address...", "hexl-goto-hex-address",
		    "Go to the byte at an address, given in hex" },
		{ "&Hex or Text", "hexl-toggle-column",
		    "Go between the hex digits of a byte and its character" },
		LINE,
		{ "&Leave Hexl Mode", "hexl-mode-exit",
		    "Back to the text of the buffer" },
	} },
	{ "&Rst", "rst", {
		{ "&Next Section", "rst-forward-section",
		    "Go to the next section title" },
		{ "&Previous Section", "rst-backward-section",
		    "Go to the previous section title" },
		{ "&Contents", "rst-toc", "List the titles, to jump to one" },
		LINE,
		{ "&Adjust Title", "rst-adjust",
		    "Make the row under the title as long as the title" },
	} },
	{ "&Git", "git-commit", {
		{ "&Commit", "git-commit-finish",
		    "Save the message and commit" },
		{ "C&ancel", "git-commit-cancel", "Give the commit up" },
		LINE,
		{ "&Sign Off", "git-commit-signoff",
		    "Add your Signed-off-by line" },
		{ "Ac&ked-by", "git-commit-ack", "Add your Acked-by line" },
		{ "&Reviewed-by", "git-commit-review",
		    "Add your Reviewed-by line" },
		{ "&Tested-by", "git-commit-test", "Add your Tested-by line" },
		{ "Show &Diff", "git-commit-show-diff",
		    "Show the changes being committed" },
	} },
	{ "&Help", NULL, {
		{ "&Tutorial", "tutorial", "Learn the editor by doing" },
		{ "Describe &Key...", "describe-key", "Say what a key does" },
		{ "&Apropos...", "apropos",
		    "List the commands that match a word" },
		{ "Key &Bindings", "describe-bindings",
		    "List every key and its command" },
		{ "&Version", "version", "Show the version" },
	} },
};

#define NMENU	((int)NELEMS(menus))

/* The menus on the bar for the current buffer, see menu_bar(). */
static const struct menu	*bar[NMENU];
static int	 nbar;

/* The items of the open menu that are shown, in rows from the top. */
static struct shown {
	const struct item	*it;
	PF	 fun;
	int		(*on)(void);	/* for an item with a mark */
	char	 key[MENU_KEYSZ];
} shown[MENU_ITEMS];

static int	 menu_up;	/* a menu is open */
static int	 msel, isel;	/* the open menu, and its selected item */
static int	 nshown;
static int	 mcol, mwidth;	/* where the open menu is drawn */
static int	 mtick;		/* it has room for the marks of its items */
static int	 mclick;	/* the mouse picked the selected item */

/* Put the menus for the major mode of the current buffer on the bar. */
static void
menu_bar(void)
{
	const char	*mode = buf_major(curbp)->p_name;
	int	 i;

	for (i = nbar = 0; i < NMENU; i++)
		if (menus[i].mode == NULL || strcmp(menus[i].mode, mode) == 0)
			bar[nbar++] = &menus[i];
}

/* The hot letter of a label, in lower case, or 0. */
static int
menu_hot(const char *label)
{
	const char	*p = strchr(label, '&');

	return (p != NULL ? tolower((unsigned char)p[1]) : 0);
}

/* The columns a label takes; its & takes none. */
static int
menu_cols(const char *label)
{
	return (strlen(label) - (strchr(label, '&') != NULL));
}

/* The column on the bar where the title of menu m starts. */
static int
menu_titlecol(int m)
{
	int	 col = 1, i;

	for (i = 0; i < m; i++)
		col += menu_cols(bar[i]->title) + 2;
	return (col);
}

/* Draw the string s at row and col, and return the column after. */
static int
menu_puts(int row, int col, const char *s, int rev)
{
	return (vtover(row, col, s, strlen(s), rev, SYN_NONE));
}

/*
 * Draw a label at row and col, its hot letter underlined, and
 * return the column after it.
 */
static int
menu_label(int row, int col, const char *label, int rev)
{
	const char	*p = strchr(label, '&');

	if (p == NULL)
		return (menu_puts(row, col, label, rev));
	col = vtover(row, col, label, p - label, rev, SYN_NONE);
	col = vtover(row, col, p + 1, 1, rev, SYN_ULINE);
	return (menu_puts(row, col, p + 2, rev));
}

/* Draw n columns of the string s, which is one column wide. */
static int
menu_fill(int row, int col, const char *s, int n, int rev)
{
	while (n-- > 0)
		col = menu_puts(row, col, s, rev);
	return (col);
}

/*
 * Make the list of the items shown in menu m, with the key each is
 * on in the current buffer, and decide where the menu goes.
 */
static void
menu_select(int m)
{
	const struct item	*it;
	struct shown	*sp;
#ifdef ENABLE_HELP
	char	*p;
#endif
	int	 i, j, kw = 0, lw = 0, w;

	msel = m;
	mtick = nshown = 0;
	for (i = 0; i < MENU_ITEMS && bar[m]->item[i].label != NULL; i++) {
		it = &bar[m]->item[i];
		if (it->cmd == NULL) {
			/* no line first, or next to another */
			if (nshown > 0 && shown[nshown - 1].it->cmd != NULL)
				shown[nshown++].it = it;
			continue;
		}
		sp = &shown[nshown];
		if ((sp->fun = name_function(it->cmd)) == NULL)
			continue;
		sp->it = it;
		sp->key[0] = '\0';
#ifdef ENABLE_HELP
		whereis(sp->fun, sp->key, sizeof(sp->key));
		/* the first of its keys will do */
		if ((p = strchr(sp->key, ',')) != NULL)
			*p = '\0';
#endif
		if ((w = menu_cols(it->label)) > lw)
			lw = w;
		if ((w = strlen(sp->key)) > kw)
			kw = w;
		sp->on = NULL;
		for (j = 0; j < (int)NELEMS(toggles); j++)
			if (strcmp(it->cmd, toggles[j].cmd) == 0) {
				sp->on = toggles[j].on;
				mtick = 2;
			}
		nshown++;
	}
	/* nor last */
	if (nshown > 0 && shown[nshown - 1].it->cmd == NULL)
		nshown--;

	mwidth = mtick + lw + (kw > 0 ? kw + 2 : 0) + 4;
	mcol = menu_titlecol(m) - 1;
	if (mcol + mwidth > ncol)
		mcol = ncol > mwidth ? ncol - mwidth : 0;
	isel = 0;
}

/* Select the next item that is not a line, n items on, or back. */
static void
menu_step(int n)
{
	int	 i = isel;

	if (nshown == 0)
		return;
	do
		i = (i + n + nshown) % nshown;
	while (shown[i].it->cmd == NULL && i != isel);
	isel = i;
}

/* The characters of the box around a menu, plain and in UTF-8. */
static const struct glyphs {
	const char	*hbar, *vbar, *tick;
	const char	*tl, *tr, *bl, *br;	/* corners */
	const char	*lt, *rt;		/* ends of a line across */
} glyphs[2] = {
	{ "-", "|", "*", "+", "+", "+", "+", "+", "+" },
	{ "\342\224\200", "\342\224\202", "\342\200\242",
	  "\342\224\214", "\342\224\220", "\342\224\224", "\342\224\230",
	  "\342\224\234", "\342\224\244" },
};

/* Draw a line across the open menu on row, between l and r. */
static void
menu_rule(int row, const struct glyphs *g, const char *l, const char *r)
{
	int	 col = menu_puts(row, mcol, l, TRUE);

	col = menu_fill(row, col, g->hbar, mwidth - 2, TRUE);
	(void)menu_puts(row, col, r, TRUE);
}

/*
 * Draw the bar on the top row, and the open menu under it, over what
 * the windows drew.  Called by update() when they are done.  Returns
 * TRUE when the cursor belongs in the menu, at *rowp and *colp.
 */
int
menu_draw(int *rowp, int *colp)
{
	const struct glyphs	*g = &glyphs[utf8_mode != 0];
	const struct shown	*sp;
	int	 col, i, rev, row;

	/* in menu-bar-mode the windows leave the top row to the bar */
	if (!wtoprow && !menu_up)
		return (FALSE);

	/* an open menu keeps the bar it was opened on */
	if (!menu_up)
		menu_bar();
	col = menu_puts(0, 0, " ", TRUE);
	for (i = 0; i < nbar; i++) {
		rev = !(menu_up && i == msel);
		col = menu_puts(0, col, " ", rev);
		col = menu_label(0, col, bar[i]->title, rev);
		col = menu_puts(0, col, " ", rev);
	}
	(void)menu_fill(0, col, " ", ncol - col, TRUE);
	if (!menu_up)
		return (FALSE);

	/* the items are on the rows from 2 */
	menu_rule(1, g, g->tl, g->tr);
	for (i = 0; i < nshown; i++) {
		sp = &shown[i];
		row = i + 2;
		if (sp->it->cmd == NULL) {
			menu_rule(row, g, g->lt, g->rt);
			continue;
		}
		rev = i != isel;
		col = menu_puts(row, mcol, g->vbar, TRUE);
		col = menu_puts(row, col, " ", rev);
		if (sp->on != NULL && sp->on())
			col = menu_puts(row, col, g->tick, rev);
		col = menu_fill(row, col, " ", mcol + 2 + mtick - col, rev);
		col = menu_label(row, col, sp->it->label, rev);
		col = menu_fill(row, col, " ", mcol + mwidth - 2 -
		    (int)strlen(sp->key) - col, rev);
		col = menu_puts(row, col, sp->key, rev);
		col = menu_puts(row, col, " ", rev);
		(void)menu_puts(row, col, g->vbar, TRUE);
	}
	menu_rule(nshown + 2, g, g->bl, g->br);

	*rowp = isel + 2;
	*colp = mcol + 2 + mtick;
	return (TRUE);
}

/* Have every window drawn again, to take the menu off them. */
static void
menu_redraw(void)
{
	struct mgwin	*wp;

	for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
		wp->w_rflag |= WFFULL | WFMODE;
}

/* The menu whose title on the bar is at col, or -1. */
static int
menu_titleat(int col)
{
	int	 i, at;

	for (i = 0; i < nbar; i++) {
		at = menu_titlecol(i);
		if (col >= at - 1 && col <= at + menu_cols(bar[i]->title))
			return (i);
	}
	return (-1);
}

/*
 * The mouse, when the menu has a use for it: a press on a title
 * opens that menu, one on an item picks it, and one anywhere else
 * closes the menu.  Returns FALSE for a report that is not for the
 * menu.
 */
int
menu_mouse(int press, int button, int row, int col)
{
	int	 i = row - 2, m;

	if (!menu_up && !(wtoprow && row == 0))
		return (FALSE);
	/* not the release, the wheel, or another button than the left */
	if (!press || button != 0)
		return (TRUE);
	if (!menu_up) {
		menu_bar();
		return ((m = menu_titleat(col)) < 0 ? TRUE : menu_run(m));
	}
	if (row == 0 && (m = menu_titleat(col)) >= 0)
		menu_select(m);
	else if (col > mcol && col < mcol + mwidth - 1 && i >= 0 &&
	    i < nshown && shown[i].it->cmd != NULL) {
		isel = i;
		mclick = 1;
	} else
		mclick = -1;
	return (TRUE);
}

/* Pick the title or the item with the hot letter c. */
static int
menu_letter(int c)
{
	int	 i;

	c = tolower(c);
	for (i = 0; i < nshown; i++)
		if (shown[i].it->cmd != NULL &&
		    menu_hot(shown[i].it->label) == c) {
			isel = i;
			return (TRUE);
		}
	for (i = 0; i < nbar; i++)
		if (menu_hot(bar[i]->title) == c)
			menu_select(i);
	return (FALSE);
}

/*
 * Open menu m and let the user go around the menus until an item is
 * picked, which is run, or the menu is closed.  The keys are read
 * through the fundamental map, so the ones that move dot in a buffer
 * move the selection here, wherever they are bound.
 */
int
menu_run(int m)
{
	PF	 fun = NULL, key;
	int	 c;

	menu_bar();
	menu_up = TRUE;
	menu_select(m);
	for (;;) {
		/* say what the item does, then take the cursor back to it */
		if (isel < nshown)
			ewprintf("%s", shown[isel].it->hint);
		menu_redraw();
		update(CMODE);
		mclick = 0;
		c = getkey(FALSE);
		if (c == CCHR('[')) {
			if ((c = getkey(FALSE)) == CCHR('['))
				break;
			ungetkey(c);
			c = CCHR('[');
		}
		key = mbkey(&c);
		if (key == mouseevent)
			(void)mouseevent(FFRAND, 1);
		if (key == ctrlg || key == menu_baropen || mclick < 0)
			break;
		if (key == forwchar)
			menu_select((msel + 1) % nbar);
		else if (key == backchar)
			menu_select((msel + nbar - 1) % nbar);
		else if (key == forwline)
			menu_step(1);
		else if (key == backline)
			menu_step(-1);
		else if (key == enewline || mclick > 0 ||
		    (key == selfinsert && menu_letter(c))) {
			if (isel < nshown)
				fun = shown[isel].fun;
			break;
		}
	}
	menu_up = FALSE;
	menu_redraw();
	eerase();
	if (fun == NULL)
		return (TRUE);
	/* a keyboard macro takes the command, not the way to it */
	if (macrodef && macrocount > 0 && macrocount <= MAXMACRO)
		macro[macrocount - 1].m_funct = fun;
	update(CMODE);
	return (delsel(fun, 0, 1));
}

/* Open the menu bar, on its first menu. */
int
menu_baropen(int f, int n)
{
	if (inmacro)
		return (TRUE);
	return (menu_run(0));
}

/* Keep the menu bar on the top row of the screen, or take it off. */
static int
menu_barmode(int f, int n)
{
	int	 on = (f & FFARG) ? n > 0 : !wtoprow;

	if (!wintop(on))
		return (dobeep_msg("Not enough room for the menu bar"));
	sgarbf = TRUE;
	return (TRUE);
}

void
menu_init(void)
{
	funmap_add(menu_baropen, "menu-bar-open", 0);
	funmap_add(menu_barmode, "menu-bar-mode", 0);
	(void)dobindkey(fundamental_map, "menu-bar-open", "\033`");
}
