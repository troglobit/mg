# Written by Joachim Wiberg <troglobit@gmail.com> and put in the public domain.
AUTOMAKE_OPTIONS = subdir-objects
if DOCS
doc_DATA         = README
endif

bin_PROGRAMS     = mg
mg_SOURCES       = autosave.c basic.c bell.c buffer.c check.c cinfo.c conflict.c	\
		   dabbrev.c							\
		   dir.c editorconfig.c					\
		   display.c echo.c						\
		   extend.c file.c fileio.c funmap.c interpreter.c		\
		   kbd.c keymap.c line.c macro.c main.c match.c		\
		   link.c lock.c modes.c mouse.c outline.c paste.c						\
		   paragraph.c rect.c region.c register.c search.c spawn.c	\
		   tty.c ttyio.c ttykbd.c					\
		   ttydef.h undo.c utf8.c util.c version.c window.c word.c	\
		   visual.c yank.c						\
		   chrdef.h def.h funmap.h kbd.h key.h macro.h pathnames.h
mg_SOURCES      += queue.h tree.h
mg_SOURCES      += extensions.c

EXTRA_DIST       = genwidth.py

mg_CFLAGS        = -W -Wall -Wextra -Wno-unused-parameter
mg_CFLAGS       += -D_GNU_SOURCE -DDATADIR=\"$(pkgdatadir)\" -DDOCDIR=\"$(docdir)\"
if TINY
mg_CFLAGS       += -fomit-frame-pointer -fdata-sections -ffunction-sections	\
		   -fno-stack-protector -fno-asynchronous-unwind-tables -flto	\
		   -fmerge-all-constants -fno-ident -finline-small-functions	\
		   -Wl,--gc-sections -Wl,-z,norelro -Wl,--hash-style=gnu	\
		   -Wl,--build-id=none $(TINY_FLAGS)
endif
mg_LDADD         = $(LIBS) $(LIBOBJS)

#
# More or less standalone extensions.
#
if AUTOEXEC
mg_SOURCES     += autoexec.c
endif
if AUTOREVERT
mg_SOURCES     += autorevert.c
endif
if CMODE
mg_SOURCES     += cmode.c
endif
if COMPILE
mg_SOURCES     += grep.c
endif
if CSCOPE
mg_SOURCES     += cscope.c
endif
if CTAGS
mg_SOURCES     += tags.c
endif
if DIRED
mg_SOURCES     += dired.c
endif
if HELP
mg_SOURCES     += help.c
endif
if VC
mg_SOURCES     += vc.c
endif
if PROJECT
mg_SOURCES     += project.c
endif
if MENU
mg_SOURCES     += menu.c
endif
if IDO
mg_SOURCES     += ido.c
endif
if REGEX
mg_SOURCES     += re_search.c
endif
if MGLOG
mg_SOURCES     += log.c log.h
endif
if SYNTAX
mg_SOURCES     += syntax.c comment.c
endif

#
# The file modes, see --with-modes
#
if MODE_AWK
mg_SOURCES     += awkmode.c
endif
if MODE_CMAKE
mg_SOURCES     += cmakemode.c
endif
if MODE_CONF
mg_SOURCES     += confmode.c
endif
if MODE_DIFF
mg_SOURCES     += diffmode.c
endif
if MODE_DTS
mg_SOURCES     += dtsmode.c
endif
if MODE_GIT
mg_SOURCES     += gitmode.c
endif
if MODE_GO
mg_SOURCES     += gomode.c
endif
if MODE_HEXL
mg_SOURCES     += hexlmode.c
endif
if MODE_JSON
mg_SOURCES     += jsonmode.c
endif
if MODE_KCONFIG
mg_SOURCES     += kconfigmode.c
endif
if MODE_M4
mg_SOURCES     += m4mode.c
endif
if MODE_MAKE
mg_SOURCES     += mkmode.c
endif
if MODE_MARKDOWN
mg_SOURCES     += mdmode.c
endif
if MODE_NROFF
mg_SOURCES     += nroffmode.c
endif
if MODE_ORG
mg_SOURCES     += orgmode.c
endif
if MODE_PYTHON
mg_SOURCES     += pymode.c
endif
if MODE_RST
mg_SOURCES     += rstmode.c
endif
if MODE_SH
mg_SOURCES     += shmode.c
endif
if MODE_TEXT
mg_SOURCES     += textmode.c
endif
if MODE_YAML
mg_SOURCES     += yamlmode.c
endif
if MODE_YANG
mg_SOURCES     += yangmode.c
endif

#
# Building w/o terminfo/termcap/curses/ncurses
#
if NOCURSES
mg_SOURCES     += ansi.c ansi.h
endif
