/* This file is in the public domain. */

/*
 * Syntax highlighting.  A small line-based parser classifies the
 * bytes of a line into comment, string, keyword, type, number and
 * preprocessor.  Which rules apply is decided by the buffer's mode,
 * so c-mode buffers get C rules.  The display code asks for one
 * line at a time, and carries one opaque state value from each
 * line to the next.
 */

#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "def.h"
#include "kbd.h"

/*
 * Keywords are NULL-terminated lists; a trailing '|' marks the
 * second class, shown in the type color.  A leading '.' is part of
 * the word, for dotted keywords like make's special targets.  A
 * trailing '*' makes it a prefix, matching every word it begins.
 */
#ifdef ENABLE_CMODE
#define C_KEYWORDS \
	"auto", "break", "case", "continue", "default", "do", "else",	\
	"enum", "extern", "for", "goto", "if", "inline", "register",	\
	"restrict", "return", "sizeof", "static", "struct", "switch",	\
	"typedef", "union", "volatile", "while",			\
	"NULL", "TRUE", "FALSE",					\
	"bool|", "char|", "const|", "double|", "float|", "int|", "long|", \
	"short|", "signed|", "size_t|", "ssize_t|", "unsigned|", "void|", \
	"int8_t|", "int16_t|", "int32_t|", "int64_t|",			\
	"uint8_t|", "uint16_t|", "uint32_t|", "uint64_t|"

static const char *c_keywords[] = {
	C_KEYWORDS,
	NULL
};

/* C++ has its own list: class, new and this are fair names in C */
static const char *cxx_keywords[] = {
	C_KEYWORDS,
	"alignas", "alignof", "and", "bitand", "bitor", "catch", "class",
	"co_await", "co_return", "co_yield", "compl", "concept",
	"const_cast", "consteval", "constexpr", "constinit", "decltype",
	"delete", "dynamic_cast", "explicit", "export", "final", "friend",
	"mutable", "namespace", "new", "noexcept", "not", "operator", "or",
	"override", "private", "protected", "public", "reinterpret_cast",
	"requires", "static_assert", "static_cast", "template", "this",
	"throw", "try", "typeid", "typename", "using", "virtual", "xor",
	"false", "nullptr", "true",
	"char8_t|", "char16_t|", "char32_t|", "wchar_t|",
	NULL
};
#endif

#ifdef MODE_AWK
static const char *awk_keywords[] = {
	"break", "continue", "delete", "do", "else", "exit", "for", "func",
	"function", "getline", "if", "in", "next", "nextfile", "print",
	"printf", "return", "while",
	"BEGIN|", "BEGINFILE|", "END|", "ENDFILE|",
	"ARGC|", "ARGV|", "CONVFMT|", "ENVIRON|", "FILENAME|", "FNR|",
	"FS|", "NF|", "NR|", "OFMT|", "OFS|", "ORS|", "RLENGTH|", "RS|",
	"RSTART|", "SUBSEP|",
	NULL
};
#endif

#ifdef MODE_SH
static const char *sh_keywords[] = {
	"break", "case", "continue", "do", "done", "elif", "else",
	"esac", "exit", "fi", "for", "function", "if", "in", "return",
	"select", "shift", "then", "time", "until", "while",
	"alias|", "bg|", "cd|", "command|", "echo|", "eval|", "exec|",
	"export|", "false|", "fg|", "getopts|", "hash|", "jobs|",
	"kill|", "local|", "printf|", "pwd|", "read|", "readonly|",
	"set|", "test|", "trap|", "true|", "type|", "ulimit|", "umask|",
	"unalias|", "unset|", "wait|",
	NULL
};
#endif

#ifdef MODE_MAKE
static const char *mk_keywords[] = {
	"define", "else", "endef", "endif", "export", "if", "ifdef", "ifeq",
	"ifndef", "ifneq", "include", "override", "sinclude", "undefine",
	"unexport", "vpath",
	".DEFAULT|", ".DELETE_ON_ERROR|", ".EXPORT_ALL_VARIABLES|",
	".INTERMEDIATE|", ".NOTPARALLEL|", ".ONESHELL|", ".PHONY|",
	".POSIX|", ".PRECIOUS|", ".SECONDARY|", ".SUFFIXES|",
	NULL
};
#endif

#ifdef MODE_PYTHON
static const char *py_keywords[] = {
	"and", "as", "assert", "async", "await", "break", "class",
	"continue", "def", "del", "elif", "else", "except", "finally",
	"for", "from", "global", "if", "import", "in", "is", "lambda",
	"nonlocal", "not", "or", "pass", "raise", "return", "try",
	"while", "with", "yield",
	"False", "None", "True",
	"abs|", "bool|", "bytes|", "dict|", "enumerate|", "float|",
	"int|", "isinstance|", "len|", "list|", "max|", "min|", "open|",
	"print|", "range|", "repr|", "self|", "set|", "sorted|", "str|",
	"sum|", "super|", "tuple|", "type|", "zip|",
	NULL
};
#endif

#ifdef MODE_GO
static const char *go_keywords[] = {
	"break", "case", "chan", "const", "continue", "default", "defer",
	"else", "fallthrough", "for", "func", "go", "goto", "if", "import",
	"interface", "map", "package", "range", "return", "select",
	"struct", "switch", "type", "var",
	"false", "iota", "nil", "true",
	"any|", "bool|", "byte|", "complex64|", "complex128|", "error|",
	"float32|", "float64|", "int|", "int8|", "int16|", "int32|",
	"int64|", "rune|", "string|", "uint|", "uint8|", "uint16|",
	"uint32|", "uint64|", "uintptr|",
	"append|", "cap|", "clear|", "close|", "complex|", "copy|",
	"delete|", "imag|", "len|", "make|", "max|", "min|", "new|",
	"panic|", "print|", "println|", "real|", "recover|",
	NULL
};
#endif

#ifdef MODE_M4
static const char *m4_keywords[] = {
	/* m4 itself */
	"changecom", "changequote", "decr", "define", "defn", "divert",
	"divnum", "errprint", "eval", "ifdef", "ifelse", "include", "incr",
	"index", "len", "popdef", "pushdef", "shift", "sinclude", "substr",
	"translit", "undefine", "undivert", "m4_*",
	/* autoconf, automake, libtool, pkg-config and the archive */
	"AC_*", "AH_*", "AM_*", "AS_*", "AT_*", "AU_*", "AX_*", "LT_*",
	"PKG_*",
	/* the shell code between the macros */
	"case|", "do|", "done|", "elif|", "else|", "esac|", "fi|", "for|",
	"if|", "in|", "then|", "until|", "while|",
	NULL
};
#endif

#ifdef MODE_CMAKE
static const char *cmake_keywords[] = {
	"add_compile_definitions", "add_compile_options",
	"add_custom_command", "add_custom_target", "add_definitions",
	"add_dependencies", "add_executable", "add_library",
	"add_subdirectory", "add_test", "break", "cmake_minimum_required",
	"cmake_policy", "configure_file", "continue", "else", "elseif",
	"enable_language", "enable_testing", "endforeach", "endfunction",
	"endif", "endmacro", "endwhile", "execute_process", "file",
	"find_file", "find_library", "find_package", "find_path",
	"find_program", "foreach", "function", "get_filename_component",
	"get_property", "get_target_property", "if", "include",
	"include_directories", "install", "list", "macro", "math",
	"message", "option", "project", "return", "set",
	"set_property", "set_target_properties", "string",
	"target_compile_definitions", "target_compile_features",
	"target_compile_options", "target_include_directories",
	"target_link_directories", "target_link_libraries",
	"target_sources", "unset", "while",
	"AND|", "ARCHIVE|", "BOOL|", "CACHE|", "COMMAND|", "COMPONENTS|",
	"DEFINED|", "DEPENDS|", "DESTINATION|", "EQUAL|", "EXISTS|",
	"FALSE|", "FATAL_ERROR|", "FILEPATH|", "FORCE|", "GREATER|",
	"INTERFACE|", "INTERNAL|", "LESS|", "LIBRARY|", "MATCHES|", "NOT|",
	"OFF|", "ON|", "OPTIONAL|", "OR|", "OUTPUT|", "PARENT_SCOPE|",
	"PATH|", "PRIVATE|", "PUBLIC|", "QUIET|", "REQUIRED|", "RUNTIME|",
	"SEND_ERROR|", "STATUS|", "STREQUAL|", "STRING|", "TARGETS|",
	"TRUE|", "VERSION|", "WARNING|", "WORKING_DIRECTORY|",
	NULL
};
#endif

#ifdef MODE_CONF
static const char *conf_keywords[] = {
	"false|", "no|", "none|", "off|", "on|", "true|", "yes|",
	"m|", "n|", "y|",
	NULL
};

static int	 conf_lead(const struct line *, char *);
#endif
#ifdef MODE_DTS
static int	 dts_parse(const struct line *, int, char *);
#endif
#ifdef MODE_GIT
static int	 commit_parse(const struct line *, int, char *);
static int	 gitignore_parse(const struct line *, int, char *);
static int	 gitattr_parse(const struct line *, int, char *);
#endif
#if defined(MODE_DIFF) || defined(MODE_GIT)
static int	 diff_parse(const struct line *, int, char *);

#define DIFF_HUNK	1	/* inside a hunk, where +/- are edits */
#define DIFF_MAIL	2	/* inside the mail header of a format-patch */
#define DIFF_FILE	4	/* a line that heads a file */
#define DIFF_STAT	8	/* the diffstat below the --- of a format-patch */
#define COMMIT_DIFF	(DIFF_STAT << 1)	/* below the message, on the diff rules */
#endif
#ifdef MODE_HEXL
static int	 hexl_parse(const struct line *, int, char *);
#endif
#ifdef MODE_KCONFIG
static int	 kconfig_parse(const struct line *, int, char *);
#endif
#ifdef MODE_MARKDOWN
static int	 md_parse(const struct line *, int, char *);
#endif
#ifdef MODE_ORG
static int	 org_parse(const struct line *, int, char *);

#define ORG_BLOCK	1	/* between #+BEGIN_ and #+END_ */
#endif
#ifdef MODE_NROFF
static int	 nroff_parse(const struct line *, int, char *);

#define NROFF_REQUEST	1	/* a request or macro line */
#endif
#ifdef MODE_RST
static int	 rst_parse(const struct line *, int, char *);

/*
 * The state is a block of indented lines that are not text: its
 * kind, and from bit 2 its indent plus one, zero before its first
 * line has been seen.
 */
#define RST_LITERAL	1
#define RST_COMMENT	2
#define RST_KIND	3
#endif
#ifdef MODE_YAML
static int	 yaml_parse(const struct line *, int, char *);
#endif
#ifdef MODE_JSON
static int	 json_parse(const struct line *, int, char *);
#endif
#ifdef MODE_YANG
static int	 yang_parse(const struct line *, int, char *);

#define YANG_ARG	(YANG_LEX + 1)	/* past the keyword of a statement */
#endif
#ifdef ENABLE_VC
static int	 log_parse(const struct line *, int, char *);
static int	 annotate_parse(const struct line *, int, char *);
#endif
#ifdef ENABLE_COMPILE_GREP
static int	 compile_parse(const struct line *, int, char *);
#endif

