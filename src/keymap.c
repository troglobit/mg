/*	$OpenBSD: keymap.c,v 1.61 2023/04/17 09:49:04 op Exp $	*/

/* This file is in the public domain. */

/*
 * Keyboard maps.  This is character set dependent.  The terminal specific
 * parts of building the keymap has been moved to a better place.
 */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "def.h"
#include "kbd.h"

/*
 * initial keymap declarations, deepest first
 */

#ifdef ENABLE_HELP
static PF cHcQ[] = {
	ctrlg,			/* ^G */
	help_help,		/* ^H */
	rescan,			/* ^I */
	rescan,			/* ^J */
	rescan,			/* ^K */
	rescan,			/* ^L */
	rescan,			/* ^M */
	rescan,			/* ^N */
	rescan,			/* ^O */
	rescan,			/* ^P */
	quickhelp,		/* ^Q */
};

static PF cHa[] = {
	apropos_command,	/* a */
	wallchart,		/* b */
	desckey,		/* c */
	rescan,			/* d */
	rescan,			/* e */
	rescan,			/* f */
	rescan,			/* g */
	rescan,			/* h */
	rescan,			/* i */
	rescan,			/* j */
	describekey,		/* k */
	rescan,			/* l */
	rescan,			/* m */
	rescan,			/* n */
	rescan,			/* o */
	rescan,			/* p */
	quickhelp,		/* q */
	rescan,			/* r */
	rescan,			/* s */
	tutorial,		/* t */
	rescan,			/* u */
	rescan,			/* v */
	whereiscmd,		/* w */
};

struct KEYMAPE (2) helpmap = {
	2,
	2,
	rescan,
	{
		{
			CCHR('G'), CCHR('Q'), cHcQ, NULL
		},
		{
			'a', 'w', cHa, NULL
		}
	}
};
#endif /* ENABLE_HELP */

#ifdef CSCOPE
static PF cCsc[] = {
	cssetdir,		/* a */
	rescan,			/* b */
	cscallerfuncs,		/* c */
	csdefinition,		/* d */
	csegrep,		/* e */
	csfindfile,		/* f */
	rescan,			/* g */
	rescan,			/* h */
	csfindinc,		/* i */
	rescan,			/* j */
	rescan,			/* k */
	csfuncalled,		/* l */
	rescan,			/* m */
	csnextmatch,		/* n */
	rescan,			/* o */
	csprevmatch,		/* p */
	rescan,			/* q */
	rescan, 		/* r */
	cssymbol,		/* s */
	csfindtext,		/* t */
	poptag			/* u */
};

static PF cCseq[] = {
	csassign		/* = */
};

static PF cCsI[] = {
	csindex			/* I */
};

static struct KEYMAPE (3) cCsmap = {
	3,
	3,
	rescan,
	{
		{
			'=', '=', cCseq, NULL
		},
		{
			'I', 'I', cCsI, NULL
		},
		{
			'a', 'u', cCsc, NULL
		}
	}
};

static PF cCs[] = {
	NULL			/* s */
};
#endif /* CSCOPE */

/* C-c, extended by project_init() */
static struct KEYMAPE (2) ccmap = {
#ifdef CSCOPE
	2,
#else
	1,
#endif
	2,
	rescan,
	{
		{
			CCHR('@'), CCHR('@'), (PF[]){ rescan }, NULL
		},
#ifdef CSCOPE
		{
			's', 's', cCs, (KEYMAP *) & cCsmap
		}
#endif
	}
};

