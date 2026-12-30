# Written by Joachim Wiberg <troglobit@gmail.com> and put in the public domain.
m4_define([MG_MODES], [awk cmake conf diff dts git go hexl json kconfig m4 make markdown nroff org python rst sh text yaml yang])
AC_INIT([Mg], [5.1-dev], [https://github.com/troglobit/mg/issues], [mg])
AC_CONFIG_AUX_DIR(build-aux)
AM_INIT_AUTOMAKE([1.11 foreign])
AM_SILENT_RULES([yes])

AC_CONFIG_SRCDIR([src/main.c])
AC_CONFIG_HEADERS([src/config.h])
AC_CONFIG_FILES([Makefile doc/Makefile src/Makefile])

AC_PROG_CC
AC_PROG_INSTALL

AC_CHECK_HEADERS([pty.h utmp.h wctype.h])
AC_CANONICAL_HOST

# Check build host, DragonFly BSD uses priv
case $host_os in
    *dragonfly*)
        LIBS="$LIBS -L/usr/lib/priv"
        CPPFLAGS="$CPPFLAGS -I/usr/include/priv/ncurses"
        ;;
    *netbsd*)
        CPPFLAGS="$CPPFLAGS -D_OPENBSD_SOURCE"
        ;;
    *solaris*)
	LIBS="$LIBS -lsocket -lnsl"
	CPPFLAGS="$CPPFLAGS -DBSD_COMP -D__EXTENSIONS__"
	;;
    *)
        ;;
esac

# Check for library functions
AC_CHECK_LIB([util], [fparseln])
AC_CHECK_LIB([util], [login_tty])
AC_CHECK_LIB([util], [openpty])

# Check for usually missing API's, which we can replace
AC_REPLACE_FUNCS([fparseln futimens login_tty openpty reallocarray recallocarray shquote strlcpy strlcat strtonum])
AC_CONFIG_LIBOBJ_DIR([lib])

# Check for configured features
AC_ARG_ENABLE(size-optimizations,
	AS_HELP_STRING([--enable-size-optimizations], [Optimize for size, try real hard]))

AC_ARG_ENABLE(autoexec, AS_HELP_STRING([--disable-autoexec], [Disable auto-execute support]))
AC_ARG_ENABLE(autorevert, AS_HELP_STRING([--disable-autorevert], [Disable auto-revert-mode and tail mode]))
AC_ARG_ENABLE(cmode,    AS_HELP_STRING([--disable-cmode],    [Disable C-mode support]))
AC_ARG_ENABLE(compile,  AS_HELP_STRING([--disable-compile],  [Disable C compile & grep mode, used by C-mode]))
AC_ARG_ENABLE(cscope,   AS_HELP_STRING([--disable-cscope],   [Disable Cscope support]))
AC_ARG_ENABLE(ctags,    AS_HELP_STRING([--disable-ctags],    [Disable ctags(1) support, required by Cscope]))
AC_ARG_ENABLE(dired,    AS_HELP_STRING([--disable-dired],    [Disable directory editor]))
AC_ARG_ENABLE(help,     AS_HELP_STRING([--disable-help],     [Disable C-h help, quick help and tutorial]))
AC_ARG_ENABLE(ido,      AS_HELP_STRING([--disable-ido],      [Disable ido-mode, substring matching at prompts]))
AC_ARG_ENABLE(menu,     AS_HELP_STRING([--disable-menu],     [Disable the menu bar, on F10]))
AC_ARG_ENABLE(primary,  AS_HELP_STRING([--disable-primary],  [Kills go to the clipboard only, not the primary selection]))
AC_ARG_ENABLE(project,  AS_HELP_STRING([--disable-project],  [Disable C-c p project commands]))
AC_ARG_ENABLE(regexp,   AS_HELP_STRING([--disable-regexp],   [Disable full regexp search]))
AC_ARG_ENABLE(syntax,   AS_HELP_STRING([--disable-syntax],   [Disable syntax highlighting and comment-dwim]))
AC_ARG_ENABLE(togglenl, AS_HELP_STRING([--disable-togglenl], [Disable toggle-newline-prompt extension]))
AC_ARG_ENABLE(vc,       AS_HELP_STRING([--disable-vc],       [Disable C-x v version control, for git]))
AC_ARG_ENABLE(all,      AS_HELP_STRING([--disable-all],      [Disable all optional features]))