struct syntax {
	const char	 *sy_mode;	/* buffer mode this applies to	*/
	const char	**sy_keywords;
	const char	 *sy_wordchr;	/* extra characters inside a word */
	const char	 *sy_numchr;	/* what a word that begins with a
					 * digit goes on over, as 5.0-rc1 */
	const char	 *sy_slcomm[2];	/* single line comment starters;
					 * one ending in a word character
					 * must end the word, like dnl	*/
	int		  sy_slsep;	/* which needs a separator first */
	const char	 *sy_mcs;	/* multiline comment start	*/
	const char	 *sy_mce;	/* multiline comment end	*/
	const char	 *sy_cstart;	/* what comments text out ...	*/
	const char	 *sy_cend;	/* ... and closes it, if needed	*/
	const char	 *sy_cafter;	/* ... or opens it after text on
					 * the line, when that differs	*/
	int		  sy_preproc;	/* #directive lines		*/
	const char	 *sy_dollar;	/* chars a $variable reference
					 * may start with; { and ( also
					 * open a bracketed span	*/
	int		  sy_atword;	/* @decorator words		*/
	int		  sy_atsubst;	/* @VAR@ configure substitutions */
	const char	 *sy_mstr[2];	/* multiline string delimiters	*/
	int		  sy_rawstr;	/* no escapes in those strings	*/
	int		  sy_regex;	/* /regex/ where a value may be	*/
	int		  sy_stateless;	/* sy_parse always returns 0	*/
	/* the start of a line; may not open cross-line state */
	int		(*sy_lead)(const struct line *, char *);
	/* the keyword machinery does not fit all languages */
	int		(*sy_parse)(const struct line *, int, char *);
	int		  sy_verbatim;	/* the parse states of text quoted
					 * byte for byte, which filling
					 * would break			*/
};

static const struct syntax syntab[] = {
#ifdef ENABLE_CMODE
	{ .sy_mode = "c", .sy_keywords = c_keywords, .sy_slcomm = { "//" },
	    .sy_mcs = "/*", .sy_mce = "*/", .sy_preproc = 1,
	    .sy_cstart = "/*", .sy_cend = "*/" },
	{ .sy_mode = "c++", .sy_keywords = cxx_keywords, .sy_slcomm = { "//" },
	    .sy_mcs = "/*", .sy_mce = "*/", .sy_preproc = 1,
	    .sy_cstart = "//" },
#endif
#ifdef MODE_AWK
	{ .sy_mode = "awk", .sy_keywords = awk_keywords, .sy_slcomm = { "#" },
	    .sy_dollar = "(", .sy_regex = 1, .sy_cstart = "#" },
#endif
#ifdef MODE_SH
	{ .sy_mode = "shell-script", .sy_keywords = sh_keywords,
	    .sy_slcomm = { "#" }, .sy_slsep = 1, .sy_dollar = "{#?@*$!-",
	    .sy_numchr = "-~", .sy_cstart = "#" },
#endif
#ifdef MODE_MAKE
	{ .sy_mode = "makefile", .sy_keywords = mk_keywords,
	    .sy_slcomm = { "#" }, .sy_dollar = "({@<^?*+$%|", .sy_atsubst = 1,
	    .sy_numchr = "-~", .sy_cstart = "#" },
#endif
#ifdef MODE_M4
	{ .sy_mode = "m4", .sy_keywords = m4_keywords,
	    .sy_slcomm = { "#", "dnl" }, .sy_slsep = 1, .sy_dollar = "{#?@*$!-",
	    .sy_atsubst = 1, .sy_numchr = "-~", .sy_cstart = "dnl" },
#endif
#ifdef MODE_CMAKE
	{ .sy_mode = "cmake", .sy_keywords = cmake_keywords,
	    .sy_slcomm = { "#" }, .sy_mcs = "#[[", .sy_mce = "]]",
	    .sy_dollar = "{", .sy_numchr = "-~", .sy_cstart = "#" },
#endif
#ifdef MODE_GO
	{ .sy_mode = "go", .sy_keywords = go_keywords, .sy_slcomm = { "//" },
	    .sy_mcs = "/*", .sy_mce = "*/", .sy_mstr = { "`" }, .sy_rawstr = 1,
	    .sy_cstart = "//" },
#endif
#ifdef MODE_PYTHON
	{ .sy_mode = "python", .sy_keywords = py_keywords, .sy_slcomm = { "#" },
	    .sy_atword = 1, .sy_mstr = { "\"\"\"", "'''" }, .sy_cstart = "#" },
#endif
#ifdef MODE_CONF
	{ .sy_mode = "conf", .sy_keywords = conf_keywords, .sy_wordchr = "-",
	    .sy_slcomm = { "#" }, .sy_slsep = 1, .sy_dollar = "{",
	    .sy_lead = conf_lead, .sy_numchr = "-~", .sy_cstart = "#" },
#endif
#ifdef MODE_DIFF
	{ .sy_mode = "diff", .sy_parse = diff_parse,
	    .sy_verbatim = DIFF_HUNK | DIFF_MAIL | DIFF_FILE | DIFF_STAT },
#endif
#ifdef MODE_DTS
	{ .sy_mode = "dts", .sy_parse = dts_parse,
	    .sy_cstart = "/*", .sy_cend = "*/" },
#endif
#ifdef MODE_GIT
	{ .sy_mode = "git-commit", .sy_parse = commit_parse, .sy_cstart = "#",
	    .sy_verbatim = COMMIT_DIFF },
	{ .sy_mode = "gitignore", .sy_parse = gitignore_parse,
	    .sy_cstart = "#", .sy_stateless = 1 },
	{ .sy_mode = "gitattributes", .sy_parse = gitattr_parse,
	    .sy_cstart = "#", .sy_stateless = 1 },
#endif
#ifdef MODE_HEXL
	{ .sy_mode = "hexl", .sy_parse = hexl_parse, .sy_stateless = 1 },
#endif
#ifdef MODE_KCONFIG
	{ .sy_mode = "kconfig", .sy_parse = kconfig_parse, .sy_cstart = "#" },
#endif
#ifdef MODE_MARKDOWN
	{ .sy_mode = "markdown", .sy_parse = md_parse,
	    .sy_cstart = "<!--", .sy_cend = "-->" },
#endif
#ifdef MODE_NROFF
	{ .sy_mode = "nroff", .sy_parse = nroff_parse, .sy_cstart = ".\\\"",
	    .sy_cafter = "\\\"", .sy_verbatim = NROFF_REQUEST },
	{ .sy_mode = "man", .sy_parse = man_parse },
#endif
#ifdef MODE_ORG
	{ .sy_mode = "org", .sy_parse = org_parse, .sy_cstart = "#",
	    .sy_verbatim = ORG_BLOCK },
#endif
#ifdef MODE_RST
	{ .sy_mode = "rst", .sy_parse = rst_parse, .sy_cstart = "..",
	    .sy_verbatim = RST_LITERAL },
#endif
#ifdef MODE_YAML
	{ .sy_mode = "yaml", .sy_parse = yaml_parse, .sy_cstart = "#" },
#endif
#ifdef MODE_JSON
	{ .sy_mode = "json", .sy_parse = json_parse, .sy_cstart = "//" },
#endif
#ifdef MODE_YANG
	{ .sy_mode = "yang", .sy_parse = yang_parse, .sy_cstart = "//" },
#endif
#ifdef ENABLE_VC
	{ .sy_mode = "log-view", .sy_parse = log_parse },
	{ .sy_mode = "vc-annotate", .sy_parse = annotate_parse },
#endif
#ifdef ENABLE_COMPILE_GREP
	{ .sy_mode = "compile", .sy_parse = compile_parse },
#endif
	{ .sy_mode = NULL }
};

/*
 * The syntax rules for a buffer, decided by its modes, or NULL.
 */
const struct syntax *
syntax_lookup(struct buffer *bp)
{
	const char	*mode = buf_major(bp)->p_name;
	int	 j;

	for (j = 0; syntab[j].sy_mode != NULL; j++)
		if (strcmp(syntab[j].sy_mode, mode) == 0)
			return (&syntab[j]);
	return (NULL);
}

/*
 * The delimiters that comment text out in bp's mode, end being ""
 * when a comment runs to the end of the line.  FALSE when the mode
 * has no comment syntax.
 */
int
syn_comment(struct buffer *bp, const char **start, const char **end,
    const char **after)
{
	const struct syntax	*sy = syntax_lookup(bp);

	if (sy == NULL || sy->sy_cstart == NULL)
		return (FALSE);
	*start = sy->sy_cstart;
	*after = sy->sy_cafter != NULL ? sy->sy_cafter : sy->sy_cstart;
	*end = sy->sy_cend != NULL ? sy->sy_cend : "";
	return (TRUE);
}

/*
 * True when an edit in bp can recolor the lines below it, in which
 * case a single line display update is not enough.
 */
int
syn_multiline(struct buffer *bp)
{
	const struct syntax	*sy;

	sy = syntax_lookup(bp);
	return (sy != NULL && (sy->sy_mcs != NULL || sy->sy_mstr[0] != NULL ||
	    sy->sy_parse != NULL));
}

/*
 * True when lp is text bp's mode quotes byte for byte, such as a diff
 * hunk, which filling would break.  A caller walking down the buffer
 * passes the same *state to each call, -1 to begin with, and is
 * spared the scan from the top for every line but the first.
 */
int
syn_verbatim(struct buffer *bp, struct line *lp, int *state)
{
	const struct syntax	*sy;
	int	 st;

	sy = syntax_lookup(bp);
	if (sy == NULL || sy->sy_verbatim == 0)
		return (FALSE);
	st = state != NULL && *state >= 0 ? *state : syn_state(sy, bp, lp);
	st = syn_parse(sy, lp, st, NULL);
	if (state != NULL)
		*state = st;
	return ((st & sy->sy_verbatim) != 0);
}

/*
 * True when c is part of a word, which a language may widen
 * with sy_wordchr.
 */
static int
iswordc(const struct syntax *sy, int c)
{
	if (isalnum(c) || c == '_')
		return (1);
	return (c != '\0' && sy->sy_wordchr != NULL &&
	    strchr(sy->sy_wordchr, c) != NULL);
}

static int
issep(const struct syntax *sy, int c)
{
	if (iswordc(sy, c))
		return (0);
	return (c == '\0' || isspace(c) ||
	    strchr(",.()+-/*=~%<>[];{}!&^|?:", c) != NULL);
}

/*
 * True when the character at i goes on a word that began with a
 * digit: a word character, or before a letter or digit a dot or one
 * of sy_numchr, the - and ~ of a version where words may have them.
 */
static int
numword(const struct syntax *sy, const struct line *lp, int i)
{
	int	 c = lgetc(lp, i);

	if (iswordc(sy, c))
		return (1);
	if (c == '.' || (c != '\0' && sy->sy_numchr != NULL &&
	    strchr(sy->sy_numchr, c) != NULL))
		return (i + 1 < llength(lp) && isalnum(lgetc(lp, i + 1)));
	return (0);
}

/*
 * The offset after the number that starts at i, or i when the digits
 * there open something else: 3rd, 10ms, the 8 of v4.8.  A number is
 * decimal with dots, _ between digits and an exponent, or 0x, 0b or
 * 0o and its digits, and may end in the U, L and F of C.  Where
 * sy_numchr says a word may have a - in it, a number with a dot
 * takes what such a character adds: the version 5.0-rc1 is one.
 * Without a dot the number ends there, as the 10 of 10-x.
 */
static int
numend(const struct syntax *sy, const struct line *lp, int i)
{
	const char	*digits = "0123456789";
	int	 c, dec = 1, dots = 0, j = i, len = llength(lp);

	/* after the dot or the dash of a word, the word goes on */
	if (i >= 2 && isalnum(lgetc(lp, i - 2)) && numword(sy, lp, i - 1))
		return (i);
	c = j + 1 < len ? tolower(lgetc(lp, j + 1)) : 0;
	if (lgetc(lp, j) == '0' && (c == 'x' || c == 'b' || c == 'o')) {
		digits = c == 'x' ? "0123456789abcdefABCDEF" :
		    c == 'b' ? "01" : "01234567";
		dec = 0;
		j += 2;
	}
	for (; j < len; j++) {
		c = lgetc(lp, j);
		if (strchr(digits, c) != NULL)
			continue;
		/* a dot or a _ with a digit after it */
		if ((c != '.' && c != '_') || j + 1 >= len ||
		    strchr(digits, lgetc(lp, j + 1)) == NULL)
			break;
		dots += c == '.';
	}
	if (dec && j < len && tolower(lgetc(lp, j)) == 'e') {
		c = j + 1 < len ? lgetc(lp, j + 1) : 0;
		if (isdigit(c) || ((c == '+' || c == '-') && j + 2 < len &&
		    isdigit(lgetc(lp, j + 2))))
			for (j += 2; j < len && isdigit(lgetc(lp, j)); j++)
				;
	}
	while (j < len && strchr("uUlLfF", lgetc(lp, j)) != NULL)
		j++;
	if (j == len || !numword(sy, lp, j))
		return (j);
	if (sy->sy_numchr == NULL ||
	    strchr(sy->sy_numchr, lgetc(lp, j)) == NULL)
		return (i);
	/* 5.0-rc1 is a version, 10-x a number and what is taken off it */
	while (dots && j < len && numword(sy, lp, j))
		j++;
	return (j);
}