static PF cXrEw[] = {
	copyrect		/* w */
};
static PF cXrE[] = {
	NULL			/* ESC, the prefix itself */
};
static struct KEYMAPE (1) cXrEmap = {
	1,
	1,
	rescan,
	{
		{
			'w', 'w', cXrEw, NULL
		}
	}
};
static PF cXrspc[] = {
	pointtoreg		/* SPC */
};
static PF cXrc[] = {
	clearrect,		/* c */
	delrect			/* d */
};
static PF cXri[] = {
	insertreg,		/* i */
	jumptoreg,		/* j */
	killrect		/* k */
};
static PF cXro[] = {
	openrect		/* o */
};
static PF cXrs[] = {
	copytoreg,		/* s */
	stringrect		/* t */
};
static PF cXry[] = {
	yankrect		/* y */
};
static struct KEYMAPE (7) cXrmap = {
	7,
	7,
	rescan,
	{
		{
			CCHR('['), CCHR('['), cXrE, (KEYMAP *) & cXrEmap
		},
		{
			' ', ' ', cXrspc, NULL
		},
		{
			'c', 'd', cXrc, NULL
		},
		{
			'i', 'k', cXri, NULL
		},
		{
			'o', 'o', cXro, NULL
		},
		{
			's', 't', cXrs, NULL
		},
		{
			'y', 'y', cXry, NULL
		}
	}
};

static PF cXspc[] = {
	rectmode		/* SPC */
};

static PF cX4cF[] = {
	poptofile,		/* ^f */
	ctrlg			/* ^g */
};
static PF cX4dot[] = {
#ifdef ENABLE_CTAGS
	findtagother		/* . */
#else
	rescan			/* . */
#endif
};
static PF cX4b[] = {
	poptobuffer,		/* b */
	rescan,			/* c */
	rescan,			/* d */
	rescan,			/* e */
	poptofile		/* f */
};
static struct KEYMAPE (3) cX4map = {
	3,
	3,
	rescan,
	{
		{
			CCHR('F'), CCHR('G'), cX4cF, NULL
		},
		{
			'.', '.', cX4dot, NULL
		},
		{
			'b', 'f', cX4b, NULL
		}
	}
};

static PF cXcB[] = {
	listbuffers,		/* ^B */
	quit,			/* ^C */
	rescan,			/* ^D */
	rescan,			/* ^E */
	filevisit,		/* ^F */
	ctrlg			/* ^G */
};

static PF cXcI[] = {
	indentrigidly,		/* ^I */
#ifdef ENABLE_DIRED
	dired_jump,		/* ^J */
#else
	rescan,			/* ^J */
#endif
	rescan,			/* ^K */
	lowerregion,		/* ^L */
	rescan,			/* ^M */
	rescan,			/* ^N */
	deblank,		/* ^O */
	rescan,			/* ^P */
	togglereadonly,		/* ^Q */
	filevisitro,		/* ^R */
	filesave,		/* ^S */
	transposelines,		/* ^T */
	upperregion,		/* ^U */
	filevisitalt,		/* ^V */
	filewrite,		/* ^W */
	swapmark		/* ^X */
};

static PF cXlp[] = {
	definemacro,		/* ( */
	finishmacro,		/* ) */
	rescan,			/* * */
	balancewind		/* + */
};

static PF cX0[] = {
	delwind,		/* 0 */
	onlywind,		/* 1 */
	splitwind,		/* 2 */
	splitwindh,		/* 3 */
	NULL			/* 4 */
};

static PF cXsemi[] = {
#ifdef ENABLE_SYNTAX
	setcommentcol		/* ; */
#else
	rescan			/* ; */
#endif
};

static PF cXeq[] = {
	showcpos		/* = */
};

static PF cXcar[] = {
	enlargewind,		/* ^ */
	rescan,			/* _ */
#ifdef ENABLE_COMPILE_GREP
	next_error,		/* ` */
#else
	rescan,			/* ` */
#endif
	rescan,			/* a */
	usebuffer,		/* b */
	rescan,			/* c */
	rescan,			/* d */
	executemacro,		/* e */
	setfillcol,		/* f */
	gotoline,		/* g */
	markbuffer,		/* h */
	fileinsert,		/* i */
	rescan,			/* j */
	killbuffer_cmd,		/* k */
	rescan,			/* l */
	rescan,			/* m */
	nextwind,		/* n */
	nextwind,		/* o */
	prevwind,		/* p */
	rescan,			/* q */
	NULL,			/* r, the C-x r prefix */
	savebuffers,		/* s */
	rescan,			/* t */
	undo,			/* u */
	rescan,			/* v */
	rescan,			/* w */
	rescan,			/* x */
	rescan,			/* y */
	rescan,			/* z */
	shrinkwindh,		/* { */
	rescan,			/* | */
	enlargewindh,		/* } */
	rescan,			/* ~ */
	backkillsentence	/* DEL */
};

