Micro (GNU) Emacs
=================
[![License Badge][]][License] [![Release Badge][]][Release] [![GitHub Status][]][GitHub] [![Coverity Status][]][Coverity Scan]

Contents
--------
<a href="doc/mg.png"><img align="right" src="doc/mg.png" width=500 title="mg in action"></a>

* [Introduction](#introduction)
* [Usage](#usage)
* [Building](#building)
* [Docker](#docker)
* [History](#history)
* [Origin & Features](#origin--features)

Introduction
------------

Mg is a [Micro Emacs][] clone created in 1987, based on the original
[MicroEMACS][] v30 released by Dave Conroy in 1985.  The name, "Micro
GNU Emacs", was disputed early on by the FSF, so today it simply goes by
`mg`.  This software is fully free and in the public domain.

The intention is to be a small, fast, and portable Emacs-like editor for
users who cannot, or do not want to, run the real Emacs for one reason
or another.  Compatibility with GNU Emacs is key for Mg, separating it
from other [ErsatzEmacs][] clones, because there should never be any
reason to learn more than one Emacs flavor.

For a brief overview to what differs between [upstream][] OpenBSD Mg and what
features this project has added, [see below](#origin--features).

> [!TIP]
> Try the [latest release](https://github.com/troglobit/mg/releases/latest),
> use the tarball with a version in the name and a sha256 checksum next to it,
> avoid GitHub generated links!  Releases come with a `configure` script, so
> you don't need autotools.  Only a C compiler, `make` and you're set to go.

Usage
-----

When Emacs was born keyboards had a `Meta` key.  Accessing functions
with `Meta` combinations today is usually the same as holding down the
`Alt` key, or tapping `Esc` once.

Other editors use short forms like `Ctrl-V` or `^V`, in Emacs this is
written `C-v`.  Some usage examples:

| **Key** | **Short** | **Example** | **Description**                       |
|---------|-----------|-------------|---------------------------------------|
| Meta    | M-        | M-x         | Hold down `Alt` and tap `x`           |
| Ctrl    | C-        | C-g         | Hold down `Ctrl` and tap `g`          |
| Ctrl    | C-        | C-x C-c     | Hold down `Ctrl` then tap `x` and `c` |

To access the built-in Quick Help, press `C-h q`, meaning: hold down
`Ctrl` and tap `h`, then release `Ctrl` and tap `q`.  The `-` has a
meaning, as you can see.

Building
--------

This project is completely self hosting.  However, by default you need a
termcap library, like [Ncurses][], to provide APIs like: `setupterm()`,
`tgoto()`, and `tputs()`.

> [!TIP]
> See below for how to *build without Ncurses*.

### With termcap/terminfo/curses

On recent Debian/Ubuntu based systems `libtinfo-dev` can be used, on
older ones the include file `term.h` is missing, so `libncurses-dev`
must be used instead:

    sudo apt install libtinfo-dev

or

    sudo apt install libncurses-dev

On other systems you have to install the full Ncurses library instead,
on RHEL, CentOS, and Fedora:

    sudo yum install ncurses-devel

or

    sudo dnf install ncurses-devel

On SLES and openSUSE:

    sudo zypper install ncurses-devel

On macOS you need the Xcode command line tools and headers:

    xcode-select --install

Then build Mg from the unpacked release tarball:

    ./configure
    make
    sudo make install

> [!NOTE]
> This installs to `/usr/local/bin`, next to any `mg` from your distro
> in `/usr/bin`.  If UTF-8 text shows up as octal escapes like `\303\251`,
> run `command -v mg` to check which one you are starting.

### Without curses, completely stand-alone

    make clean
    ./configure --without-curses
    make
    sudo make install

### Building from GIT

Users who checked out the source from GitHub must run `./autogen.sh`
first to create the configure script.  This requires GNU autotools to be
installed on the build system.

There are several options to the configure script to disable features,
e.g., to reduce the size, or remove features if you want to be on par
with the official Mg.  By default, all below features are enabled:

    ./configure --help
    [..]
    --disable-autoexec   Disable auto-execute support
    --disable-autorevert Disable auto-revert-mode and tail mode
    --disable-cmode      Disable C-mode support
    --disable-compile    Disable C compile & grep mode, used by C-mode
    --disable-cscope     Disable Cscope support
    --disable-ctags      Disable ctags(1) support, required by Cscope
    --disable-dired      Disable directory editor
    --disable-help       Disable C-h help, quick help and tutorial
    --disable-ido        Disable ido-mode, substring matching at prompts
    --disable-menu       Disable the menu bar, on F10
    --disable-primary    Kills go to the clipboard only, not the primary selection
    --disable-project    Disable C-c p project commands
    --disable-regexp     Disable full regexp search
    --disable-syntax     Disable syntax highlighting and comment-dwim
    --disable-togglenl   Disable toggle-newline-prompt extension (not in OpenBSD)
    --disable-all        Disable all optional features
    [..]
    --with-modes=LIST    File modes to build, default: all
    --without-modes      Build no file modes
    --with-startup=FILE  Init file to run at startup if ~/.mg is missing
    --with-mglog         Enable debugging to log file, default: ./log/*.log
    --without-curses     Build without curses/termcap, default: auto

The file modes are picked with `--with-modes`, a list separated by
commas or spaces.  Each name builds one mode, which is turned on for the
files listed, and can be turned on by hand with its `M-x` command:

| **Name**   | **Mode**            | **Files**                                                                            |
|------------|---------------------|--------------------------------------------------------------------------------------|
| `awk`      | `awk-mode`          | `*.awk`, scripts run by awk, gawk, ...                                               |
| `cmake`    | `cmake-mode`        | `CMakeLists.txt`, `*.cmake`                                                          |
| `conf`     | `conf-mode`         | `*.conf`, `*.ini`, `*.toml`, systemd units, `fstab`, `ssh_config`, `.gitconfig`, ... |
| `diff`     | `diff-mode`         | `*.diff`, `*.patch`, `*.rej`                                                         |
| `dts`      | `dts-mode`          | `*.dts`, `*.dtsi`, `*.dtso`, `*.overlay`, `*.its`                                    |
| `git`      | `git-commit-mode`   | `COMMIT_EDITMSG`, `MERGE_MSG`, `TAG_EDITMSG`, `git-rebase-todo`, ...                 |
|            | `gitignore-mode`    | `.gitignore`, `.dockerignore`, `.git/info/exclude`                                   |
|            | `gitattributes-mode`| `.gitattributes`                                                                     |
| `go`       | `go-mode`           | `*.go`                                                                               |
| `hexl`     | `hexl-mode`         | none, `M-x hexl-mode` or `M-x hexl-find-file` shows the bytes of any file            |
| `json`     | `json-mode`         | `*.json`, `*.jsonc`                                                                  |
| `kconfig`  | `kconfig-mode`      | `Kconfig`, `Kconfig.*`, `Config.in`, `Config.in.*`                                   |
| `m4`       | `m4-mode`           | `configure.ac`, `configure.in`, `*.m4`                                               |
| `make`     | `makefile-mode`     | `Makefile`, `Makefile.am`, `Makefile.in`, `*.mk`, ...                                |
| `markdown` | `markdown-mode`     | `*.md`, `*.markdown`                                                                 |
| `nroff`    | `nroff-mode`        | `*.1` to `*.9`, `*.man`, `*.mdoc`                                                    |
| `org`      | `org-mode`          | `*.org`                                                                              |
| `python`   | `python-mode`       | `*.py`, scripts run by python                                                        |
| `rst`      | `rst-mode`          | `*.rst`, `*.rest`                                                                    |
| `sh`       | `shell-script-mode` | `*.sh`, `.bashrc`, `.profile`, scripts run by sh, bash, ...                          |
| `text`     | `text-mode`         | `*.txt`, `README`, `NEWS`, `TODO`, ...                                               |
| `yaml`     | `yaml-mode`         | `*.yml`, `*.yaml`, `.clang-format`, `.yamllint`                                      |
| `yang`     | `yang-mode`         | `*.yang`                                                                             |

C is not in the list, since C mode has its own switch, `--disable-cmode`,
which also covers `c++-mode` for `*.cc`, `*.cpp`, `*.hpp`, ...
For example, a build with only the modes for a small system's shell
scripts and configuration files:

    ./configure --with-modes=sh,conf

Without `--disable-syntax` the modes color what they recognize; without
syntax highlighting they still set up indentation, tabs and fill for
their files.

To build the smallest possible mg, with many features removed:

    ./configure --disable-all --enable-size-optimizations
    make
    sudo make install-strip

Size optimization builds mg without PIE, since the relocations for it
make up a sixth of the binary.  The price is that the program is not
loaded at a random address.  Leave the option out where that matters
more than the size.

To build a completely static mg with all features:

    ./configure LDFLAGS="-static"
    make
    sudo make install-strip

Docker
------

Alpine Linux based Docker container images are available from GitHub:

    docker pull ghcr.io/troglobit/mg:latest

To edit files from your host's `$HOME`, map it to the container's
`/root` and run:

    docker run -ti -v $HOME:/root ghcr.io/troglobit/mg:latest

This supports reading your `~/.mg` and it even takes arguments on the
command line.  Both quick help and the tutorial are bundled.

History
-------

The history is long and intertwined with other MicroEMACS spin-offs but
goes something like this:

* Nov 15, 1985: MicroEMACS v30 released to mod.sources by Dave G. Conroy
* Mar  3, 1987: First Release (mg1a) via comp.sources.unix
* May 26, 1988: Second release: ([mg2a][]) via comp.sources.misc
* Jan 26, 1992: Linux port released by Charles Hedrick. This version
  later makes its way onto tsx-11, Infomagic, and various other Linux
  repositories.
* Feb 25, 2000: First import into the OpenBSD tree, where it is
  currently maintained with contributions from many others.
* May  8, 2016: Import from OpenBSD 5.9 to [GitHub][repo]
* May 15, 2016: Mg v3.0, first port back to Linux, by Joachim Wiberg
* Jul 22, 2018: Mg v3.1, removed libite dependency, by Joachim Wiberg
* Aug 26, 2018: Mg v3.2, now fully portable[^1], by Joachim Wiberg
* Dec 11, 2019: Mg v3.3, misc fixes and new features from OpenBSD
* Aug 23, 2020: Mg v3.4, new modeline, quick-help, support for gzipped
  files, and building without termcap/[Ncurses][], by Joachim Wiberg
* Oct 17, 2021: Mg v3.5, support for Solaris/Illumos based UNIX systems
  tested on OmniOS and OpenIndiana, sync with Mg from OpenBSD 7.0
* Apr 10, 2023: Mg v3.6, sync with OpenBSD, improved ctags support
* Aug 13, 2023: Mg v3.7, sync with OpenBSD, improved usability
* Jul 10, 2026: Mg v4.0, initial UTF-8 support by Joachim Wiberg
* Sep  7, 2026: Mg v4.1, Unicode 17 support and lots of new modes
* Oct  7, 2026: Mg v4.2, minibuffer editing and history, secure mode
* Oct 12, 2026: Mg v4.3, ido-mode and delete-selection-mode
* Oct 15, 2026: Mg v4.4, auto-revert and tail mode, sentence commands
* Oct 21, 2026: Mg v4.5, rectangles, registers, git commit and patch support
* Nov  1, 2026: Mg v4.6, git version control, Emacs tags, xref and cscope
* Nov 11, 2026: Mg v4.7, go-mode, project commands, background compile
* Nov 30, 2026: Mg v4.8, yang-mode and undo fixes

See the source distribution for the list of [AUTHORS][].

[^1]: This project has been extensively tested on Debian GNU/Linux, Ubuntu,
      CentOS, Fedora, Alpine Linux, Solaris/Illumos based systems like OmniOS,
      FreeBSD, NetBSD, OpenBSD, DragonFly BSD, Apple macOS >= 10.10, Cygwin,
      MSYS2, as well as embedded Linux systems using musl libc and uClibc-ng.

Origin & Features
-----------------

This project is derived from, and tracks, [OpenBSD Mg][upstream], which is the
best (maintained) source of the original Micro Emacs based on [mg2a][].  The
intention of this project is to develop *new usability features* and remain
friendly to porting to resource constrained systems.

New features include, but are not limited to:

* UTF-8 support: multibyte characters can be typed, displayed, and edited
  in UTF-8 locales, with double-width CJK taking two columns
* Syntax highlighting in buffers with a language mode, `awk`, `c`,
  `c++`, `cmake`, `conf`, `diff`, `dts`, `git-commit`, `gitattributes`,
  `gitignore`, `go`, `json`, `kconfig`, `m4`, `makefile`, `markdown`,
  `nroff`, `org`, `python`, `rst`, `shell-script`, `yaml`, and `yang`,
  toggled with `M-x font-lock-mode`.
  The mode follows the file name, or the `#!` line, and sets the buffer
  up for it: hard tabs for makefiles and Go, spaces for python and YAML
* `go-mode` runs the go tools: `C-c C-f` gofmt on the buffer, `C-c C-b`,
  `C-c C-v`, `C-c C-t` and `C-c C-r` build, vet, test and run, with the
  output in `*compile*` where `next-error` steps through the errors
* `markdown-mode` aligns the columns of a table with `M-q`, and
  `M-RET` starts a new list item.  `C-c C-n` and `C-c C-p` move by
  heading, `C-c C-t` lists the headings to jump to, and `C-c C-x` ticks
  a `- [ ]` task.  `C-c C-f` folds the section under its heading and
  `C-c C-a` folds them all
* A menu bar on `F10` or ``M-` ``: File, Edit, Search, View, Tools and
  Help, and one for the mode of a Markdown, Go, nroff or git commit
  buffer.  Each item shows the key it is bound to, and the echo line
  says what it does.  The bar shows only while open, or stays on the
  top row with `M-x menu-bar-mode`, where the mouse opens it
* `nroff-mode` for manual pages, man and mdoc: `C-c C-c` shows the
  formatted page, bold and underline included, `M-n` and `M-p` move by
  line of text, `C-c C-n` and `C-c C-p` by section, and `M-q` fills
  the text without touching the requests
* `yang-mode` for YANG modules, where `M-q` fills a description
* `org-mode`, a limited one: fold sections, step through TODO and
  DONE, tick check boxes and move subtrees
* `hexl-mode` and `hexl-find-file`, to view and patch binary files
* `compile` and `grep` run in the background, with the output colored
  and shown as it comes, and `q` closes the list
* Project commands on `C-c p`: `C-c p c` runs `compile` from the root
  of the project, the nearest directory up with a `.git` or a `go.mod`,
  `C-c p f` finds a file in it, `C-c p g` greps it, `C-c p b` switches
  between its buffers and `C-c p k` kills them, and `C-c p D` and
  `C-c p !` run dired and a shell command at its root
* `M-/` completes the word before dot from the words in the buffers,
  `dabbrev-expand`
* Lock files, `M-x lock-file-mode`: warns when someone else is editing
  the file
* Auto-save: unsaved changes are written to `#file#` every 30 seconds
  and when the terminal is lost, `M-x recover-this-file` reads them back
* EditorConfig: a project's `.editorconfig` sets tabs or spaces, the
  tab width and the fill column of its files
* Merge conflicts: the markers are highlighted, `C-c ^ n` and `C-c ^ p`
  move between conflicts, `C-c ^ u`, `C-c ^ l` and `C-c ^ a` keep the
  upper text, the lower text, or both
* Follow links, `C-c C-o` or control-click: Markdown links to files and
  headings, URLs, and `file:line` anywhere, with `M-,` to go back.
  URLs in any buffer are also links of the terminal, OSC 8
* Mouse: click to move, drag to mark, wheel to scroll
* Clipboard: a kill also goes to the clipboard of the terminal, with
  OSC 52, also from a remote session.  Pasted text goes in as it is,
  not re-indented, as one undo
* `M-;` comments code out and back in, `comment-dwim`, with the comment
  syntax of the buffer's mode
* Line wrap with `M-x line-wrap-mode`: a line too long for the window
  continues on the rows below instead of being truncated at the edge.
  For prose `M-x visual-line-mode` also wraps at the blanks between
  words and moves by row of the screen
* Line numbers in a gutter with `M-x display-line-numbers-mode`
* Buffer cycling with `C-x left` and `C-x right`, most recently used first
* A minibuffer that edits like a buffer, the same keys for word and line
  motion, with a history per kind of prompt on Up, Down, M-p and M-n
* Ido mode: the `M-x`, buffer and file prompts match what you type as a
  substring and show the matches on the echo line, the arrow keys step
  through them, and file prompts walk directories
* TAB and RET indent by the structure of the code in the `c`, `dts`,
  `go`, `json`, `python`, `shell-script` and `yang` modes, with spaces
  or tabs after the lines around
* `C-x TAB` indents the marked lines together, `indent-rigidly`: a
  column at a time with the arrow keys, or a tab stop with TAB and
  Shift + arrow keys
* `sort-lines`, `transpose-lines`, `tabify`, `whitespace-cleanup`,
  `rename-buffer`, and the names GNU Emacs uses today, like
  `kill-ring-save`, in `M-x`
* `text-mode` for prose, which turns on `auto-fill-mode` for *.txt,
  README, and the files a source tree keeps without a suffix
* `git-commit-mode` for COMMIT_EDITMSG and its siblings, with `C-c C-c`
  to finish the commit, `C-c C-k` to cancel it, and `C-c C-s` to sign off
* Visual mark mode: the region between mark and dot is shown in reverse
  video.  Mark text with Shift + arrow keys, or a page at a time with
  Shift + PgUp/PgDn
* Delete selection mode: typing over the marked region replaces it, and
  DEL deletes it
* IBM CUA cut, copy and paste, as in the Borland DOS editors:
  Shift-Delete, Ctrl-Insert and Shift-Insert, and Ctrl-Delete to kill
  a word
* Auto revert mode: a file changed on disk is reloaded while the buffer
  has no unsaved edits, checked every five seconds, and tail mode to
  follow a growing log file like `tail -f`
* Side by side windows with `C-x 3`, `split-window-horizontally`.
  Move between windows with `M-arrow keys`, resize with
  `M-S-arrow keys`, and balance them with `C-x +`
* A modeline naming the major mode, with `(row,col)` and
  `display-time-mode`
* A secure mode, `-S`, and a single-file mode, `-s`, for use as the
  editor of a restricted shell
* Checked saves, `mg -c 'sshd -t -f %s' file`: a save that the command
  rejects leaves the file untouched, and its errors go to `next-error`
* For a small editor: build without curses, using termios + escape
  seq., pick the file modes to build with `--with-modes`, or leave
  out syntax highlighting with `--disable-syntax`
* Support for exhuberant/universal ctags `tags` file format
* Built-in `*quick*` help using `C-h q`, and a tutorial on `C-h t`
* Support for Ctrl-cursor + Ctrl-Home/End and Ctrl-PgUp/PgDn
* Support for `M-x no-tab-mode` and `M-x version`
* Support for opening gzipped text files in read-only mode

Please report any bugs and problems using the GitHub issue tracker
<https://github.com/troglobit/mg/issues>

[Micro Emacs]:     https://www.emacswiki.org/emacs/MicroEmacs
[MicroEMACS]:      https://github.com/troglobit/MicroEMACS
[ErsatzEmacs]:     https://www.emacswiki.org/emacs/ErsatzEmacs
[mg2a]:            https://texteditors.org/cgi-bin/wiki.pl?MG
[libbsd]:          https://libbsd.freedesktop.org/wiki/
[Ncurses]:         https://invisible-island.net/ncurses/
[upstream]:        https://cvsweb.openbsd.org/src/usr.bin/mg/
[repo]:            https://github.com/troglobit/mg
[AUTHORS]:         https://github.com/troglobit/mg/blob/master/doc/AUTHORS
[License]:         https://unlicense.org/
[License Badge]:   https://img.shields.io/badge/License-Unlicense-blue.svg
[Release]:         https://github.com/troglobit/mg/releases
[Release Badge]:   https://img.shields.io/github/v/release/troglobit/mg
[GitHub]:          https://github.com/troglobit/mg/actions/workflows/build.yml/
[GitHub Status]:   https://github.com/troglobit/mg/actions/workflows/build.yml/badge.svg
[Coverity Scan]:   https://scan.coverity.com/projects/8859
[Coverity Status]: https://scan.coverity.com/projects/8859/badge.svg