static void
setattr(char *attr, int i, int cls)
{
	if (attr != NULL)
		attr[i] = cls;
}

/*
 * Color n bytes from i.
 */
static void
setattrs(char *attr, int i, int n, int cls)
{
	if (attr != NULL)
		memset(attr + i, cls, n);
}

/*
 * Length of s when the line matches it at byte offset i, else 0.
 */
int
matchat(const struct line *lp, int i, const char *s)
{
	int	 n = strlen(s);

	if (i + n > llength(lp))
		return (0);
	if (memcmp(ltext(lp) + i, s, n) != 0)
		return (0);
	return (n);
}

/*
 * Classify the bytes of one line.  incom is the open multiline
 * comment or string state at the start of the line: 1 in a comment,
 * the delimiter index plus 2 in a multiline string.  A language with
 * its own sy_parse defines the value itself.  The state after the
 * line is returned.  attr, when not NULL, receives one SYN_* class
 * per byte and must hold llength(lp) bytes.  With a NULL attr only
 * the cross-line state is tracked, for syn_state().
 */
int
syn_parse(const struct syntax *sy, const struct line *lp, int incom,
    char *attr)
{
	const char	**kw;
	int	 c, end, i, j, n, len;
	int	 prev_sep = 1;
	int	 instr = 0;

	len = llength(lp);
	setattrs(attr, 0, len, SYN_NONE);

	if (sy->sy_parse != NULL)
		return (sy->sy_parse(lp, incom, attr));

	i = 0;
	if (sy->sy_lead != NULL)
		i = sy->sy_lead(lp, attr);
	while (i < len) {
		c = lgetc(lp, i);
		if (incom == 1) {
			if ((n = matchat(lp, i, sy->sy_mce)) != 0) {
				setattrs(attr, i, n, SYN_COMMENT);
				i += n;
				incom = 0;
				prev_sep = 1;
			} else {
				setattr(attr, i, SYN_COMMENT);
				i++;
			}
			continue;
		}
		if (incom >= 2) {
			/* in a multiline string, state is delimiter + 2 */
			if (c == '\\' && i + 1 < len && !sy->sy_rawstr) {
				setattr(attr, i, SYN_STRING);
				setattr(attr, i + 1, SYN_STRING);
				i += 2;
				continue;
			}
			if (c == sy->sy_mstr[incom - 2][0] &&
			    (n = matchat(lp, i, sy->sy_mstr[incom - 2])) != 0) {
				setattrs(attr, i, n, SYN_STRING);
				i += n;
				incom = 0;
				prev_sep = 0;
			} else {
				setattr(attr, i, SYN_STRING);
				i++;
			}
			continue;
		}
		if (instr) {
			setattr(attr, i, SYN_STRING);
			if (c == '\\' && i + 1 < len) {
				setattr(attr, i + 1, SYN_STRING);
				i += 2;
				continue;
			}
			if (c == instr) {
				instr = 0;
				prev_sep = 0;
			}
			i++;
			continue;
		}
		if (sy->sy_mcs != NULL &&
		    (n = matchat(lp, i, sy->sy_mcs)) != 0) {
			setattrs(attr, i, n, SYN_COMMENT);
			i += n;
			incom = 1;
			continue;
		}
		if (!sy->sy_slsep || prev_sep) {
			for (j = 0; j < 2 && sy->sy_slcomm[j] != NULL; j++)
				if ((n = matchat(lp, i, sy->sy_slcomm[j])) != 0 &&
				    (i + n >= len ||
				    !iswordc(sy, lgetc(lp, i + n)) ||
				    !iswordc(sy, sy->sy_slcomm[j][n - 1])))
					break;
			if (j < 2 && sy->sy_slcomm[j] != NULL) {
				setattrs(attr, i, len - i, SYN_COMMENT);
				break;
			}
		}
		if (sy->sy_mstr[0] != NULL) {
			for (j = 0; j < 2; j++)
				if (sy->sy_mstr[j] != NULL &&
				    c == sy->sy_mstr[j][0] &&
				    (n = matchat(lp, i, sy->sy_mstr[j])) != 0)
					break;
			if (j < 2) {
				incom = j + 2;
				setattrs(attr, i, n, SYN_STRING);
				i += n;
				continue;
			}
		}
		if (sy->sy_regex && c == '/') {
			/* a regex after an operator, a division after a value */
			for (j = i - 1; j >= 0 && isspace(lgetc(lp, j)); j--)
				;
			if (j < 0 || strchr("(,~!&|{};=:?", lgetc(lp, j)) != NULL) {
				/* a / in a [class] does not end it */
				for (j = i + 1, n = 0; j < len; j++) {
					c = lgetc(lp, j);
					if (c == '\\')
						j++;
					else if (c == '[' || c == ']')
						n = c == '[';
					else if (c == '/' && !n)
						break;
				}
				j = j < len ? j + 1 : len;
				setattrs(attr, i, j - i, SYN_STRING);
				i = j;
				prev_sep = 0;
				continue;
			}
		}
		if (c == '"' || c == '\'') {
			setattr(attr, i, SYN_STRING);
			instr = c;
			i++;
			continue;
		}
		if (attr == NULL) {
			/* only comment and string state is wanted */
			i++;
			continue;
		}
		if (sy->sy_dollar != NULL && c == '$' && i + 1 < len) {
			int	 close, depth;

			setattr(attr, i, SYN_TYPE);
			i++;
			c = lgetc(lp, i);
			if ((c == '{' || c == '(') &&
			    strchr(sy->sy_dollar, c) != NULL) {
				close = (c == '{') ? '}' : ')';
				depth = 0;
				for (; i < len; i++) {
					setattr(attr, i, SYN_TYPE);
					if (lgetc(lp, i) == c)
						depth++;
					else if (lgetc(lp, i) == close &&
					    --depth == 0) {
						i++;
						break;
					}
				}
			} else if (c != '{' && c != '(' &&
			    strchr(sy->sy_dollar, c) != NULL) {
				setattr(attr, i, SYN_TYPE);
				i++;
			} else {
				for (; i < len; i++) {
					if (!iswordc(sy, lgetc(lp, i)))
						break;
					setattr(attr, i, SYN_TYPE);
				}
			}
			prev_sep = 0;
			continue;
		}
		if (sy->sy_atsubst && c == '@') {
			for (j = i + 1; j < len && (isalnum(lgetc(lp, j)) ||
			    lgetc(lp, j) == '_'); j++)
				;
			if (j > i + 1 && j < len && lgetc(lp, j) == '@') {
				setattrs(attr, i, j + 1 - i, SYN_TYPE);
				i = j + 1;
				prev_sep = 0;
				continue;
			}
		}
		if (sy->sy_atword && c == '@' && prev_sep) {
			setattr(attr, i, SYN_PREPROC);
			for (i++; i < len; i++) {
				c = lgetc(lp, i);
				if (!isalnum(c) && c != '_' && c != '.')
					break;
				setattr(attr, i, SYN_PREPROC);
			}
			prev_sep = 0;
			continue;
		}
		if (sy->sy_preproc && c == '#' && prev_sep) {
			setattr(attr, i, SYN_PREPROC);
			for (i++; i < len; i++) {
				c = lgetc(lp, i);
				if (!isalpha(c))
					break;
				setattr(attr, i, SYN_PREPROC);
			}
			prev_sep = 0;
			continue;
		}
		if (isdigit(c) && prev_sep) {
			end = numend(sy, lp, i);
			setattrs(attr, i, end - i, SYN_NUMBER);
			/* past the rest of a word that only began like one */
			for (i = end; i < len && numword(sy, lp, i); i++)
				;
			prev_sep = 0;
			continue;
		}
		if (prev_sep && sy->sy_keywords != NULL &&
		    (isalpha(c) || c == '_' ||
		    (c == '.' && i + 1 < len && isalpha(lgetc(lp, i + 1))))) {
			for (end = i + 1; end < len &&
			    iswordc(sy, lgetc(lp, end)); end++)
				;
			for (kw = sy->sy_keywords; *kw != NULL; kw++) {
				j = strlen(*kw);
				n = ((*kw)[j - 1] == '|');
				/* the length to compare, less a prefix's '*' */
				j -= n + ((*kw)[j - n - 1] == '*');
				if (((*kw)[j] == '*' ? end - i < j :
				    end - i != j) ||
				    memcmp(ltext(lp) + i, *kw, j) != 0)
					continue;
				setattrs(attr, i, end - i,
				    n ? SYN_TYPE : SYN_KEYWORD);
				break;
			}
			i = end;
			prev_sep = 0;
			continue;
		}
		prev_sep = issep(sy, c);
		i++;
	}
	return (incom);
}

#ifdef MODE_CONF
/*
 * The leading part of a configuration file line, used through
 * sy_lead: a [section] header, or the key of a key = value pair.
 * Returns the offset where the generic rules take over.
 */
static int
conf_lead(const struct line *lp, char *attr)
{
	int	 c, i, j, len;

	len = llength(lp);
	(void)lineindent(lp, &i);
	if (i >= len)
		return (i);
	c = lgetc(lp, i);

	/* ; and the ! of X resources open a comment, at the start of a line */
	if (c == ';' || c == '!') {
		setattrs(attr, i, len - i, SYN_COMMENT);
		return (len);
	}
	/* a [section] header owns its line */
	if (c == '[') {
		setattrs(attr, i, len - i, SYN_HEADING);
		return (len);
	}
	if (!isalnum(c) && strchr("_./-*", c) == NULL)
		return (i);

	for (j = i; j < len && strchr("=: \t", lgetc(lp, j)) == NULL; j++)
		;
	setattrs(attr, i, j - i, SYN_KEYWORD);
	return (j);
}
#endif

#if defined(MODE_DTS) || defined(MODE_KCONFIG)
/*
 * The index after the string that the quote q opens at i, a
 * backslash taking the character after it, or the line length when
 * the string is not closed.
 */
static int
strend(const struct line *lp, int i, int q)
{
	int	 len = llength(lp);

	for (i++; i < len && lgetc(lp, i) != q; i++)
		if (lgetc(lp, i) == '\\')
			i++;
	return (i < len ? i + 1 : len);
}
#endif

#if defined(MODE_DIFF) || defined(MODE_GIT) || defined(MODE_MARKDOWN) || \
    defined(MODE_NROFF) || defined(MODE_YAML) || defined(ENABLE_VC)
/*
 * The index of the next occurrence of c at or after i, or the
 * line length when not found.
 */
static int
scanto(const struct line *lp, int i, int c)
{
	while (i < llength(lp) && lgetc(lp, i) != c)
		i++;
	return (i);
}
#endif

#if defined(MODE_DIFF) || defined(MODE_GIT)
/*
 * Lines that head a file in a diff.
 */
static const char *diff_headers[] = {
	"---", "+++", "====", "diff -", "index ", "Index: ", "Only in ",
	"old mode ", "new mode ", "new file mode ", "deleted file mode ",
	"similarity index ", "dissimilarity index ",
	"rename from ", "rename to ", "copy from ", "copy to ",
	"Binary files ", "GIT binary patch",
	NULL
};