struct KEYMAPE (8) cXmap = {
	8,
	8,
	rescan,
	{
		{
			CCHR('B'), CCHR('G'), cXcB, NULL
		},
		{
			CCHR('I'), CCHR('X'), cXcI, NULL
		},
		{
			' ', ' ', cXspc, NULL
		},
		{
			'(', '+', cXlp, NULL
		},
		{
			'0', '4', cX0, (KEYMAP *) & cX4map
		},
		{
			';', ';', cXsemi, NULL
		},
		{
			'=', '=', cXeq, NULL
		},
		{
			'^', CCHR('?'), cXcar, (KEYMAP *) & cXrmap
		}
	}
};

static PF metacG[] = {
	ctrlg			/* ^G */
};

static PF metacV[] = {
	pagenext		/* ^V */
};

static PF metaspex[] = {
	justone,		/* space */
	shellcommand		/* ! */
};

static PF metapct[] = {
	queryrepl		/* % */
};

static PF metami[] = {
#ifdef ENABLE_CTAGS
	poptag,                 /* * */
#else
	rescan,                 /* * */
#endif
	rescan,                 /* + */
#ifdef ENABLE_CTAGS
	poptag,                 /* , */
#else
	rescan,                 /* , */
#endif
	negative_argument,	/* - */
#ifdef ENABLE_CTAGS
	findtag,		/* . */
#else
	rescan,                 /* . */
#endif
	dabbrev,		/* / */
	digit_argument,		/* 0 */
	digit_argument,		/* 1 */
	digit_argument,		/* 2 */
	digit_argument,		/* 3 */
	digit_argument,		/* 4 */
	digit_argument,		/* 5 */
	digit_argument,		/* 6 */
	digit_argument,		/* 7 */
	digit_argument,		/* 8 */
	digit_argument,		/* 9 */
	rescan,			/* : */
#ifdef ENABLE_SYNTAX
	commentdwim,		/* ; */
#else
	rescan,			/* ; */
#endif
	gotobob,		/* < */
	rescan,			/* = */
	gotoeob			/* > */
};

static PF metasqf[] = {
	NULL,			/* [ */
	delwhite,		/* \ */
	rescan,			/* ] */
	joinline,		/* ^ */
	rescan,			/* _ */
	rescan,			/* ` */
	backsentence,		/* a */
	backword,		/* b */
	capword,		/* c */
	delfword,		/* d */
	forwsentence,		/* e */
	forwword,		/* f */
	rescan,			/* g */
	markpara,		/* h */
	rescan,			/* i */
	rescan,			/* j */
	killsentence		/* k */
};

static PF metal[] = {
	lowerword,		/* l */
	backtoindent,		/* m */
	nexthist,		/* n */
	rescan,			/* o */
	prevhist,		/* p */
	fillpara,		/* q */
	movetowinlinetb,	/* r */
	forwsearch,		/* s */
	transposeword,		/* t */
	upperword,		/* u */
	backpage,		/* v */
	copyregion,		/* w */
	extend,			/* x */
	rescan,			/* y */
	zaptochar,		/* z */
	gotobop,		/* { */
	piperegion,		/* | */
	gotoeop			/* } */
};

static PF metasqlZ[] = {
	rescan			/* Z */
};

static PF metatilde[] = {
	notmodified,		/* ~ */
	delbword		/* DEL */
};

struct KEYMAPE (1) metasqlmap = {
	1,
	1,
	rescan,
	{
		{
			'Z', 'Z', metasqlZ, NULL
		}
	}
};

struct KEYMAPE (8) metamap = {
	8,
	8,
	rescan,
	{
		{
			CCHR('G'), CCHR('G'), metacG, NULL
		},
		{
			CCHR('V'), CCHR('V'), metacV, NULL
		},
		{
			' ', '!', metaspex, NULL
		},
		{
			'%', '%', metapct, NULL
		},
		{
			'*', '>', metami, NULL
		},
		{
			'[', 'k', metasqf, (KEYMAP *) &metasqlmap
		},
		{
			'l', '}', metal, NULL
		},
		{
			'~', CCHR('?'), metatilde, NULL
		}
	}
};