AC_ARG_WITH(modes,
	AS_HELP_STRING([--with-modes=LIST], [File modes to build, from: ]MG_MODES[, default: all]),
	[modes=$withval], [modes=all])

AC_ARG_WITH(startup,
        AS_HELP_STRING([--with-startup=FILE], [If ~/.mg is missing, default: $sysconfdir/mg]),
	[startup=$withval], [startup="$sysconfdir/mg"])

AC_ARG_WITH(mglog,
	AS_HELP_STRING([--with-mglog], [Enable debugging to log file, default: ./log/*.log]),
	[with_mglog=$withval], [with_mglog='no'])

AC_ARG_WITH(docs,
     AS_HELP_STRING([--without-docs], [Skip installation of documenation & manual]),
     [with_docs=$withval], [with_docs='yes'])

AC_ARG_WITH(curses,
     AS_HELP_STRING([--without-curses], [Build without curses/termcap, default: auto]),
     [with_curses=$withval], [with_curses='yes'])

AC_ARG_WITH(tutorial,
     AS_HELP_STRING([--without-tutorial], [Skip installation of $datadir/mg/tutorial.gz]),
     [with_tutorial=$withval], [with_tutorial='yes'])

# Check for a termcap compatible library
AS_IF([test "x$with_curses" = "xyes" -o "x$with_curses" = "xauto"], [
	AC_CHECK_LIB(ncurses, tgoto, , [
		AC_CHECK_LIB(curses, tgoto, , [
			AC_CHECK_LIB(tinfo, tgoto, , [
				AC_CHECK_LIB(termcap, tgoto,, [have_tcap=no])
			])
		])
	])
])

AS_IF([test "x$with_curses" != "xno"], [
	AS_IF([test "x$have_tcap" = "xno" ], [
		with_curses="no"
		curses_status="(not installed)"
		AC_DEFINE([WITHOUT_CURSES], [1], [Fallback since termcap/curses are not installed])
	], [
		# A termcap lib with tgoto() exists, now check for term.h, not
		# termcap.h, because reasons ... on Solaris we need to check for
		# ncurses/curses.h first, because term.h is not standalone.
	        AC_CHECK_HEADERS([ncurses/curses.h],, [
			AC_CHECK_HEADERS([term.h],, [
				AC_MSG_ERROR([Cannot find term.h, install Ncurses, or build --without-curses])
			])
		])
	])
], [
	AC_DEFINE([WITHOUT_CURSES], [1], [Set when built without curses/ncurses])
])

# If all features are to be disabled, do that here
AS_IF([test "x$enable_all" = "xno"],
	enable_autoexec="no"
	enable_autorevert="no"
	enable_cmode="no"
	enable_compile="no"
	enable_cscope="no"
	enable_ctags="no"
	enable_dired="no"
	enable_help="no"
	enable_ido="no"
	enable_menu="no"
	enable_project="no"
	enable_regexp="no"
	enable_togglenl="no"
	enable_syntax="no"
	enable_vc="no"
	modes="no"
	startup="no")

# Enable features
AS_IF([test "x$enable_size_optimizations" = "xyes"],
	enable_tiny="yes"
	tiny_help="(try upx for reducing size even more)"
	CFLAGS="-g -Os"
	AC_DEFINE(TINY, 1, [Enable extreme size optimizations]),
	enable_tiny="no")

# A position independent executable has a relocation for every pointer
# in a table, and mg is full of those: commands, keymaps and keywords.
# Without PIE they are not needed.  Where the toolchain cannot do that,
# packing them saves nearly as much.
TINY_FLAGS=
AS_IF([test "x$enable_tiny" = "xyes"], [
	for flags in "-fno-pie -no-pie" "-Wl,-z,pack-relative-relocs"; do
		AC_MSG_CHECKING([whether the linker takes $flags])
		save_CFLAGS="$CFLAGS"
		CFLAGS="$CFLAGS -Werror $flags"
		AC_LINK_IFELSE([AC_LANG_PROGRAM([], [])], [ok=yes], [ok=no])
		CFLAGS="$save_CFLAGS"
		AC_MSG_RESULT([$ok])
		AS_IF([test "x$ok" = "xyes"], [TINY_FLAGS="$flags"; break])
	done])
AC_SUBST(TINY_FLAGS)

AS_IF([test "x$enable_autoexec" != "xno"], enable_autoexec="yes"
	AC_DEFINE(ENABLE_AUTOEXEC, 1, [Enable auto-exec support]))

AS_IF([test "x$enable_autorevert" != "xno"], enable_autorevert="yes"
	AC_DEFINE(ENABLE_AUTOREVERT, 1, [Enable auto-revert-mode and tail mode]))

AS_IF([test "x$enable_cmode" != "xno"], enable_cmode="yes"
	AC_DEFINE(ENABLE_CMODE, 1, [Enable C programming mode, OpenBSD KNF]))

AS_IF([test "x$enable_compile" != "xno"], enable_compile="yes"
	AC_DEFINE(ENABLE_COMPILE_GREP, 1, [Enable C compile mode, M-x compile]))

# Cscope needs ctags, so going without ctags means going without cscope
AS_IF([test "x$enable_ctags" = "xno"], [
	AS_IF([test "x$enable_cscope" = "xyes"],
		AC_MSG_WARN([cscope needs ctags, building without cscope]))
	enable_cscope="no"])

AS_IF([test "x$enable_cscope" != "xno"], enable_cscope="yes"
	AC_DEFINE(CSCOPE, 1, [Enable Cscope programming tool]))

AS_IF([test "x$enable_ctags" != "xno"], enable_ctags="yes"
	AC_DEFINE(ENABLE_CTAGS, 1, [Enable ctags(1) support]))

AS_IF([test "x$enable_dired" != "xno"], enable_dired="yes"
	AC_DEFINE(ENABLE_DIRED, 1, [Enable dired, the directory editor]))

AS_IF([test "x$enable_help" != "xno"], enable_help="yes"
	AC_DEFINE(ENABLE_HELP, 1, [Enable the C-h help commands]),
	with_tutorial="no")

AS_IF([test "x$enable_regexp" != "xno"], enable_regexp="yes"
	AC_DEFINE(REGEX, 1, [Enable regexp search support]))

AS_IF([test "x$enable_project" != "xno"], enable_project="yes"
	AC_DEFINE(ENABLE_PROJECT, 1, [Enable C-c p project commands]))

AS_IF([test "x$enable_vc" != "xno"], enable_vc="yes"
	AC_DEFINE(ENABLE_VC, 1, [Enable C-x v version control, for git]))

AS_IF([test "x$enable_primary" != "xno"], enable_primary="yes"
	AC_DEFINE(ENABLE_PRIMARY, 1, [clipboard-mode sets the primary selection too]))

AS_IF([test "x$enable_togglenl" != "xno"], enable_togglenl="yes"
	AC_DEFINE(TOGGLENL, 1, [Enable toggle-newline-prompt support]))

AS_IF([test "x$enable_syntax" != "xno"], enable_syntax="yes"
	AC_DEFINE(ENABLE_SYNTAX, 1, [Enable syntax highlighting]))

AS_IF([test "x$enable_ido" != "xno"], enable_ido="yes"
	AC_DEFINE(ENABLE_IDO, 1, [Enable ido-mode at the prompts]))

AS_IF([test "x$enable_menu" != "xno"], enable_menu="yes"
	AC_DEFINE(ENABLE_MENU, 1, [Enable the menu bar]))

# The file modes, all by default, given as a list with spaces or commas
AS_CASE(["$modes"],
	[yes|all], [modes="MG_MODES"],
	[no|none], [modes=""])
modes=`echo "$modes" | tr ',' ' '`
for mg_m in $modes; do
	AS_CASE([" MG_MODES "], [*" $mg_m "*], [],
		[AC_MSG_ERROR([Unknown mode in --with-modes: $mg_m])])
done
m4_foreach_w([mg_mode], MG_MODES, [
	AS_CASE([" $modes "], [*" mg_mode "*], [mg_on=yes], [mg_on=no])
	AS_IF([test "x$mg_on" = "xyes"],
		[AC_DEFINE(m4_toupper([MODE_]mg_mode), 1, [Build the ]mg_mode[ file mode])])
	AM_CONDITIONAL(m4_toupper([MODE_]mg_mode), [test "x$mg_on" = "xyes"])
])

AS_IF([test "x$startup" != "xno"], [
	AS_IF([test "x$startup" = "xyes"], [
		AC_MSG_ERROR([Must supply argument])])
	dnl Expand ${prefix} et al. so config.h gets a fully qualified path,
	dnl prefix is NONE until AC_OUTPUT when --prefix is not given
	save_prefix=$prefix
	test "x$prefix" = "xNONE" && prefix=$ac_default_prefix
	startup=$(eval echo "$startup")
	prefix=$save_prefix
	AC_DEFINE_UNQUOTED(STARTUPFILE, "$startup", [Init file to run if ~/.mg is missing])])

AS_IF([test "x$with_mglog" != "xno"],
	AC_DEFINE_UNQUOTED(MGLOG, "$with_mglog", [Debug logging of mg internals]))

# Control build with automake flags
AM_CONDITIONAL(REGEX,    [test "x$enable_regexp"   = "xyes"])
AM_CONDITIONAL(SYNTAX,   [test "x$enable_syntax"   = "xyes"])
AM_CONDITIONAL(AUTOEXEC, [test "x$enable_autoexec" = "xyes"])
AM_CONDITIONAL(AUTOREVERT, [test "x$enable_autorevert" = "xyes"])
AM_CONDITIONAL(CMODE,    [test "x$enable_cmode"    = "xyes"])
AM_CONDITIONAL(COMPILE,  [test "x$enable_compile"  = "xyes"])
AM_CONDITIONAL(CSCOPE,   [test "x$enable_cscope"   = "xyes"])
AM_CONDITIONAL(CTAGS,    [test "x$enable_ctags"    = "xyes"])
AM_CONDITIONAL(DIRED,    [test "x$enable_dired"    = "xyes"])
AM_CONDITIONAL(HELP,     [test "x$enable_help"     = "xyes"])
AM_CONDITIONAL(IDO,      [test "x$enable_ido"      = "xyes"])
AM_CONDITIONAL(MENU,     [test "x$enable_menu"     = "xyes"])
AM_CONDITIONAL(PROJECT,  [test "x$enable_project"  = "xyes"])
AM_CONDITIONAL(TINY,     [test "x$enable_tiny"     = "xyes"])
AM_CONDITIONAL(VC,       [test "x$enable_vc"       = "xyes"])
AM_CONDITIONAL(MGLOG,    [test "x$with_mglog"     != "xno"])
AM_CONDITIONAL(DOCS,     [test "x$with_docs"      != "xno"])
AM_CONDITIONAL(NOCURSES, [test "x$with_curses"     = "xno"])
AM_CONDITIONAL(TUTOR,    [test "x$with_tutorial"  != "xno"])

# Generate all files
AC_OUTPUT

# Expand directories for configuration summary, unexpanded defaults:
# sysconfdir  => ${prefix}/etc
# runstatedir => ${localstatedir}/run
AS_IF([test "x$prefix" = "x" ],	[PREFIX="/"], [PREFIX=`eval echo $prefix`])
datadir=$datadir/mg
SYSCONFDIR=`eval echo $sysconfdir`
DATADIR=`eval echo $datadir`
DOCDIR=`eval echo $docdir`
STARTUP=`eval echo $startup`

cat <<EOF

------------------ Summary ------------------
 $PACKAGE_NAME version $PACKAGE_VERSION
  Prefix.........: $PREFIX
  Sysconfdir.....: $SYSCONFDIR
  Datadir........: $DATADIR
  Docdir.........: $DOCDIR
  Fallback ~/.mg.: $STARTUP
  C Compiler.....: $CC $CFLAGS $CPPFLAGS $LDFLAGS $LIBS
  Size optimize..: $enable_tiny $tiny_help
  Termcap/curses.: $with_curses $curses_status

 Optional features:
  MGLOG..........: $with_mglog
  doc/ & man/....: $with_docs
  tutorial.gz....: $with_tutorial
  autoexec.......: $enable_autoexec
  autorevert.....: $enable_autorevert
  cmode..........: $enable_cmode
  compile mode...: $enable_compile
  cscope.........: $enable_cscope
  ctags..........: $enable_ctags
  dired..........: $enable_dired
  help...........: $enable_help
  ido-mode.......: $enable_ido
  menu bar.......: $enable_menu
  primary sel....: $enable_primary
  project........: $enable_project
  regexp.........: $enable_regexp
  syntax.........: $enable_syntax
  file modes.....: ${modes:-no}
  toggle newline.: $enable_togglenl
  vc, for git....: $enable_vc

------------- Compiler version --------------
$($CC --version || true)
---------------------------------------------

Check the above options and compile with:
 ${MAKE-make}

EOF