/*
 * The mbox From line git format-patch opens a mail with: the commit
 * hash and a date that is always the same.
 */
static int
mail_from(const struct line *lp)
{
	int	 i;

	if (matchat(lp, 0, "From ") == 0)
		return (0);
	for (i = 5; i < llength(lp) && isxdigit(lgetc(lp, i)); i++)
		;
	return (i > 5 && matchat(lp, i, " Mon Sep 17 00:00:00 2001") != 0);
}

/*
 * A line of the diffstat git puts under the --- of a mailed patch,
 * " path | 12 ++--" or " 2 files changed, ...", also when the notes
 * written under the --- for a v2 have pushed it down from there.
 */
static int
diff_statline(const struct line *lp)
{
	int	 i, len;

	len = llength(lp);
	if (len < 2 || lgetc(lp, 0) != ' ')
		return (0);
	for (i = 1; i < len && isdigit(lgetc(lp, i)); i++)
		;
	if (i > 1 && (matchat(lp, i, " file changed") != 0 ||
	    matchat(lp, i, " files changed") != 0))
		return (1);
	for (i = 1; i < len; i++)
		if (matchat(lp, i, " | ") != 0)
			return (1);
	return (0);
}

/*
 * Diff line classifier, used through sy_parse.  Every line takes one
 * color, picked from what it starts with.  The cross-line state says
 * whether a hunk is open, so that the - bullets in the message of a
 * mailed patch stay plain, or whether the mail header of such a patch
 * is, where the field names are colored up to the blank line that
 * ends it.  The placeholders a cover letter is created with are shown
 * in red: the subject at the end of its header line, the blurb on a
 * line of its own.  The lines that head a file, and the diffstat
 * under the --- that ends the message of a mailed patch, have states
 * of their own so that a fill can tell them from the message.
 */
static int
diff_parse(const struct line *lp, int state, char *attr)
{
	const char	**h;
	int	 cls, i, len;

	len = llength(lp);
	if (len == 0)
		return (0);	/* a hunk carries no blank lines of its own */

	if (state == DIFF_MAIL) {
		if (attr != NULL && !isspace(lgetc(lp, 0)))
			setattrs(attr, 0, scanto(lp, 0, ':'), SYN_KEYWORD);
		i = len - (int)strlen(MAIL_SUBJECT);
		if (i >= 0 && matchat(lp, i, MAIL_SUBJECT) != 0)
			setattrs(attr, i, len - i, SYN_NUMBER);
		return (DIFF_MAIL);
	}
	if (state == 0 && mail_from(lp)) {
		setattrs(attr, 0, len, SYN_HEADING);
		return (DIFF_MAIL);
	}
	if (state == DIFF_STAT ? lgetc(lp, 0) == ' ' :
	    state == 0 && diff_statline(lp))
		return (DIFF_STAT);

	if (state == DIFF_HUNK) {
		/* the signature of a mailed patch, not a removed line */
		if (len == 3 && matchat(lp, 0, "-- ") != 0)
			return (0);
		cls = -1;
		switch (lgetc(lp, 0)) {
		case ' ':
			cls = SYN_NONE;
			break;
		case '+':
			cls = SYN_TYPE;
			break;
		case '-':
			cls = SYN_NUMBER;
			break;
		case '\\':	/* \ No newline at end of file */
			cls = SYN_COMMENT;
			break;
		}
		if (cls != -1) {
			setattrs(attr, 0, len, cls);
			return (DIFF_HUNK);
		}
		/* anything else ends the hunk */
	}
	if (matchat(lp, 0, "@@") != 0) {
		setattrs(attr, 0, len, SYN_COMMENT);
		return (DIFF_HUNK);
	}
	for (h = diff_headers; *h != NULL; h++)
		if (matchat(lp, 0, *h) != 0) {
			setattrs(attr, 0, len, SYN_HEADING);
			return (len == 3 ? DIFF_STAT : DIFF_FILE);
		}
	if (matchat(lp, 0, MAIL_BLURB) == len)
		setattrs(attr, 0, len, SYN_NUMBER);
	return (0);
}
#endif

#ifdef ENABLE_VC
/*
 * The output of git log, colored the way git colors it: the commit
 * line bold, the branches and tags it carries green, and the names
 * of the fields below it.  The message, indented, is plain.
 */
static int
log_parse(const struct line *lp, int state, char *attr)
{
	int	 i, len = llength(lp);

	if (matchat(lp, 0, "commit ") != 0) {
		i = scanto(lp, 0, '(');
		setattrs(attr, 0, i, SYN_HEADING);
		setattrs(attr, i, len - i, SYN_TYPE);
	} else if (len > 0 && !isspace(lgetc(lp, 0)) &&
	    (i = scanto(lp, 0, ':')) < len)
		setattrs(attr, 0, i + 1, SYN_KEYWORD);
	return (0);
}

/* The rules of the file vc-annotate shows, see syn_annotate(). */
static const struct syntax	*annotated;

/*
 * Color the text of the lines vc-annotate shows by the rules sy of
 * the file it comes from, see syntax_lookup().
 */
void
syn_annotate(const struct syntax *sy)
{
	annotated = sy;
}

/*
 * The output of git blame: the commit of each line, in red when the
 * line is not committed yet, then who changed it and when, set off
 * from the text of the line.  The text after it is colored like the
 * file, its state carried from line to line as there.
 */
static int
annotate_parse(const struct line *lp, int state, char *attr)
{
	struct line	 text;
	int	 i, j, len = llength(lp);

	i = scanto(lp, 0, ' ');
	setattrs(attr, 0, i, matchat(lp, 0, "00000000") != 0 ?
	    SYN_NUMBER : SYN_KEYWORD);
	if ((j = scanto(lp, i, ')')) == len)
		return (state);
	setattrs(attr, i, j + 1 - i, SYN_COMMENT);
	/* past ") ", a view of the text, linked like the line itself */
	if (annotated == NULL || (j += 2) > len)
		return (state);
	text = *lp;
	text.l_text = ltext(lp) + j;
	text.l_used = text.l_size = len - j;
	return (syn_parse(annotated, &text, state,
	    attr != NULL ? attr + j : NULL));
}
#endif

#ifdef ENABLE_COMPILE_GREP
/*
 * The output in a compile buffer: the directory and the command at
 * the top, state counting them, the file and line of a location and
 * the error or warning after it, and how the command ended.
 */
static int
compile_parse(const struct line *lp, int state, char *attr)
{
	int	 fs, fe, ne, i, n, len = llength(lp);

	if (state < COMPILE_HEAD - 1) {
		setattrs(attr, 0, len, SYN_COMMENT);
		return (state + 1);
	}
	/* past the head the state stays, syn_state() need not look */
	if (attr == NULL)
		return (state);
	if (matchat(lp, 0, "Command finished ") != 0)
		setattrs(attr, 0, len, SYN_TYPE);
	else if (matchat(lp, 0, "Command exited ") != 0 ||
	    matchat(lp, 0, "Subshell killed ") != 0)
		setattrs(attr, 0, len, SYN_NUMBER);
	else if (compile_span(lp, &fs, &fe, &ne)) {
		setattrs(attr, fs, fe - fs, SYN_PREPROC);
		setattrs(attr, fe + 1, ne - fe - 1, SYN_TYPE);
		for (i = ne + 1; i < len && isblank(lgetc(lp, i)); i++)
			;
		if ((n = matchat(lp, i, "fatal error")) != 0 ||
		    (n = matchat(lp, i, "error")) != 0)
			setattrs(attr, i, n, SYN_NUMBER);
		else if ((n = matchat(lp, i, "warning")) != 0)
			setattrs(attr, i, n, SYN_KEYWORD);
	}
	return (state);
}
#endif

#ifdef MODE_GIT
/*
 * The trailers git and the kernel process, colored so that the ones
 * C-c C-s and its siblings add stand out from the message.
 */
static const char *commit_trailers[] = {
	"Signed-off-by: ", "Acked-by: ", "Reviewed-by: ", "Tested-by: ",
	"Reported-by: ", "Suggested-by: ", "Co-authored-by: ",
	"Fixes: ", "Closes: ", "Link: ", "Cc: ",
	NULL
};

/*
 * Git commit message classifier, used through sy_parse.  The message
 * is plain, the lines git adds below it are comments, and the diff a
 * verbose commit appends runs on the diff rules, carrying the diff
 * state alongside COMMIT_DIFF.
 */
static int
commit_parse(const struct line *lp, int state, char *attr)
{
	const char	**t;
	int	 len;

	if (state != 0 || matchat(lp, 0, "diff --git ") != 0)
		return (COMMIT_DIFF |
		    diff_parse(lp, state & ~COMMIT_DIFF, attr));

	len = llength(lp);
	if (len > 0 && lgetc(lp, 0) == '#') {
		setattrs(attr, 0, len, SYN_COMMENT);
		return (0);
	}
	for (t = commit_trailers; *t != NULL; t++)
		if (matchat(lp, 0, *t) != 0) {
			setattrs(attr, 0, len, SYN_TYPE);
			break;
		}
	return (0);
}
#endif

#ifdef MODE_MARKDOWN
/*
 * A line of one repeated punctuation character, at least two of
 * = - * or _ with nothing else but spaces: a setext heading
 * underline (= and -) or a horizontal rule.  Returns the
 * character.  Four columns of indent make it a code block, not
 * an underline.
 */
static int
md_underline(const struct line *lp)
{
	int	 c, i, n;

	for (i = 0; i < llength(lp) && lgetc(lp, i) == ' '; i++)
		;
	if (i >= 4 || i >= llength(lp))
		return (0);
	c = lgetc(lp, i);
	if (c != '=' && c != '-' && c != '*' && c != '_')
		return (0);
	for (n = 0; i < llength(lp); i++) {
		if (lgetc(lp, i) == c)
			n++;
		else if (lgetc(lp, i) != ' ')
			return (0);
	}
	return (n >= 2 ? c : 0);
}

#define MD_BREAK	1	/* an indented line here starts a code block */

/*
 * The width of a list marker at i, the -, + or * or the 1. and 1)
 * forms, with the one to four spaces after it that set where the
 * item's content starts; zero when there is none.
 */
static int
md_marker(const struct line *lp, int i)
{
	int	 j, len = llength(lp), w;

	if (i >= len)
		return (0);
	j = i;
	if (lgetc(lp, j) == '-' || lgetc(lp, j) == '+' || lgetc(lp, j) == '*')
		j++;
	else {
		while (j < len && isdigit(lgetc(lp, j)))
			j++;
		if (j == i || j >= len || (lgetc(lp, j) != '.' && lgetc(lp, j) != ')'))
			return (0);
		j++;
	}
	if (j >= len || lgetc(lp, j) != ' ')
		return (0);
	for (w = 0; w < 4 && j + w < len && lgetc(lp, j + w) == ' '; w++)
		;
	return (j - i + w);
}

/*
 * Markdown line classifier, used through sy_parse.  Colors the
 * common core that all the markdown variants agree on; everything
 * else stays plain.  The cross-line state is the fence character
 * while inside a fenced code block, MD_BREAK where an indented
 * line would start a code block, otherwise zero, with the column
 * the innermost list item's content starts in above the low byte:
 * inside an item, text indented to that column continues it, and a
 * code block needs four more.  md_line() works on the low byte and
 * the column apart; md_parse() packs them.
 */