static PF fund_at[] = {
	setmark,		/* ^@ */
	gotobol,		/* ^A */
	backchar,		/* ^B */
	NULL,			/* ^C */
	forwdel,		/* ^D */
	gotoeol,		/* ^E */
	forwchar,		/* ^F */
	ctrlg,			/* ^G */
};

static PF fund_h[] = {
	HELP_KEY,		/* ^H */
};


/* ^I is selfinsert */
static PF fund_CJ[] = {
	lfindent,		/* ^J */
	killline,		/* ^K */
	recentertb,		/* ^L */
	enewline,		/* ^M */
	forwline,		/* ^N */
	openline,		/* ^O */
	backline,		/* ^P */
	quote,			/* ^Q */
	backisearch,		/* ^R */
	forwisearch,		/* ^S */
	twiddle,		/* ^T */
	universal_argument,	/* ^U */
	forwpage,		/* ^V */
	killregion,		/* ^W */
	NULL,			/* ^X */
	yank,			/* ^Y */
	spawncli		/* ^Z */
};

static PF fund_esc[] = {
	NULL,			/* esc */
	rescan,			/* ^\ selfinsert is default on fundamental */
	rescan,			/* ^] */
	rescan,			/* ^^ */
	undo			/* ^_ */
};

static PF fund_del[] = {
	backdel			/* DEL */
};

static PF fund_cb[] = {
	showmatch		/* ) ] }  */
};

static struct KEYMAPE (8) fundmap = {
	8,
	8,
	selfinsert,
	{
		{
			CCHR('@'), CCHR('G'), fund_at, (KEYMAP *) & ccmap
		},
		{
			CCHR('H'), CCHR('H'), fund_h, HELP_PREFIX
		},
		{
			CCHR('J'), CCHR('Z'), fund_CJ, (KEYMAP *) & cXmap
		},
		{
			CCHR('['), CCHR('_'), fund_esc, (KEYMAP *) & metamap
		},
		{
			')', ')', fund_cb, NULL
		},
		{
			']', ']', fund_cb, NULL
		},
		{
			'}', '}', fund_cb, NULL
		},
		{
			CCHR('?'), CCHR('?'), fund_del, NULL
		},
	}
};

static PF fill_sp[] = {
	fillword		/* ' ' */
};

static struct KEYMAPE (1) fillmap = {
	1,
	1,
	rescan,
	{
		{ ' ', ' ', fill_sp, NULL }
	}
};

static PF indent_lf[] = {
	enewline,		/* ^J */
	rescan,			/* ^K */
	rescan,			/* ^L */
	lfindent		/* ^M */
};

static struct KEYMAPE (1) indntmap = {
	1,
	1,
	rescan,
	{
		{
			CCHR('J'), CCHR('M'), indent_lf, NULL
		}
	}
};

static PF notab_tab[] = {
	space_to_tabstop	/* ^I */
};

static struct KEYMAPE (1) wrapmap = {
	0,
	1,		/* 1 to avoid 0 sized array */
	rescan,
	{
		/* unused dummy entry, see the mode files */
		{
			(KCHAR)0, (KCHAR)0, NULL, NULL
		}
	}
};

static struct KEYMAPE (1) visualmap = {
	0,
	1,		/* 1 to avoid 0 sized array */
	rescan,
	{
		/* no keys of its own, see visualremap() */
		{
			(KCHAR)0, (KCHAR)0, NULL, NULL
		}
	}
};

static struct KEYMAPE (1) linummap = {
	0,
	1,		/* 1 to avoid 0 sized array */
	rescan,
	{
		/* unused dummy entry, see the mode files */
		{
			(KCHAR)0, (KCHAR)0, NULL, NULL
		}
	}
};

#ifdef ENABLE_AUTOREVERT
static struct KEYMAPE (1) tailmap = {
	0,
	1,		/* 1 to avoid 0 sized array */
	rescan,
	{
		/* unused dummy entry, see the mode files */
		{
			(KCHAR)0, (KCHAR)0, NULL, NULL
		}
	}
};
#endif