static int
md_line(const struct line *lp, int infence, char *attr, int *listp)
{
	int	 c, i, j, len, n, u, w, brk, list = *listp;

	len = llength(lp);
	brk = (infence == MD_BREAK);
	if (brk)
		infence = 0;

	/* a fence, ``` or ~~~, opens and closes code blocks */
	i = 0;
	while (i < list + 3 && i < len && lgetc(lp, i) == ' ')
		i++;
	c = i < len ? lgetc(lp, i) : 0;
	if ((c == '`' || c == '~') && (infence == 0 || infence == c)) {
		for (n = 0, j = i; j < len && lgetc(lp, j) == c; j++)
			n++;
		if (n >= 3) {
			setattrs(attr, 0, len, SYN_STRING);
			return (infence ? MD_BREAK : c);
		}
	}
	if (infence) {
		setattrs(attr, 0, len, SYN_STRING);
		return (infence);
	}

	/* the fence scan already stepped over leading spaces */
	n = i;
	while (i < len && ((c = lgetc(lp, i)) == ' ' || c == '\t')) {
		n = c == '\t' ? ntabstop(n, 4) : n + 1;
		i++;
	}
	if (i >= len)
		return (MD_BREAK);

	/* an indented code block: four columns past the item's content */
	if (n >= list + 4 && brk) {
		setattrs(attr, 0, len, SYN_STRING);
		return (MD_BREAK);
	}
	/* a list item, at any depth, or text to the left of the list */
	if ((w = md_marker(lp, i)) > 0)
		*listp = n + w;
	else if (n < list)
		*listp = 0;
	if (attr == NULL)	/* only the cross-line state matters */
		return (0);

	c = lgetc(lp, i);
	/* heading */
	if (c == '#') {
		setattrs(attr, 0, len, SYN_HEADING);
		return (0);
	}
	/* block quote */
	if (c == '>') {
		setattrs(attr, 0, len, SYN_QUOTE);
		return (0);
	}
	/* setext heading: text with a ==== or ---- line under it */
	u = md_underline(lp);
	n = md_underline(lforw(lp));
	if (u == 0 && (n == '=' || n == '-')) {
		setattrs(attr, 0, len, SYN_HEADING);
		return (0);
	}
	/* the underline under a setext heading */
	if ((u == '=' || u == '-') && llength(lback(lp)) > 0) {
		setattrs(attr, 0, len, SYN_HEADING);
		return (0);
	}
	/* horizontal rules */
	if (u != 0) {
		setattrs(attr, 0, len, SYN_KEYWORD);
		return (0);
	}
	/* a link reference definition, [label]: url */
	if (c == '[') {
		j = scanto(lp, i + 1, ']');
		if (matchat(lp, j, "]:") != 0 && lgetc(lp, i + 1) != '^') {
			setattrs(attr, 0, len, SYN_PREPROC);
			return (0);
		}
	}
	/* the list marker, measured above */
	if (w > 0) {
		for (j = i; j < i + w && lgetc(lp, j) != ' '; j++)
			attr[j] = SYN_NUMBER;
		i += w;
	}

	/* inline `code`, *emphasis*, [text](url) links and <urls> */
	while (i < len) {
		c = lgetc(lp, i);
		if (c == '`') {
			j = scanto(lp, i + 1, '`');
			if (j < len) {
				for (; i <= j; i++)
					attr[i] = SYN_STRING;
				continue;
			}
		} else if (c == '*' || c == '_') {
			n = (i + 1 < len && lgetc(lp, i + 1) == c) ? 2 : 1;
			for (j = i + n; j + n - 1 < len; j++)
				if (lgetc(lp, j) == c &&
				    (n == 1 || lgetc(lp, j + 1) == c))
					break;
			if (j + n - 1 < len) {
				for (; i < j + n; i++)
					attr[i] = SYN_TYPE;
				continue;
			}
		} else if (c == '[') {
			/* inline (url), reference [label] and [] forms */
			j = scanto(lp, i + 1, ']');
			if (j < len && lgetc(lp, i + 1) == '^') {
				/* a [^1] footnote, with or without : */
				for (; i <= j; i++)
					attr[i] = SYN_PREPROC;
				continue;
			}
			c = j + 1 < len ? lgetc(lp, j + 1) : 0;
			c = c == '(' ? ')' : c == '[' ? ']' : 0;
			if (c != 0) {
				j = scanto(lp, j + 2, c);
				if (j < len) {
					for (; i <= j; i++)
						attr[i] = SYN_PREPROC;
					continue;
				}
			}
		} else if (matchat(lp, i, "<!--") != 0) {
			/* an HTML comment, to its --> or the end of the line */
			for (j = i + 4; j < len && matchat(lp, j, "-->") == 0; j++)
				;
			j = j < len ? j + 3 : len;
			setattrs(attr, i, j - i, SYN_COMMENT);
			i = j;
			continue;
		} else if (c == '<') {
			/* an autolink: no spaces and a : before the > */
			for (n = 0, j = i + 1; j < len; j++) {
				c = lgetc(lp, j);
				if (c == '>' || c == ' ' || c == '\t')
					break;
				if (c == ':')
					n = 1;
			}
			if (n != 0 && j < len && c == '>') {
				for (; i <= j; i++)
					attr[i] = SYN_PREPROC;
				continue;
			}
		}
		i++;
	}
	return (0);
}

static int
md_parse(const struct line *lp, int state, char *attr)
{
	int	 list = state >> 8;

	state = md_line(lp, state & 0xff, attr, &list);
	return (state | (list << 8));
}
#endif

#ifdef MODE_DTS
/* The directives of the C preprocessor that device trees are run through */
static const char *dts_cpp[] = {
	"define", "elif", "else", "endif", "error", "if", "ifdef", "ifndef",
	"include", "pragma", "undef",
	NULL
};

/* True for the bytes of a node, property or label name. */
static int
dts_namec(int c)
{
	return (isalnum(c) || (c != '\0' && strchr(",._+-@#?", c) != NULL));
}

/*
 * Device tree source.  The state is 1 in a comment that the line
 * leaves open.  A name is a label before a colon and a node before a
 * brace; the name of a property is left alone, as most of the text
 * is that.  A # only starts a preprocessor line before one of its
 * directives, since #address-cells is a property.
 */
static int
dts_parse(const struct line *lp, int state, char *attr)
{
	const char	**w;
	int	 bytes = 0, c, i, j, k, len, n;

	len = llength(lp);
	(void)lineindent(lp, &i);
	if (!state && i < len && lgetc(lp, i) == '#') {
		for (j = i + 1; j < len && isalpha(lgetc(lp, j)); j++)
			;
		for (w = dts_cpp; *w != NULL; w++)
			if (matchat(lp, i + 1, *w) == j - i - 1)
				break;
		if (*w != NULL) {
			setattrs(attr, i, j - i, SYN_PREPROC);
			/* the <file> of an include */
			for (i = j; i < len && isspace(lgetc(lp, i)); i++)
				;
			if (i < len && lgetc(lp, i) == '<' &&
			    strcmp(*w, "include") == 0) {
				for (j = i; j < len && lgetc(lp, j) != '>'; j++)
					;
				if (j < len)
					j++;
				setattrs(attr, i, j - i, SYN_STRING);
				i = j;
			}
		}
	}
	while (i < len) {
		c = lgetc(lp, i);
		if (state) {
			if ((n = matchat(lp, i, "*/")) != 0) {
				setattrs(attr, i, n, SYN_COMMENT);
				i += n;
				state = 0;
			} else
				setattr(attr, i++, SYN_COMMENT);
		} else if (matchat(lp, i, "//")) {
			setattrs(attr, i, len - i, SYN_COMMENT);
			break;
		} else if (matchat(lp, i, "/*")) {
			setattrs(attr, i, 2, SYN_COMMENT);
			i += 2;
			state = 1;
		} else if (c == '"') {
			j = strend(lp, i, c);
			setattrs(attr, i, j - i, SYN_STRING);
			i = j;
		} else if (c == '/' && i + 1 < len &&
		    isalpha(lgetc(lp, i + 1))) {
			/* a directive, as /dts-v1/ and /delete-node/ */
			for (j = i + 1; j < len && (isalnum(c = lgetc(lp, j)) ||
			    c == '-'); j++)
				;
			if (j < len && lgetc(lp, j) == '/')
				setattrs(attr, i, ++j - i, SYN_KEYWORD);
			i = j;
		} else if (c == '&') {
			/* a reference to a label, or to a {/path} */
			j = i + 1;
			if (j < len && lgetc(lp, j) == '{')
				for (; j < len && lgetc(lp, j - 1) != '}'; j++)
					;
			else
				for (; j < len && dts_namec(lgetc(lp, j)); j++)
					;
			setattrs(attr, i, j - i, SYN_TYPE);
			i = j;
		} else if (dts_namec(c)) {
			for (j = i; j < len && dts_namec(lgetc(lp, j)); j++)
				;
			for (k = j; k < len && isspace(lgetc(lp, k)); k++)
				;
			c = k < len ? lgetc(lp, k) : '\0';
			if (c == ':' && k == j)
				setattrs(attr, i, j - i, SYN_TYPE);
			else if (c == '{')
				setattrs(attr, i, j - i, SYN_KEYWORD);
			else if (bytes || isdigit((unsigned char)lgetc(lp, i))) {
				/* a number, when it is all digits */
				k = matchat(lp, i, "0x") ? i + 2 : i;
				for (; k < j && isxdigit(lgetc(lp, k)); k++)
					;
				for (; k < j && strchr("UuLl",
				    lgetc(lp, k)) != NULL; k++)
					;
				if (k == j)
					setattrs(attr, i, j - i, SYN_NUMBER);
			}
			i = j;
		} else {
			/* [ ] holds bytes in hex, with no 0x */
			if (c == '[' || c == ']')
				bytes = c == '[';
			i++;
		}
	}
	return (state);
}
#endif

#ifdef MODE_GIT
/*
 * Color the wildcards of the path pattern from i to the first blank,
 * or to the end of the line when blanks are part of it, and return
 * where it ends.
 */
static int
git_pattern(const struct line *lp, int i, int blanks, char *attr)
{
	int	 c, j, len = llength(lp);

	for (; i < len; i++) {
		c = lgetc(lp, i);
		if (isspace(c) && !blanks)
			break;
		if (c == '\\')
			i++;
		else if (c == '*' || c == '?')
			setattr(attr, i, SYN_TYPE);
		else if (c == '[') {
			for (j = i + 1; j < len && lgetc(lp, j) != ']'; j++)
				;
			if (j < len) {
				setattrs(attr, i, j + 1 - i, SYN_TYPE);
				i = j;
			}
		}
	}
	return (i < len ? i : len);
}

/*
 * A .gitignore: a comment from a # that starts the line, the ! that
 * takes a pattern back, and the wildcards.
 */
static int
gitignore_parse(const struct line *lp, int state, char *attr)
{
	int	 i = 0, len = llength(lp);

	if (len == 0)
		return (0);
	if (lgetc(lp, 0) == '#') {
		setattrs(attr, 0, len, SYN_COMMENT);
		return (0);
	}
	if (lgetc(lp, 0) == '!')
		setattr(attr, i++, SYN_KEYWORD);
	(void)git_pattern(lp, i, TRUE, attr);
	return (0);
}

/*
 * A .gitattributes: a pattern, then the attributes it sets, unsets
 * with a -, or gives a value.
 */
static int
gitattr_parse(const struct line *lp, int state, char *attr)
{
	int	 c, i, j, len = llength(lp);

	(void)lineindent(lp, &i);
	if (i >= len)
		return (0);
	if (lgetc(lp, i) == '#') {
		setattrs(attr, i, len - i, SYN_COMMENT);
		return (0);
	}
	/* [attr]name defines a macro attribute */
	if (matchat(lp, i, "[attr]")) {
		setattrs(attr, i, 6, SYN_PREPROC);
		for (i += 6; i < len && !isspace(lgetc(lp, i)); i++)
			;
	} else
		i = git_pattern(lp, i, FALSE, attr);
	while (i < len) {
		if (isspace(c = lgetc(lp, i))) {
			i++;
			continue;
		}
		for (j = i; j < len && !isspace(c = lgetc(lp, j)) &&
		    c != '='; j++)
			;
		setattrs(attr, i, j - i, SYN_KEYWORD);
		for (i = j; j < len && !isspace(lgetc(lp, j)); j++)
			;
		if (j > i + 1)
			setattrs(attr, i + 1, j - i - 1, SYN_STRING);
		i = j;
	}
	return (0);
}
#endif

#ifdef MODE_HEXL
/*
 * A line of hexl-mode: the address, the bytes in hex, and then
 * the same bytes as text.
 */
static int
hexl_parse(const struct line *lp, int state, char *attr)
{
	int	 len = llength(lp);

	setattrs(attr, 0, len < HEXL_HEX - 1 ? len : HEXL_HEX - 1,
	    SYN_COMMENT);
	if (len > HEXL_TEXT)
		setattrs(attr, HEXL_TEXT, len - HEXL_TEXT, SYN_STRING);
	return (0);
}
#endif

#ifdef MODE_KCONFIG
/* What opens an entry or a block, a trailing | for those that name one */
static const char *kconfig_entries[] = {
	"choice", "comment", "config|", "endchoice", "endif", "endmenu",
	"if", "mainmenu", "menu", "menuconfig|", "orsource", "osource",
	"rsource", "source",
	NULL
};

/* The attributes of an entry, a trailing | for the types */
static const char *kconfig_attrs[] = {
	"bool|", "def_bool|", "def_tristate|", "default", "depends", "help",
	"hex|", "imply", "int|", "modules", "option", "optional", "prompt",
	"range", "select", "string|", "tristate|", "visible",
	NULL
};

/*
 * The entry of list that the n bytes at i are, or NULL.
 */
static const char *
kconfig_word(const struct line *lp, int i, int n, const char **list)
{
	for (; *list != NULL; list++)
		if (strncmp(*list, ltext(lp) + i, n) == 0 &&
		    ((*list)[n] == '\0' || (*list)[n] == '|'))
			return (*list);
	return (NULL);
}

/*
 * Kconfig, as the kernel, Buildroot and BusyBox use it.  The state
 * is 0 outside a help text, 1 after the help keyword, and from 2 the
 * indent of the text plus two: the text runs to the first line
 * indented less than its first, and is prose, left without color.
 */
static int
kconfig_parse(const struct line *lp, int state, char *attr)
{
	const char	*kw;
	int	 c, col, first = 1, i, j, len, name = 0;

	len = llength(lp);
	col = lineindent(lp, &i);
	if (i >= len)
		return (state);
	if (state == 1 && col > 0)
		state = col + 2;
	if (state >= 2 && col >= state - 2)
		return (state);
	state = 0;

	/* only the first word matters to the state */
	while (i < len && (attr != NULL || first)) {
		c = lgetc(lp, i);
		if (c == '#') {
			setattrs(attr, i, len - i, SYN_COMMENT);
			break;
		}
		if (c == '"' || c == '\'') {
			j = strend(lp, i, c);
			setattrs(attr, i, j - i, SYN_STRING);
			i = j;
			first = 0;
			continue;
		}
		if (c == '$' && i + 1 < len && lgetc(lp, i + 1) == '(') {
			for (j = i; j < len && lgetc(lp, j) != ')'; j++)
				;
			if (j < len)
				j++;
			setattrs(attr, i, j - i, SYN_TYPE);
			i = j;
			continue;
		}
		if (!isalnum(c) && c != '_' && c != '-') {
			i++;
			continue;
		}
		for (j = i; j < len && (isalnum(c = lgetc(lp, j)) ||
		    c == '_' || c == '-'); j++)
			;
		if (name) {
			/* the symbol a config line defines */
			setattrs(attr, i, j - i, SYN_TYPE);
			name = 0;
		} else if (first) {
			if ((kw = kconfig_word(lp, i, j - i,
			    kconfig_entries)) != NULL) {
				setattrs(attr, i, j - i, SYN_KEYWORD);
				name = strchr(kw, '|') != NULL;
			} else if ((kw = kconfig_word(lp, i, j - i,
			    kconfig_attrs)) != NULL) {
				setattrs(attr, i, j - i, strchr(kw, '|') ?
				    SYN_TYPE : SYN_PREPROC);
				if (strcmp(kw, "help") == 0)
					state = 1;
			} else if (matchat(lp, i, "---help---") == j - i)
				state = 1;
		} else if (matchat(lp, i, "if") == j - i ||
		    matchat(lp, i, "on") == j - i)
			setattrs(attr, i, j - i, SYN_PREPROC);
		else if (isdigit((unsigned char)lgetc(lp, i)) ||
		    (j - i == 1 && strchr("ymn", lgetc(lp, i)) != NULL))
			setattrs(attr, i, j - i, SYN_NUMBER);
		first = 0;
		i = j;
	}
	return (state);
}
#endif

#ifdef MODE_ORG
/* Length of s when the line has it at i, in either case, else 0. */
static int
org_match(const struct line *lp, int i, const char *s)
{
	int	 n = strlen(s);

	if (i + n > llength(lp) || strncasecmp(ltext(lp) + i, s, n) != 0)
		return (0);
	return (n);
}

/*
 * Where the emphasis that the marker at i opens is closed, or 0: the
 * marker comes after a blank or an opening bracket and before text,
 * and its mate after text and before a blank or punctuation.
 */
static int
org_emph(const struct line *lp, int i)
{
	int	 c, j, len = llength(lp), m = lgetc(lp, i);

	if ((i > 0 && strchr(" \t-({'\"", lgetc(lp, i - 1)) == NULL) ||
	    i + 2 >= len || isspace(lgetc(lp, i + 1)))
		return (0);
	for (j = i + 2; j < len; j++) {
		if (lgetc(lp, j) != m || isspace(lgetc(lp, j - 1)))
			continue;
		c = j + 1 < len ? lgetc(lp, j + 1) : ' ';
		if (isspace(c) || strchr("-.,;:!?')}\"", c) != NULL)
			return (j);
	}
	return (0);
}

/*
 * The text of a line from i: emphasis, [[links]] and <time stamps>.
 * Outside a heading, base is SYN_NONE.
 */
static void
org_text(const struct line *lp, int i, int base, char *attr)
{
	int	 c, cls, j, len = llength(lp);

	while (i < len) {
		c = lgetc(lp, i);
		cls = c == '*' ? SYN_BOLD : c == '_' || c == '/' ? SYN_ULINE :
		    c == '=' || c == '~' ? SYN_STRING : SYN_NONE;
		if (cls != SYN_NONE && (j = org_emph(lp, i)) > 0) {
			setattrs(attr, i, j + 1 - i, cls);
			i = j + 1;
		} else if (matchat(lp, i, "[[")) {
			for (j = i + 2; j < len && !matchat(lp, j, "]]"); j++)
				;
			if (j < len)
				j += 2;
			setattrs(attr, i, j - i, SYN_PREPROC);
			i = j;
		} else if ((c == '<' || c == '[') && i + 10 < len &&
		    isdigit(lgetc(lp, i + 1)) && lgetc(lp, i + 5) == '-' &&
		    lgetc(lp, i + 8) == '-') {
			for (j = i; j < len && lgetc(lp, j) != (c == '<' ?
			    '>' : ']'); j++)
				;
			if (j < len)
				j++;
			setattrs(attr, i, j - i, SYN_TYPE);
			i = j;
		} else {
			if (base != SYN_NONE)
				setattr(attr, i, base);
			i++;
		}
	}
}

/*
 * Org: headings by their stars, with the TODO or DONE in front and
 * the :tags: at the end, #+KEYWORD lines, blocks from #+BEGIN_ to
 * #+END_, drawers, list items and their check boxes.
 */
static int
org_parse(const struct line *lp, int state, char *attr)
{
	int	 c, i, j, len = llength(lp);

	(void)lineindent(lp, &i);
	if (org_match(lp, i, "#+end_")) {
		setattrs(attr, i, len - i, SYN_PREPROC);
		return (0);
	}
	if (state & ORG_BLOCK) {
		setattrs(attr, 0, len, SYN_QUOTE);
		return (state);
	}
	if (org_match(lp, i, "#+begin_")) {
		setattrs(attr, i, len - i, SYN_PREPROC);
		return (ORG_BLOCK);
	}
	/* the blocks are all the state there is */
	if (attr == NULL || i >= len)
		return (0);
	c = lgetc(lp, i);
	if (c == '#' && (i + 1 == len || lgetc(lp, i + 1) == ' ')) {
		setattrs(attr, i, len - i, SYN_COMMENT);
		return (0);
	}
	if (matchat(lp, i, "#+")) {
		/* #+TITLE: and the like */
		for (j = i; j < len && lgetc(lp, j) != ':' &&
		    !isspace(lgetc(lp, j)); j++)
			;
		if (j < len && lgetc(lp, j) == ':')
			j++;
		setattrs(attr, i, j - i, SYN_PREPROC);
		org_text(lp, j, SYN_NONE, attr);
		return (0);
	}
	if (c == '*' && i == 0) {
		if ((j = org_stars(lp)) > 0) {
			setattrs(attr, 0, j + 1, SYN_HEADING);
			i = j + 1;
			if ((j = matchat(lp, i, "TODO ")) != 0)
				setattrs(attr, i, j, SYN_NUMBER);
			else if ((j = matchat(lp, i, "DONE ")) != 0)
				setattrs(attr, i, j, SYN_TYPE);
			i += j;
			/* the :tags: that end the line */
			for (j = len; j > i && lgetc(lp, j - 1) != ' '; j--)
				;
			if (len - j < 3 || lgetc(lp, j) != ':' ||
			    lgetc(lp, len - 1) != ':')
				j = len;
			org_text(lp, i, SYN_HEADING, attr);
			setattrs(attr, j, len - j, SYN_KEYWORD);
			return (0);
		}
	}
	if (c == ':') {
		/* a drawer, or a property in one */
		for (j = i + 1; j < len && lgetc(lp, j) != ':' &&
		    !isspace(lgetc(lp, j)); j++)
			;
		if (j < len && lgetc(lp, j) == ':' && j > i + 1) {
			setattrs(attr, i, j + 1 - i, SYN_PREPROC);
			i = j + 1;
		}
	} else if ((c == '-' || c == '+' || (c == '*' && i > 0)) &&
	    i + 1 < len && lgetc(lp, i + 1) == ' ') {
		setattr(attr, i, SYN_KEYWORD);
		i += 2;
	} else if (isdigit(c)) {
		for (j = i; j < len && isdigit(lgetc(lp, j)); j++)
			;
		if (j + 1 < len && (lgetc(lp, j) == '.' ||
		    lgetc(lp, j) == ')') && lgetc(lp, j + 1) == ' ') {
			setattrs(attr, i, j + 1 - i, SYN_KEYWORD);
			i = j + 2;
		}
	} else if ((j = matchat(lp, i, "SCHEDULED:")) != 0 ||
	    (j = matchat(lp, i, "DEADLINE:")) != 0 ||
	    (j = matchat(lp, i, "CLOSED:")) != 0) {
		setattrs(attr, i, j, SYN_PREPROC);
		i += j;
	}
	/* the check box of a list item */
	if (i + 2 < len && lgetc(lp, i) == '[' && lgetc(lp, i + 2) == ']' &&
	    strchr(" xX-", lgetc(lp, i + 1)) != NULL) {
		setattrs(attr, i, 3, SYN_TYPE);
		i += 3;
	}
	org_text(lp, i, SYN_NONE, attr);
	return (0);
}
#endif

#ifdef MODE_RST
/* The directives whose body is not reStructuredText */
static const char *rst_literal[] = {
	"code", "code-block", "math", "parsed-literal", "raw", "sourcecode",
	NULL
};

/*
 * Inline markup from i: ``literal``, `interpreted` text and links,
 * :role:`text`, **strong**, *emphasis* and |substitutions|.
 */