static struct KEYMAPE (1) notabmap = {
	1,
	1,
	rescan,
	{
		{
			CCHR('I'), CCHR('I'), notab_tab, NULL
		}
	}
};

static struct KEYMAPE (1) overwmap = {
	0,
	1,		/* 1 to avoid 0 sized array */
	rescan,
	{
		/* unused dummy entry for VMS C */
		{
			(KCHAR)0, (KCHAR)0, NULL, NULL
		}
	}
};


/*
 * The basic (root) keyboard map
 */
struct maps_s	fundamental_mode = { (KEYMAP *)&fundmap, "fundamental", 0, NULL };

/*
 * give names to the maps, for use by help etc. If the map is to be bindable,
 * it must also be listed in the function name table below with the same
 * name. Maps created dynamically currently don't get added here, thus are
 * unnamed. Modes are just named keymaps with functions to add/subtract them
 * from a buffer's list of modes.  If you change a mode name, change it in
 * modes.c also.
 */

static struct maps_s map_table[] = {
	{ .p_map = (KEYMAP *)&fillmap, .p_name = "fill", .p_minor = 1 },
	{ .p_map = (KEYMAP *)&indntmap, .p_name = "indent", .p_minor = 1 },
	{ .p_map = (KEYMAP *)&linummap, .p_name = "linum", .p_minor = 1 },
	{ .p_map = (KEYMAP *)&notabmap, .p_name = "notab", .p_minor = 1 },
	{ .p_map = (KEYMAP *)&overwmap, .p_name = "overwrite", .p_minor = 1 },
#ifdef ENABLE_AUTOREVERT
	{ .p_map = (KEYMAP *)&tailmap, .p_name = "tail", .p_minor = 1 },
#endif
	{ .p_map = (KEYMAP *)&visualmap, .p_name = "visual-line", .p_minor = 1 },
	{ .p_map = (KEYMAP *)&wrapmap, .p_name = "wrap", .p_minor = 1 },
	{ .p_map = (KEYMAP *)&metamap, .p_name = "esc prefix" },
	{ .p_map = (KEYMAP *)&cXmap, .p_name = "c-x prefix" },
	{ .p_map = (KEYMAP *)&cX4map, .p_name = "c-x 4 prefix" },
	{ .p_map = (KEYMAP *)&cXrmap, .p_name = "c-x r prefix" },
#ifdef ENABLE_HELP
	{ .p_map = (KEYMAP *)&helpmap, .p_name = "help" },
#endif
	{ .p_map = NULL }
};

struct maps_s *maps;

void
maps_init(void)
{
	int	 i;
	struct maps_s	*mp;

	maps = &fundamental_mode;
	for (i = 0; map_table[i].p_name != NULL; i++) {
		mp = &map_table[i];
		mp->p_next = maps;
		maps = mp;
	}
}

/*
 * Insert a new (named) keymap at the head of the keymap list.
 */
int
maps_add(KEYMAP *map, const char *name)
{
	struct maps_s	*mp;

	if ((mp = malloc(sizeof(*mp))) == NULL)
		return (FALSE);

	mp->p_name = name;
	mp->p_map = map;
	mp->p_minor = 0;	/* mode files register major modes */
	mp->p_next = maps;
	maps = mp;

	return (TRUE);
}

/*
 * Register a minor mode: its keys come on top of the major mode's,
 * and switching major modes leaves it on.
 */
int
minor_add(KEYMAP *map, const char *name)
{
	if (maps_add(map, name) != TRUE)
		return (FALSE);
	maps->p_minor = 1;
	return (TRUE);
}

struct maps_s *
name_mode(const char *name)
{
	struct maps_s	*mp;

	for (mp = maps; mp != NULL; mp = mp->p_next)
		if (strcmp(mp->p_name, name) == 0)
			return (mp);
	return (NULL);
}

KEYMAP *
name_map(const char *name)
{
	struct maps_s	*mp;

	return ((mp = name_mode(name)) == NULL ? NULL : mp->p_map);
}