static void
rst_text(const struct line *lp, int i, char *attr)
{
	int	 c, cls, j, k, len = llength(lp), n, sep = 1;

	for (; i < len; sep = !isalnum(c), i++) {
		c = lgetc(lp, i);
		if (!sep || (c != '`' && c != '*' && c != '|' && c != ':'))
			continue;
		/* a role in front of its text */
		k = i;
		if (c == ':') {
			for (j = i + 1; j < len && (isalnum(lgetc(lp, j)) ||
			    strchr("-_.+:", lgetc(lp, j)) != NULL); j++)
				;
			if (j <= i + 2 || j >= len || lgetc(lp, j) != '`' ||
			    lgetc(lp, j - 1) != ':')
				continue;
			setattrs(attr, i, j - i, SYN_PREPROC);
			i = j;
			c = '`';
		}
		/* the delimiter may be doubled */
		n = i + 1 < len && lgetc(lp, i + 1) == c && c != '|' ? 2 : 1;
		if (i + n >= len || isspace(lgetc(lp, i + n)))
			continue;
		for (j = i + n + 1; j < len; j++)
			if (lgetc(lp, j) == c && !isspace(lgetc(lp, j - 1)) &&
			    (n == 1 || (j + 1 < len && lgetc(lp, j + 1) == c)))
				break;
		if (j >= len)
			continue;
		j += n;
		cls = c == '*' ? (n == 2 ? SYN_BOLD : SYN_ULINE) :
		    c == '|' ? SYN_TYPE : SYN_STRING;
		/* `text`_ is a link, and so is `text`__ */
		if (c == '`' && n == 1 && k == i && j < len &&
		    lgetc(lp, j) == '_') {
			cls = SYN_PREPROC;
			j += j + 1 < len && lgetc(lp, j + 1) == '_' ? 2 : 1;
		}
		setattrs(attr, i, j - i, cls);
		i = j - 1;
		c = ' ';
	}
}

/*
 * reStructuredText: titles by the adornment under them, directives,
 * comments, literal blocks, field and list markers, inline markup.
 */
static int
rst_parse(const struct line *lp, int state, char *attr)
{
	const char	**w;
	int	 c, col, i, ind = state >> 2, j, kind = state & RST_KIND;
	int	 len = llength(lp);

	col = lineindent(lp, &i);
	if (i >= len)
		return (state);
	if (kind && ind == 0) {
		/* the block is the indented lines that follow, if any */
		if (col > 0)
			ind = col + 1;
		else
			kind = 0;
	}
	if (kind && col >= ind - 1) {
		setattrs(attr, 0, len, kind == RST_LITERAL ? SYN_QUOTE :
		    SYN_COMMENT);
		return (kind | ind << 2);
	}
	kind = 0;

	if (rst_adornment(lp) || (col == 0 && rst_adornment(lforw(lp)) &&
	    llength(lforw(lp)) >= len)) {
		setattrs(attr, 0, len, SYN_HEADING);
		return (0);
	}
	c = lgetc(lp, i);
	if (matchat(lp, i, "..") && (i + 2 == len || lgetc(lp, i + 2) == ' ')) {
		for (j = i + 3; j < len && !isspace(lgetc(lp, j)); j++)
			;
		if (j - i > 5 && matchat(lp, j - 2, "::")) {
			/* a directive */
			setattrs(attr, i, j - i, SYN_PREPROC);
			for (w = rst_literal; *w != NULL; w++)
				if (matchat(lp, i + 3, *w) == j - 2 - (i + 3))
					kind = RST_LITERAL;
			rst_text(lp, j, attr);
		} else if (i + 3 < len && strchr("_[|", lgetc(lp, i + 3)) != NULL) {
			/* a link target, a footnote or a substitution */
			setattrs(attr, i, j - i, SYN_TYPE);
			rst_text(lp, j, attr);
		} else {
			setattrs(attr, i, len - i, SYN_COMMENT);
			kind = RST_COMMENT;
		}
		return (kind);
	}
	/* a paragraph that ends in :: has a literal block after it */
	if (len >= 2 && matchat(lp, len - 2, "::"))
		kind = RST_LITERAL;
	if (attr == NULL)
		return (kind);
	if (c == ':' && i + 1 < len && !isspace(lgetc(lp, i + 1))) {
		/* a field, as :Author: and the :options: of a directive */
		for (j = i + 1; j < len && lgetc(lp, j) != ':'; j++)
			;
		if (j < len && (j + 1 == len || lgetc(lp, j + 1) == ' ')) {
			setattrs(attr, i, j + 1 - i, SYN_PREPROC);
			i = j + 1;
		}
	} else if ((c == '-' || c == '*' || c == '+') && i + 1 < len &&
	    lgetc(lp, i + 1) == ' ') {
		setattr(attr, i, SYN_KEYWORD);
		i += 2;
	} else if (isdigit(c) || c == '#') {
		for (j = i; j < len && isdigit(lgetc(lp, j)); j++)
			;
		if (c == '#')
			j = i + 1;
		if (j + 1 < len && (lgetc(lp, j) == '.' ||
		    lgetc(lp, j) == ')') && lgetc(lp, j + 1) == ' ') {
			setattrs(attr, i, j + 1 - i, SYN_KEYWORD);
			i = j + 2;
		}
	}
	rst_text(lp, i, attr);
	return (kind);
}
#endif

#ifdef MODE_YAML
static const char *yaml_words[] = {
	"true", "false", "null", "yes", "no", "on", "off",
	"True", "False", "Null", "Yes", "No", "On", "Off",
	"TRUE", "FALSE", "NULL", "YES", "NO", "ON", "OFF",
	NULL
};

/*
 * The offset of the colon that ends a key starting at i, or -1 when
 * the line does not open with one.  In YAML a colon only closes a
 * key when a space or the end of the line follows it.
 */
static int
yaml_colon(const struct line *lp, int i)
{
	int	 c, len;

	len = llength(lp);
	for (; i < len; i++) {
		c = lgetc(lp, i);
		if (c == '"' || c == '\'') {
			i = scanto(lp, i + 1, c);
			continue;
		}
		if (c == ':' && (i + 1 == len || lgetc(lp, i + 1) == ' '))
			return (i);
		if (c == '#')
			break;
	}
	return (-1);
}

/*
 * True when the | or > at i heads a block scalar, that is when only
 * its chomping and indent indicators and a comment follow.
 */
static int
yaml_isblock(const struct line *lp, int i)
{
	int	 c, len;

	len = llength(lp);
	for (i++; i < len; i++) {
		c = lgetc(lp, i);
		if (c == '-' || c == '+' || isdigit(c))
			continue;
		if (c == ' ')
			break;
		return (0);
	}
	for (; i < len && lgetc(lp, i) == ' '; i++)
		;
	return (i >= len || lgetc(lp, i) == '#');
}

/*
 * The value of a pair, from i to the end of the line: quoted
 * strings, numbers, the words YAML reads as booleans and null,
 * anchors and aliases, and a trailing comment.  A plain scalar is
 * left alone, there being no way to tell it from prose.  Returns
 * the indent the lines of a block scalar must have when the value
 * opens one, else zero.
 */
static int
yaml_value(const struct line *lp, int i, int indent, char *attr)
{
	const char	**w;
	int	 c, end, len, sep;

	len = llength(lp);
	while (i < len && lgetc(lp, i) == ' ')
		i++;
	if (i >= len)
		return (0);
	c = lgetc(lp, i);
	if ((c == '|' || c == '>') && yaml_isblock(lp, i)) {
		setattrs(attr, i, len - i, SYN_STRING);
		return (indent + 1);
	}

	for (sep = 1; i < len; sep = (c == ' ' || c == ',' ||
	    c == '[' || c == '{'), i++) {
		c = lgetc(lp, i);
		if (c == '#' && i > 0 && lgetc(lp, i - 1) == ' ') {
			setattrs(attr, i, len - i, SYN_COMMENT);
			break;
		}
		if (!sep)
			continue;
		if (c == '"' || c == '\'') {
			end = scanto(lp, i + 1, c);
			if (end < len)
				end++;
			setattrs(attr, i, end - i, SYN_STRING);
			i = end - 1;
			c = ' ';
			continue;
		}
		if (c == '&' || c == '*') {
			for (end = i + 1; end < len; end++) {
				c = lgetc(lp, end);
				if (!isalnum(c) && c != '_' && c != '-')
					break;
			}
			if (end > i + 1) {
				setattrs(attr, i, end - i, SYN_PREPROC);
				i = end - 1;
				c = ' ';
			}
			continue;
		}
		if (isdigit(c) || ((c == '-' || c == '+') && i + 1 < len &&
		    isdigit(lgetc(lp, i + 1)))) {
			for (end = i + 1; end < len; end++) {
				c = lgetc(lp, end);
				if (!isdigit(c) && c != '.' && c != ':')
					break;
			}
			/*
			 * Not 10ms, 3rd or a version as 5.0-rc1.  A #
			 * ends a number but is part of such a word.
			 */
			if (end == len || strchr(" \t,]}#", c) != NULL)
				setattrs(attr, i, end - i, SYN_NUMBER);
			else
				while (end < len && strchr(" \t,]}",
				    lgetc(lp, end)) == NULL)
					end++;
			i = end - 1;
			c = ' ';
			continue;
		}
		if (c == '~' && (i + 1 == len ||
		    strchr(" ,]}", lgetc(lp, i + 1)) != NULL)) {
			setattr(attr, i, SYN_TYPE);
			continue;
		}
		for (w = yaml_words; *w != NULL; w++) {
			end = i + strlen(*w);
			if (matchat(lp, i, *w) == 0)
				continue;
			if (end < len && strchr(" ,]}", lgetc(lp, end)) == NULL)
				continue;
			setattrs(attr, i, end - i, SYN_TYPE);
			i = end - 1;
			c = ' ';
			break;
		}
	}
	return (0);
}

/*
 * YAML line classifier, used through sy_parse.  Colors the block
 * structure, document markers, list markers and keys, and the
 * values.  The cross-line state is the indent the lines of an open
 * block scalar must have, zero outside one.
 */
static int
yaml_parse(const struct line *lp, int blkind, char *attr)
{
	int	 c, end, i, indent, len;

	len = llength(lp);
	/* a tab is not indentation in YAML, so it counts for nothing */
	for (i = 0; i < len && lgetc(lp, i) == ' '; i++)
		;
	indent = i;

	if (blkind > 0) {
		if (i >= len)
			return (blkind);	/* blank lines stay in */
		if (indent >= blkind) {
			setattrs(attr, 0, len, SYN_STRING);
			return (blkind);
		}
		/* the indent fell back, so the block has ended */
	}
	if (i >= len)
		return (0);
	c = lgetc(lp, i);

	if (c == '#') {
		setattrs(attr, i, len - i, SYN_COMMENT);
		return (0);
	}
	/* the document markers own their line */
	if (matchat(lp, i, "---") != 0 || matchat(lp, i, "...") != 0) {
		setattrs(attr, i, len - i, SYN_HEADING);
		return (0);
	}
	/* a list marker for each level the line opens */
	while (c == '-' && (i + 1 == len || lgetc(lp, i + 1) == ' ')) {
		setattr(attr, i, SYN_NUMBER);
		for (i++; i < len && lgetc(lp, i) == ' '; i++)
			;
		if (i >= len)
			return (0);
		c = lgetc(lp, i);
	}
	if ((end = yaml_colon(lp, i)) > i) {
		setattrs(attr, i, end - i, SYN_KEYWORD);
		indent = i;		/* a block belongs to the key, not
					 * to the dash that may precede it */
		i = end + 1;
	}
	return (yaml_value(lp, i, indent, attr));
}
#endif

#ifdef MODE_JSON
/*
 * JSON classifier, used through sy_parse: the key of a pair, told
 * from a string by the colon after it, numbers, the words true,
 * false and null, and the // and block comments of JSONC.  The
 * generic rules would do but for the key, which sits anywhere on a
 * line, where the lead hook cannot reach.  The cross-line state is
 * an open block comment.
 */
static const char *json_words[] = {
	"true", "false", "null",
	NULL
};

static int
json_parse(const struct line *lp, int incom, char *attr)
{
	const char	**w;
	int	 c, cls, i, j, len, n;

	len = llength(lp);
	i = 0;
	while (i < len) {
		if (incom) {
			for (j = i; j < len && !(lgetc(lp, j) == '*' &&
			    j + 1 < len && lgetc(lp, j + 1) == '/'); j++)
				;
			if (j < len) {
				j += 2;
				incom = 0;
			}
			setattrs(attr, i, j - i, SYN_COMMENT);
			i = j;
			continue;
		}
		c = lgetc(lp, i);
		if (c == '"') {
			for (j = i + 1; j < len && lgetc(lp, j) != '"'; j++)
				if (lgetc(lp, j) == '\\')
					j++;
			if (j < len)
				j++;
			if (attr != NULL) {
				for (n = j; n < len && isblank(lgetc(lp, n)); n++)
					;
				cls = n < len && lgetc(lp, n) == ':' ?
				    SYN_KEYWORD : SYN_STRING;
				setattrs(attr, i, j - i, cls);
			}
			i = j;
		} else if (c == '-' || isdigit(c)) {
			for (j = i + 1; j < len &&
			    strchr("0123456789.eE+-", lgetc(lp, j)) != NULL; j++)
				;
			setattrs(attr, i, j - i, SYN_NUMBER);
			i = j;
		} else if (isalpha(c)) {
			for (j = i; j < len && isalpha(lgetc(lp, j)); j++)
				;
			n = j - i;
			if (attr != NULL)
				for (w = json_words; *w != NULL; w++)
					if (matchat(lp, i, *w) == n) {
						setattrs(attr, i, n, SYN_TYPE);
						break;
					}
			i = j;
		} else if (c == '/' && i + 1 < len && lgetc(lp, i + 1) == '/') {
			setattrs(attr, i, len - i, SYN_COMMENT);
			break;
		} else if (c == '/' && i + 1 < len && lgetc(lp, i + 1) == '*') {
			setattrs(attr, i, 2, SYN_COMMENT);
			i += 2;
			incom = 1;
		} else
			i++;
	}
	return (incom);
}
#endif

#ifdef MODE_NROFF
/* The mdoc macros that are called when they stand as an argument. */
static const char mdoc_callable[] =
    " Ac Ad An Ao Ap Aq Ar At Bc Bo Bq Brc Bro Brq Bsx Bx Cd Cm Dc Do Dq"
    " Dv Dx Ec Em En Eo Er Es Ev Fa Fc Fl Fn Fr Ft Fx Ic In Li Lk Ms Mt"
    " Nm No Ns Nx Oc Oo Op Ot Ox Pa Pc Po Pq Qc Ql Qo Qq Sc So Sq Sx Sy"
    " Ta Tn Ux Va Vt Xc Xo Xr ";

/*
 * Length of the escape that starts with the backslash at i: \(em and
 * \[em] name a character, and \fB, \f(CW, \*(lq and their like take a
 * name the same way.  Any other is the one character.
 */
static int
roff_escape(const struct line *lp, int i)
{
	int	 c, j = i + 1, len = llength(lp);

	if (j >= len)
		return (1);
	c = lgetc(lp, j);
	if (c != '\0' && strchr("*FMVYfgkmns", c) != NULL && j + 1 < len)
		c = lgetc(lp, ++j);
	if (c == '(')
		j += 2;
	else if (c == '[')
		j = scanto(lp, j, ']');
	j++;
	return ((j < len ? j : len) - i);
}

/*
 * Nroff, as written for a manual page.  A line that starts with a dot
 * or a quote is a request or a macro: its name is a keyword, and the
 * text of a section heading stands out.  On an mdoc line the macros
 * called among the arguments are types, since a word that happens to
 * name one is called too.  Escapes are colored anywhere, and \" starts
 * a comment.  No state crosses a line: the one returned marks the
 * line as a request, which filling must leave on a line of its own.
 */
static int
nroff_parse(const struct line *lp, int state, char *attr)
{
	char	 word[8];
	int	 c, head = 0, i = 0, j, len = llength(lp), mdoc = 0, req;

	req = len > 0 && (lgetc(lp, 0) == '.' || lgetc(lp, 0) == '\'');
	state = req ? NROFF_REQUEST : 0;
	if (attr == NULL)
		return (state);
	if (req) {
		for (i = 1; i < len && isblank(lgetc(lp, i)); i++)
			;
		for (j = i; j < len && !isspace(lgetc(lp, j)) &&
		    lgetc(lp, j) != '\\'; j++)
			;
		/* a comment on its own line, dot and all */
		if (j == i && matchat(lp, j, "\\\"")) {
			setattrs(attr, 0, len, SYN_COMMENT);
			return (state);
		}
		setattrs(attr, 0, j, SYN_KEYWORD);
		mdoc = j - i >= 2 && isupper(lgetc(lp, i)) &&
		    islower(lgetc(lp, i + 1));
		head = j - i == 2 && lgetc(lp, i) == 'S' &&
		    strchr("HhSs", lgetc(lp, i + 1)) != NULL;
		if (head)
			setattrs(attr, j, len - j, SYN_HEADING);
		i = j;
	}
	for (; i < len; i = j) {
		c = lgetc(lp, i);
		j = i + 1;
		if (c == '\\') {
			if (j < len && (lgetc(lp, j) == '"' ||
			    lgetc(lp, j) == '#')) {
				setattrs(attr, i, len - i, SYN_COMMENT);
				break;
			}
			j = i + roff_escape(lp, i);
			setattrs(attr, i, j - i, SYN_PREPROC);
		} else if (!req || head)
			continue;
		else if (c == '"') {
			j = scanto(lp, j, '"');
			if (j < len)
				j++;
			setattrs(attr, i, j - i, SYN_STRING);
		} else if (mdoc && isupper(c) && isspace(lgetc(lp, i - 1))) {
			while (j < len && isalnum(lgetc(lp, j)))
				j++;
			if (j - i > 3 || (j < len && !isspace(lgetc(lp, j))))
				continue;
			(void)snprintf(word, sizeof(word), " %.*s ", j - i,
			    ltext(lp) + i);
			if (strstr(mdoc_callable, word) != NULL)
				setattrs(attr, i, j - i, SYN_TYPE);
		}
	}
	return (state);
}
#endif

#ifdef MODE_YANG
static const char *yang_keywords[] = {
	"action", "anydata", "anyxml", "argument", "augment", "base",
	"belongs-to", "bit", "case", "choice", "config", "contact",
	"container", "default", "description", "deviate", "deviation",
	"enum", "error-app-tag", "error-message", "extension", "feature",
	"fraction-digits", "grouping", "identity", "if-feature", "import",
	"include", "input", "key", "leaf", "leaf-list", "length", "list",
	"mandatory", "max-elements", "min-elements", "modifier", "module",
	"must", "namespace", "notification", "ordered-by", "organization",
	"output", "path", "pattern", "position", "prefix", "presence",
	"range", "reference", "refine", "require-instance", "revision",
	"revision-date", "rpc", "status", "submodule", "type", "typedef",
	"unique", "units", "uses", "value", "when", "yang-version",
	"yin-element",
	NULL
};

/*
 * Whether the n bytes at i are a number, or a range of them.
 */
static int
yang_number(const struct line *lp, int i, int n)
{
	int	 end = i + n;

	if (lgetc(lp, i) == '-')
		i++;
	if (i == end || !isdigit(lgetc(lp, i)))
		return (0);
	for (; i < end; i++)
		if (!isdigit(lgetc(lp, i)) && lgetc(lp, i) != '.')
			return (0);
	return (1);
}

/*
 * YANG classifier, used through sy_parse.  A word is a keyword only
 * where a statement starts, and what follows up to the ; or { is
 * its argument, so a leaf named type is a name.  A word with a
 * prefix in the keyword's place is the use of an extension.  The
 * cross-line state is the open comment or string, by the YANG_* of
 * def.h, and YANG_ARG past the keyword.
 */
static int
yang_parse(const struct line *lp, int st, char *attr)
{
	const char	**kw;
	int	 c, i, j, len, lex, n, q, type = 0;

	len = llength(lp);
	lex = st & YANG_LEX;
	st &= YANG_ARG;
	i = 0;
	while (i < len) {
		c = lgetc(lp, i);
		if (lex == YANG_COMMENT) {
			for (j = i; j < len && !matchat(lp, j, "*/"); j++)
				;
			if (j < len) {
				j += 2;
				lex = 0;
			}
			setattrs(attr, i, j - i, SYN_COMMENT);
			i = j;
		} else if (lex != 0) {
			q = lex == YANG_DQUOTE ? '"' : '\'';
			for (j = i; j < len && lgetc(lp, j) != q; j++)
				if (q == '"' && lgetc(lp, j) == '\\')
					j++;
			if (j < len) {
				j++;
				lex = 0;
			} else
				j = len;
			setattrs(attr, i, j - i, SYN_STRING);
			i = j;
		} else if (c == '"' || c == '\'') {
			setattr(attr, i++, SYN_STRING);
			lex = c == '"' ? YANG_DQUOTE : YANG_SQUOTE;
			st = YANG_ARG;
		} else if (matchat(lp, i, "//")) {
			setattrs(attr, i, len - i, SYN_COMMENT);
			break;
		} else if (matchat(lp, i, "/*")) {
			setattrs(attr, i, 2, SYN_COMMENT);
			i += 2;
			lex = YANG_COMMENT;
		} else if (c == ';' || c == '{' || c == '}') {
			st = type = 0;
			i++;
		} else if (isspace(c)) {
			i++;
		} else {
			for (j = i + 1; j < len; j++) {
				c = lgetc(lp, j);
				if (isspace(c) || c == ';' || c == '{' ||
				    c == '}' || (c == '/' &&
				    (matchat(lp, j, "//") ||
				    matchat(lp, j, "/*"))))
					break;
			}
			n = j - i;
			if (attr == NULL) {
				/* only the state is wanted */
			} else if (!st) {
				for (kw = yang_keywords; *kw != NULL; kw++)
					if (matchat(lp, i, *kw) == n)
						break;
				if (*kw != NULL) {
					setattrs(attr, i, n, SYN_KEYWORD);
					type = strcmp(*kw, "type") == 0;
				} else if (memchr(ltext(lp) + i, ':', n) != NULL)
					setattrs(attr, i, n, SYN_PREPROC);
			} else if (type || matchat(lp, i, "true") == n ||
			    matchat(lp, i, "false") == n)
				setattrs(attr, i, n, SYN_TYPE);
			else if (yang_number(lp, i, n))
				setattrs(attr, i, n, SYN_NUMBER);
			st = YANG_ARG;
			i = j;
		}
	}
	return (st | lex);
}
#endif

/*
 * The SYN_* class of byte o of lp by the buffer's rules; past the
 * end of the line, of the text that would follow it: SYN_COMMENT in
 * an open comment, SYN_STRING in an open string.
 */
int
syn_class(struct buffer *bp, struct line *lp, int o)
{
	const struct syntax	*sy;
	char	 attr[llength(lp) + 1];
	int	 st;

	if ((sy = syntax_lookup(bp)) == NULL)
		return (SYN_NONE);
	st = syn_parse(sy, lp, syn_state(sy, bp, lp), attr);
	if (o < llength(lp))
		return (attr[o]);
	return (st == 1 ? SYN_COMMENT : st >= 2 ? SYN_STRING : SYN_NONE);
}

/*
 * The multiline comment state at the start of line stop, found by
 * scanning the buffer from the top.
 */
int
syn_state(const struct syntax *sy, struct buffer *bp, struct line *stop)
{
	struct line	*lp;
	int	 incom = 0;

	if (sy->sy_stateless || (sy->sy_mcs == NULL &&
	    sy->sy_mstr[0] == NULL && sy->sy_parse == NULL))
		return (0);
	for (lp = bfirstlp(bp); lp != stop && lp != bp->b_headp;
	     lp = lforw(lp))
		incom = syn_parse(sy, lp, incom, NULL);
	return (incom);
}
