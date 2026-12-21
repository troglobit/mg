Change Log
==========

All relevant changes to the project are documented in this file.

[5.0][] - 2026-12-xx
--------------------

### Changes

- `M-q` in a Markdown table aligns its columns
- `M-RET` in `markdown-mode` starts a new list item
- `markdown-mode`: `C-c C-n` and `C-c C-p` move by heading, `C-c C-t`
  lists the headings, and `C-c C-x` ticks a task
- `markdown-mode`: `C-c C-f` folds the section under its heading, and
  `C-c C-a` folds them all
- New `c++-mode` for `*.cc`, `*.cpp`, `*.hpp` and friends: `c-mode`
  with the keywords of C++, where `class`, `new` and `this` stay plain
  names in C.  A `::` no longer indents its line as a label
- New `kconfig-mode` with syntax highlighting, for the `Kconfig` and
  `Config.in` files of the kernel, Buildroot and BusyBox
- New `gitignore-mode` and `gitattributes-mode` with syntax
  highlighting, for `.gitignore`, `.dockerignore` and `.gitattributes`.
  `.gitmodules` and the `config` of a repository get `conf-mode`
- New `dts-mode` with syntax highlighting, for device tree sources
- New `hexl-mode` shows the bytes of the buffer as a hex dump and
  lets them be patched, by hex digit or by character.  Saving writes
  the bytes back.  `hexl-find-file` opens a file that way
- New `org-mode` for `*.org` files: highlighting, `TAB` and `S-TAB`
  fold sections, `M-RET` starts a heading or list item, `C-c C-t` steps
  through TODO and DONE, `C-c C-c` ticks a check box, and `M-up` and
  `M-down` move a subtree.  The outline and task list only, there is
  no agenda
- New `awk-mode` with syntax highlighting and the indentation of
  `c-mode`, for `*.awk` and scripts run by awk
- New `rst-mode` for reStructuredText: highlighting, `C-c C-n` and
  `C-c C-p` move by section title, `C-c C-t` lists them, and `C-c =`
  makes the row under a title as long as the title
- New menu bar, opened with `F10` or ``M-` ``: the arrow keys or the
  underlined letters pick a menu and an item, `C-g` or `ESC ESC` close
  it.  `menu-bar-mode` keeps it on the top row, for the mouse.  The
  echo line says what the selected item does, an item that is on has
  a mark, and Markdown, Go, nroff and git commit buffers get a menu
  of their own
- The startup hint on the echo line starts with `F10  menu`
- Keys are named `M-q`, not `ESC q`, and function keys by name, `F4`
  or `C-left`, in `where-is`, `describe-key` and `describe-bindings`
- `F10` no longer exits; `C-x C-c` does
- New `nroff-mode` for manual pages, man and mdoc, with highlighting.
  `C-c C-c` previews the formatted page in `*Man*`, `M-n` and `M-p`
  move by line of text, `M-?` counts them, `C-c C-n` and `C-c C-p`
  move by section, and `M-q` fills text and leaves the requests alone.
  Enabled automatically for `*.1` to `*.9`, `*.man` and `*.mdoc` files
- `q` closes the `*Shell Command Output*` buffer
- TAB completes file names in the `shell-command`, `compile` and
  `grep` prompts
- New `dabbrev-expand` on `M-/` completes the word before dot from
  the words in the buffers
- New option `-c command`: a save is written only when the command
  accepts the new text, also with `-s -S`
- New `find-file-at-point`, on `C-c C-o` and control-click, follows a
  Markdown link, URL or `file:line`, and `M-,` goes back
- `next-error` also takes `file: line 12:`, the form of `sshd -t`
- URLs are underlined and made terminal hyperlinks, OSC 8
- Bracketed paste: text pasted into the terminal is inserted as it is,
  not re-indented, and undone in one step
- Mouse support: click to move, drag to mark, wheel to scroll.  Turn
  it off with `xterm-mouse-mode`
- Kills go to the terminal clipboard and primary selection too, OSC 52.
  Turn it off with `clipboard-mode`; `--disable-primary` leaves the
  primary selection alone
- New `lock-file-mode`: a changed buffer locks its file with `.#file`,
  and a file someone else has locked is reported
- Auto-save: unsaved changes go to `#file#` every 30 seconds and on a
  hangup, and the new `recover-this-file` reads them back
- EditorConfig support: `.editorconfig` sets tabs or spaces, the tab
  width and the fill column, `editorconfig-mode` turns it off
- Merge conflict markers are highlighted, and the new `smerge-` commands
  on `C-c ^` move between conflicts and resolve them

### Fixes

- Commands a mode adds to `delete-selection-mode`, like `}` in C mode,
  replace the active region
- Syntax highlighting colored the first digits of a word that is not
  a number, like `3rd`, `10ms` and the `8` of `v4.8`.  A version like
  `5.0-rc1` is colored whole in shell, m4, make, CMake and conf files,
  and so are the suffixes of C, `10UL` and `1.5f`, exponents, and `0b`
  and `0o` numbers


[v4.8][] - 2026-11-30
---------------------

### Changes

- New `yang-mode` for `*.yang`: YANG highlighting, TAB, RET and `}`
  indent by the braces, two columns a level, and `M-q` fills a
  description

### Fixes

- Fix #57: build failure on NetBSD, `shquote()` clashed with the one
  in libc
- Fix #58: `shell-command`, `shell-command-on-region` and
  `dired-shell-command` ran in the directory mg was started in
- Undo: RET, `}` and `:` in `c-mode` and `go-mode` took two undos, one
  for the indentation, and TAB on a region one for each line
- Undo: text typed after a RET that indents was undone together with
  the newline


[v4.7][] - 2026-11-11
---------------------

### Changes

- New `go-mode`: Go highlighting and indent, `C-c C-f` runs gofmt,
  `C-c C-b`, `C-c C-v`, `C-c C-t` and `C-c C-r` build, vet, test and run
- `next-error` finds indented `file:line:` locations, like those of
  `go test`
- `conf-mode` for `*.cf` files, and for files no pattern names that
  start with a `[section]` or `key = value`, like `~/.irssi/config`
- `q` closes the `*compile*`, `*grep*` and `*gid*` windows, and
  `next-error` goes on from the list
- Colors in `*compile*` and `*grep*`: file and line of each location,
  errors, warnings, and how the command ended
- `compile` and `grep` run in the background, the output shown as it
  comes, like `auto-revert-tail-mode`
- `C-c C-b` runs `compile` in `c-mode`, like build in `go-mode`
- Project commands on `C-c p`: `C-c p c` compiles from the project root,
  a git checkout or Go module, `C-c p f` finds a file in it, `C-c p g`
  greps it, `C-c p b` switches between its buffers and `C-c p k` kills
  them, `C-c p D` and `C-c p !` run dired and a shell command at its root
- `C-x C-b` selects the list, on the current buffer; picking a buffer or
  `q` closes it
- `C-x TAB`, `indent-rigidly`: shift the region with the arrow keys, or
  by tab stops with TAB and Shift-arrows
- `mg -h` shows a help text: the options, the environment, and the keys
  to start with
- `mg -q` starts without reading `~/.mg`, and `mg -v` shows the version
- `mg -t /dev/pts/N` uses another terminal, for debugging mg in gdb

### Fixes

- Single-file mode, `-s`: `make-directory` could make one anywhere,
  `make-backup-files` turn backups back on, written past the checks, and
  without `-S`, dired on a directory named on the command line could
  copy, rename and delete other files

[v4.6][] - 2026-11-01
---------------------

### Changes

- Version control for git on `C-x v`, as in GNU Emacs: diff, log,
  annotate, old revisions, add, commit and revert, colored like git.
  The mode line shows the branch, `Git-main` or `Git:main` with
  changes.  `--disable-vc` builds without it.  See VERSION CONTROL in
  [mg(1)](https://man.troglobit.com/man1/mg.1.html)
- Emacs `TAGS` files are read too, and a tag defined in several places
  is listed in an `*xref*` window.  New `C-x 4 .` and `tags-apropos`
- cscope only needs cscope itself: `C-c s I` indexes the tree, and
  matches are listed in `*xref*`.  New `C-c s =` and `C-c s u`
- isearch and query-replace highlight the matches, and query-replace
  offers the last replacement as its default
- Pop-ups open side by side when the window is wide enough
- A compressed file gets the mode of its name without `.gz`
- `M-g` is a prefix key, as in Emacs: `M-g c`, `M-g TAB`, `M-g n` and
  `M-g p`, and new `previous-error`
- Prompts keep the windows up to date while they wait

### Fixes

- Fix #48: build on illumos, where `ncurses/curses.h` defines macros
  clashing with mg's own functions
- Fix the `~/.mg` fallback, which never loaded on a default build, by
  Nick Ermakov, PR #49
- Show the cursor at startup, also when the terminal had hidden it,
  by Miki Yutani, PR #50
- `C-v` and `M-v` in line-wrap-mode page by screen rows, by Stefano
  Taverni, PR #51
- Auto fill and `M-q` count display columns, not bytes, by Nick
  Ermakov, PR #52 and PR #53
- Build on NetBSD, whose `tparm()` takes ten parameters, by Christof
  Meerwald, PR #54
- configure on Solaris no longer throws away `LIBS` and `CPPFLAGS`
- Long tag names no longer overflow the prompt
- cscope no longer runs searches through the shell
- A FIFO named like a tags file or `.git` no longer hangs mg
- Fix crashes in `next-error` and git-commit-mode after their window
  was closed
- grep and compile output no longer ends each line in `^J`
- `M-.` offers the word at point, not the text before it
- An arrow key ends query-replace instead of inserting its codes

[v4.5][] - 2026-10-21
---------------------

### Changes

- Rectangle editing: `rectangle-mark-mode` on `C-x SPC`, and the
  rectangle commands on `C-x r`
- Registers: `point-to-register`, `jump-to-register`, `copy-to-register`
  and `insert-register` on `C-x r`
- New `json-mode` with syntax highlighting, two space indentation
- The fill column is now per buffer, like the tab width
- git-commit-mode shows the staged changes in a `*diff*` window next to
  the message, fills at 72 columns, and names its `C-c` keys in the
  echo line
- diff-mode colors the mail header of a `git format-patch` file, and a
  cover letter opens with its subject placeholder selected
- Filling leaves the diff in a patch or commit message alone
- conf-mode for `~/.ssh/config`, `~/.Xresources` and `~/.Xdefaults`, and
  `auto-revert-tail-mode` for files under `/var/log`
- A buffer has one major mode: a file mode replaces the one before it,
  and an `auto-execute` pattern in `~/.mg` always wins
- The major mode is no longer picked from the file name alone: JSON in
  a `*.cfg` or `*.conf` file opens in `json-mode`, and a `#!` line wins
  over the name

### Fixes

- Fix #47: build failure with ncurses' `curses.h`, as on RHEL 9
- Fix build with a C library that has no `wctype.h`, such as uClibc-ng
  without wide-character support

[v4.4][] - 2026-10-15
---------------------

### Changes

- The IBM Common User Access (CUA) cut, copy and paste keys, known from
  the Borland DOS editors: `S-Delete` kills the region, `C-Insert`
  copies it and `S-Insert` yanks.  `C-Delete` kills the word after dot.
  Most terminal emulators keep `S-Insert`, and some `C-Insert`, for the
  system selection and never pass them on
- New `auto-revert-mode`: while waiting for a key, a file buffer whose
  file changed on disk is reloaded, as long as it has no unsaved edits,
  with each window on it keeping its line.  Checked every five seconds,
  `set-auto-revert-interval` changes that.  Enabled by default,
  `auto-revert-mode 0` in `~/.mg` disables it
- New `auto-revert-tail-mode`, to follow a log file like `tail -f`:
  what is added to the file is appended to the buffer, and the windows
  at its end follow it.  A file that shrinks or is rotated is read
  again.  Works without `auto-revert-mode`, and on read-only buffers.
  `auto-execute *.log auto-revert-tail-mode` in `~/.mg` tails every log
- `revert-buffer` keeps the line in every window showing the buffer,
  not only the current one
- The `display-time-mode` clock is kept current while waiting for a
  key, instead of only on the next redraw
- New `tabify` and `untabify` turn the spaces in the lines of the
  region into tabs and back, keeping the text in its columns
- New `delete-trailing-whitespace`, for the whole buffer, or the region
  when active.  `delete-trailing-space` still cleans only the current
  line
- New `fill-region` fills each paragraph in the region
- New sentence commands: `M-a` backward-sentence, `M-e` forward-sentence,
  `M-k` kill-sentence and `C-x DEL` backward-kill-sentence.
  `sentence-end-double-space` decides whether one space after a period
  ends a sentence
- `C-l` runs the new `recenter-top-bottom`: pressed again it puts the
  line at the top of the window, a third time at the bottom
- `M-r` runs the new `move-to-window-line-top-bottom`, which moves the
  cursor to the middle row of the window, then the top and the bottom.
  `search-backward` is no longer bound to `M-r`
- New `where-is` on `C-h w` shows the keys a command is on
- New `describe-key` on `C-h k` shows the command a key runs, and
  every key that command is on, in the `*help*` buffer
- The `*help*` buffer from `C-h a`, `C-h b` and `C-h k` gets the cursor,
  and `q` closes it, as in the quick help
- New `--disable-help` configure option for small builds.  It leaves
  out the `C-h` commands, the quick help, the tutorial and the startup
  hint, and is part of `--disable-all`
- New `--disable-autorevert` configure option leaves out
  `auto-revert-mode` and `auto-revert-tail-mode`, also part of
  `--disable-all`

### Fixes

- Fix shift, control and Meta with the arrow keys, Home, End, PgUp,
  PgDn, Insert and Delete in rxvt and urxvt.  These terminals send
  their own sequences for the keys, which mg did not bind.  Without
  curses, plain Home and End did not work there either
- Fix a line longer than 127 bytes in `~/.mg`, or in a buffer given to
  `eval-current-buffer`, silently ending the load: that line and every
  one after it were ignored.  An `auto-execute` pattern can now be as
  long as a file name

[v4.3][] - 2026-10-12
---------------------

### Changes

- New `delete-selection-mode`: typing, yanking, or inserting a newline
  with the mark active replaces the region, and `C-d` or DEL deletes it.
  The region is not killed.  Enabled by default, like `visual-mark-mode`
- `C-SPC C-SPC` sets the mark without activating it, for the mark used
  as a place to return to with `C-x C-x`
- `C-Home` and `C-End` move to the beginning and end of the buffer
- New `ido-mode`: the `M-x`, buffer and file prompts match what is typed
  as a substring and show the matches on the echo line, the selected one
  in bold.  RET picks it, the left and right arrow keys, or `C-s` and
  `C-r`, step through the matches, TAB completes what they have in
  common, `C-j` takes the text as typed and `C-f` at the end of the text
  falls back to plain completion.  At a file prompt the directory is
  part of the prompt: RET enters a subdirectory, DEL with nothing typed
  goes up, `~/` and `//` jump to the home directory and the root, and
  `C-d` with nothing typed opens the directory in dired.  Enabled by
  default, `ido-mode 0` in `~/.mg` disables it

### Fixes

- Fix `C-d` and DEL leaving the deleted text in the kill ring when it
  was empty, so the next `C-y` brought it back

[v4.2][] - 2026-10-07
---------------------

### Changes

- New `comment-dwim` on `M-;`, with `comment-line`, `comment-region` and
  `uncomment-region`, as in GNU Emacs.  The delimiters come from the
  buffer's mode: `/* */` in C, `#` in shell, make, python, conf, yaml and
  git commit messages, `<!-- -->` in markdown.  `set-comment-column` on
  `C-x ;` moves the column a comment after code starts in
- New `sort-lines`, `reverse-region` and `delete-duplicate-lines`, over
  the whole lines of the region, as in GNU Emacs
- New `transpose-lines` on `C-x C-t`, as in GNU Emacs
- New `whitespace-cleanup`, as in GNU Emacs: trailing whitespace, empty
  lines at the start and end of the buffer, and indentation redone with
  tabs, or spaces in `no-tab-mode`; the region only when the mark is set
- New `previous-buffer` and `next-buffer` on `C-x` and the left and right
  arrow keys, as in GNU Emacs.  The buffer list now runs from the buffer
  used last, which is also the order of `list-buffers`
- New `kill-current-buffer` and `rename-buffer`, as in GNU Emacs
- The names GNU Emacs binds to the same keys today work in `M-x` too, e.g.
  `kill-ring-save`, `read-only-mode`, `split-window-below`,
  `xref-find-definitions` and the `kmacro-*` names
- The minibuffer reads keys through the same keymap as the editor, so
  Home, End, Delete, Ctrl and Meta with the arrow keys, M-b, M-f, M-d and
  M-DEL now move and delete by word and character there too, instead of
  inserting the terminal's escape sequence
- Minibuffer history: Up, Down, M-p and M-n walk what was entered before
  at the same kind of prompt, one history each for command names, buffer
  names and file names, and one per other prompt
- New `display-line-numbers-mode`, showing line numbers in a gutter at the
  left of the text.  Off by default; set it per buffer, or with
  `set-default-mode linum` in `~/.mg`, issue #31
- New `m4-mode` for `configure.ac`, `configure.in` and `*.m4`
- New `cmake-mode` for `CMakeLists.txt` and `*.cmake`
- makefile-mode colors the automake `if` conditional and the `@VAR@`
  substitutions in `Makefile.am` and `Makefile.in`
- Markdown colors `<!-- -->` as a comment, and block quotes in a class of
  their own, drawn in the same color as before
- Indenting a region with TAB in the C, shell and python modes leaves dot
  and mark where they were, as in GNU Emacs, instead of dot on the last
  line and the mark where dot was
- New secure mode, `-S` or `MGSECURE=1`, for use as the editor of a
  restricted shell.  Commands that run other programs are disabled, the
  startup file is skipped, and `-b`/`-u` are refused
- New single-file mode, `-s`, where only the files named on the command
  line can be visited, inserted, or written.  Combine with `-S` for the
  editor of a restricted shell
- The file modes can be picked at build time with `--with-modes=LIST`,
  and syntax highlighting left out with `--disable-syntax`; both are
  part of `--disable-all`.  See the README for the mode names

### Fixes

- Fix shell command injection when opening a `.gz` file whose name
  contains shell metacharacters
- Fix `query-replace`, `replace-string` and the regexp replace commands
  eating the text before each match, and breaking UTF-8, when the pattern
  has non-ASCII letters like å, ä or ö; isearch skipped matches of such
  patterns
- Fix `M-d` and `M-DEL` deleting only part of a word with non-ASCII
  letters, and the undo of `upcase-word` and its siblings on such words
- Tell words in UTF-8 text by their Unicode class: a curly quote or a dash
  is no longer part of a word, so `M-.` offers `foo`, not `“foo”`, and the
  minibuffer moves and deletes over whole characters
- Fix switching a window to a buffer shown in another window taking the
  cursor from a window that shows a different buffer
- Fix `pop-tag-mark` opening a new, empty file instead of going back to a
  buffer whose name is not its file name, like `foo.c<2>`
- Draw the divider between side by side windows on every row of a wrapped
  line; it kept stale cells on the rows the line continued from
- Markdown: a paragraph in a list item, indented to the item's content
  after a blank line, is no longer colored as a code block; a code block
  in an item needs four columns more, as in CommonMark
- Fix the key bindings from `C-x C-k` to `C-x C-x` being shifted by one
  in builds without dired, including `--disable-all`: `C-x C-s` ran
  `transpose-lines` and `C-x C-w` `exchange-point-and-mark`.  Reported
  by Per Weijnitz, issue #45
- Fix c-mode losing its TAB and RET bindings in builds without compile
- Fix `--disable-ctags` being ignored while cscope, on by default, was
  enabled; cscope needs ctags, so it is now left out too

[v4.1][] - 2026-09-07
---------------------

### Changes

- Render double-width UTF-8 characters in two terminal columns, keeping
  incremental redraws and cursor positioning aligned
- New `line-wrap-mode`, where a line too long for the window continues on the
  rows below instead of being truncated with a `$`.  A continued row ends
  with an arrow, or a backslash outside UTF-8 locales.  Off by default; set
  it per buffer, or with `set-default-mode wrap` in `~/.mg`
- Character widths follow Unicode 17.  Emoji, and the scripts added since
  Unicode 5, are measured correctly instead of being drawn one column wide
  and overlapping whatever followed them
- Shift and PgUp/PgDn mark text a page at a time, completing the shift-select
  support from v4.0: new commands `shift-scroll-down` and `shift-scroll-up`
- The mode line names the major mode where it used to say Fundamental, with
  the modes that qualify it after: a python buffer reads `(Python Notab
  Indent)` and a text buffer `(Text Fill)`.  Fundamental is shown when there
  is no major mode, which is what it means
- The buffer list mode is called `buffer-list` rather than `listbufmap`, its
  internal keymap name, now that the mode line leads with it
- New `yaml-mode` with syntax highlighting, detected for *.yml, *.yaml,
  `.clang-format` and `.yamllint`.  Whitespace is structure in YAML, so the
  mode indents two columns with spaces only, a tab being a syntax error.
  Block scalars introduced by `|` or `>` are left as text, so the shell in a
  `run: |` step is not colored as YAML
- New `text-mode` for prose, which turns on `auto-fill-mode`, detected for
  *.txt, *.text, the suffixless files a source tree keeps like README and
  LICENSE, and the file mutt hands its editor
- New `git-commit-mode` for COMMIT_EDITMSG and friends: the comments git adds
  are dimmed, trailers stand out, and a `commit -v` diff is colored on the
  diff-mode rules.  Bound like Magit's git-commit mode: `C-c C-c` finishes the
  commit, `C-c C-k` aborts it, and `C-c C-s`, `C-c C-a`, `C-c C-r`, `C-c C-t`
  add Signed-off-by, Acked-by, Reviewed-by and Tested-by trailers
- New `diff-mode` with syntax highlighting for patches, detected for *.diff,
  *.patch and *.rej.  Removed and added lines are only colored inside a hunk,
  so the message of a mailed patch keeps its own dashes
- New `conf-mode` with syntax highlighting for configuration files, detected
  for *.conf, *.cfg, *.ini, *.toml, systemd units, .desktop entries, fstab,
  ssh_config, sshd_config, ~/.gitconfig, ~/.editorconfig, and the .config
  and *defconfig files written by kconfig
- New `makefile-mode` with syntax highlighting and hard tabs, detected for
  Makefile, GNUmakefile, *.mk, *.make, and `#!/usr/bin/make -f` scripts
- `shell-script-mode` is now also detected for *.bash, *.ksh, *.zsh, and
  rc files like `~/.bashrc` and `~/.profile`
- `auto-execute` patterns now also match against the file's basename, so
  `auto-execute .bashrc shell-script-mode` works without a leading `*/`
- Syntax highlighting: `$(...)` variable references are now colored like
  `${...}`, including nested ones in makefiles

### Fixes

- Fix marking text with shifted keys in VTE-based terminals when built
  `--without-curses`: the ansi backend now enters the alternate screen like
  the terminfo backend.  As a side effect the shell's content and scrollback
  survive an editing session
- Report errors in the startup file again.  The message was written to the
  echo line and immediately covered, by the help text or by the line count
  of the files named on the command line, so a `~/.mg` that failed on its
  first line looked like it had never been read at all, issue #41
- `set-tab-width` in `~/.mg` now also applies to *scratch*, which is created
  before the startup file is read, issue #41
- Raise the number of modes a buffer can hold from four to six.  A major
  mode that brings two helper modes of its own, like `python-mode`, no
  longer runs out of room and gets dropped when the buffer already carries
  a default mode
- A mode named in `~/.mg`, such as `auto-fill-mode`, now becomes a default
  for the files opened afterwards.  It used to be applied to *scratch*, the
  only buffer in existence while the startup file is read, and so had no
  effect on anything the user went on to edit
- The tab width a mode wants now follows the startup file like the mode
  itself.  `yaml-mode` in `~/.mg` used to leave the files opened afterwards
  at width eight, with only *scratch* getting the two the mode asked for
- Default modes from `~/.mg` now reach the buffers that already exist, in
  particular *scratch*.  The mode list was copied to them but the count was
  not, so the modes were there and inert, the same shape as issue #41
- Update stale links in documentation, issue #40
- `markdown-mode` no longer colors the indented continuation lines of a
  list item as a verbatim block.  An indented block is only verbatim when
  a blank line precedes it

[v4.0][] - 2026-07-10
---------------------

The UTF-8 release: multibyte text can now be typed, displayed, and
edited in UTF-8 locales.  Also new: syntax highlighting, a visible
region, and side by side windows.

### Changes

- Initial UTF-8 support, active in UTF-8 locales:
  - Multibyte characters display as single characters, cursor motion
    and delete operate on whole characters, and files always round
    trip byte for byte
  - Limitations, see mg(1): every character is drawn one column wide,
    mini-buffer editing is still byte-wise, case folding is ASCII only
- 8-bit character input works out of the box: `meta-key-mode` is now
  disabled by default, use `(meta-key-mode 1)` in `~/.mg` to get the
  old behavior back.  Terminals that send Meta as an ESC prefix, which
  is all of them these days, are unaffected
- Character class table updated from DEC multinational to Latin-1:
  word motion, case conversion, and case-insensitive search now treat
  Ð, Þ, ð, þ as letters, and no longer the × and ÷ signs
- Visual mark mode: the region between mark and dot is drawn in
  reverse video, like transient-mark-mode in GNU Emacs.  New command
  `visual-mark-mode` toggles it, enabled by default
- Shift and the arrow keys mark text, like in GNU Emacs, by word and
  paragraph with control held too.  The first unshifted command drops
  the selection; a mark set with `C-SPC` is left alone
- Syntax highlighting of comments, strings, keywords, types, numbers,
  and preprocessor directives in buffers with a language mode, such as
  `c-mode`.  New command `font-lock-mode` toggles it, enabled by
  default.  Terminals without color show plain text.  C and C++
  files enable `c-mode` automatically
- New command `shell-script-mode` with shell highlighting rules:
  POSIX reserved words, builtins, and `$variables`.  Also sets tab
  width 8 with hard tabs, for here documents, and RET keeps the
  indent.  Enabled automatically for *.sh files and files with a #!
  line naming a Bourne compatible shell
- New command `python-mode` with python highlighting rules: comments,
  strings including the triple-quoted kind, keywords, built-ins, and
  decorators.  Also sets four column indent steps with spaces only,
  RET keeps the indent, and TAB indents like the previous line, one
  level deeper after a colon; TAB again steps back one level at a
  time and wraps around.  Enabled automatically for *.py files and
  #! lines naming python
- New command `markdown-mode` with highlighting rules for the common
  markdown core: headings, fenced and indented code blocks, block
  quotes, horizontal rules, list markers, inline code, emphasis, and
  links.  Headings are drawn in bold.  Enabled automatically for
  *.md and *.markdown files
- New command `split-window-horizontally`, bound to `C-x 3` like GNU
  Emacs: side by side windows, freely mixed with `C-x 2`
- Resizing the terminal grows or shrinks the focused window; the
  other windows keep their size and move.  Pop-ups like the quick
  help no longer swallow the new rows, and side by side layouts
  survive width and height changes
- New command `balance-windows`, bound to `C-x +` like GNU Emacs:
  evens out the window sizes in any layout, heights and widths
  alike; the quick help pop-up keeps its height
- Move between windows with Meta and the arrow keys: new commands
  `windmove-up`, `-down`, `-left` and `-right` select the window in
  that direction, like windmove in GNU Emacs.  `M-left` and `M-right`
  no longer do word motion; `C-left` and `C-right` still do
- Resize windows with Meta, Shift and the arrow keys: the window
  divider travels with the arrow.  Also new: GNU Emacs' commands
  `enlarge-window-horizontally` and `shrink-window-horizontally`, on
  `C-x }` and `C-x {`
- Pop-up buffers, like the quick help, open below the current window
  instead of replacing the other one in side by side layouts.  The
  quick help is dismissed with `q` and no longer disturbs the window
  layout when closed
- New command `require-final-newline <nil | T | ask>`
- New command `use-short-answers`: a single y or n answers important
  questions.  Enabled by default, unlike GNU Emacs; get the strict
  behavior back with `use-short-answers 0` in `~/.mg`.  From PR #37
  by Glubbfreund
- The startup help text in the echo line is dismissed on the first
  key press, or after ten seconds.  Keep the old always-on behavior
  with `display-help-mode 1` in `~/.mg`
- Smart TAB in c-mode and shell-script-mode: TAB indents the current
  line, or every line in the region when the mark is active, like in
  GNU Emacs.  Shell scripts indent like the previous non-blank line
- `M-q` reflows one list item at a time instead of the whole list,
  with continuation lines aligned under the item text, and refills
  block quotes keeping the > prefix.  Paragraph motion, mark and
  kill treat list items as paragraphs too
- `M-g g` and `M-g M-g` run goto-line, like GNU Emacs 22 and later.
  The old `C-x g` binding remains
- Dired: new command `dired-up-directory`, bound to `^`, also used by
  `dired-jump`, from OpenBSD
- `C-u M-!` and `C-u M-|` insert the shell command output in the
  current buffer instead of a separate one, from OpenBSD
- C-mode: respect user defined tab width in indentation, by Daniel
  Hennigar
- Mg tutorial updated and converted to Markdown format
- Support `+LINE:COLUMN FILE` startup postion, by Delyan Angelov
- The mini-buffer now displays the initial help text for 10 seconds,
  or until the user starts typing.  Also, the cursor is now shown in
  the main edit window instead of the mini-buffer

### Fixes

- Sync with OpenBSD, as of March 2026:
  - Fix `replace-regexp` looping forever on `(replace-regexp "^.*$"
    "")` and replacing anchored patterns more than once per line
  - Saving the `*scratch*` buffer no longer prompts for a file path
    when there are no changes to save
  - Plug memory leaks in the interpreter and word handling routines,
    from Han Boetes
  - Handle `strdup()` failure in several places, from Han Boetes
  - Fix wrongly sized externs, found by Gentoo building with `-flto`
  - Fix `auto-indent-mode` with custom tab widths
- Fix build with dired disabled
- Fix missing mini-buffer help texts

[v3.7][] - 2023-08-13
---------------------

### Changes
- New command `display-help-toggle`, ensures the quick-help text is
  always shown in the status area, enabled by default
- New command `apply-macro-to-region-lines` by Ben Scuron
- New command `end-or-call-last-kbd-macro`, used in key bindings
- Map function keys F1-F4 + F10 to common functions:
  - F1: Toggle quick help
  - F2: Save current buffer
  - F3: Start keyboard macro
  - F4: End keyboard macro, or call latest macro from mark
- Sync with OpenBSD as of April 21, 2023:
  - Add command `set-tab-width` to change per-buffer tab width
  - Sync manual changes: grammar, visual improvements
- Drop support for disabling `no-tab-mode` when calling `configure`
  script.  Simplifies code greatly and not needed anymore since it is
  enabled by default upstream

### Fixes
- Fix Home/End key for builds both with and without curses
- Fixes bug where the current markline is not reset after being
  cleared, by Ben Scuron
- Sync with OpenBSD as of April 21, 2023:
  - Fixes to `no-tab-mode`.  OpenBSD had previously removed this mode,
    relevant change in this fork: indent next line with spaces
  - Fix buffer overflow when no match is found for a search


[v3.6][] - 2023-04-10
---------------------

### Changes
- Add support for exuberant/universal Ctags `tags` file format
- Add support for M-, to `pop-tag-mark`, like GNU Emacs
- Sync with mg upstream, OpenBSD 7.2, as of April 10 2023
  - Drop trailing whitespace on RET (c-mode)
  - Add `zap-to-char` and `zap-up-to-char`, binding the former to M-z
  - Change `visit-tags-table` to immediately load tags file
- Add support for `--without-docs` to skip installation of files to
  `/usr/share/doc/mg`, including the manual
- Install gzipped tutorial in `/usr/share/mg/`, for built-in help

### Fixes
- Sync with mg upstream, OpenBSD 7.2, as of March 26 2023
  - Fix `dobeep_msgs()` usage, does not support format strings, this may
    have caused unexpected crashes for some operations, e.g. goto line
    that does not exist
  - Fix memleaks and possible crashes in ctags support
  - Fall back to `/bin/sh` if `$SHELL` is undefined
  - Use basename of `argv[0]` instead of hard coding "sh"
- Fix #17: typos in `*quick*` help buffer, also replace duplicate undo
  with mark command instead
- Fix #18: revert-buffer crash on macOS


[v3.5][] - 2021-10-17
---------------------

### Changes
- Add support for Solaris/Illumos based UNIX systems.  Tested on OmniOS
- Add Dockerfile and GitHub integration for container images
- Sync with mg upstream, OpenBSD 7.0, as of May 12, 2021
  - New replace-regexp function, for scripting
  - New dired function, dired-jump activated with C-x C-j
  - New dired-shell-command function for piping file to a command
  - New mgrc batch mode, mostly intended for regression testing
  - New command line option, -u mgrc, to specify startup mgrc file
  - Clarify markers in list-buffers output, more similar to GNU Emacs

### Fixes
- Fix regression; lost path in status line while trying to open a file.  
  Caused by a fix introduced in v3.4 to clear the status line on kill or
  switch buffer by name.  A new fix has been made to handle both cases.
- Fix #10: replace deprecated signal functions with `sigaction()`
- Fix #11: segfault on disabled keybindings, `--disable-ctags/cscope`
- Fix various gcc build warnings


[v3.4][] - 2020-08-23
---------------------

Most important news is the new modeline and support for building
and running without Ncurses, or termcap/terminfo!

### Changes
- Support for building without termcap/terminfo/ncurses.  This
  feature will be welcome for embedded systems, and others who
  cannot, or do not want to, bundle the complete ncurses
- Support for opening `.gz` text files, as read-only
- Support for `C-h t` to access the Mg tutorial
- Support for `C-h q` to toggle `*quick*` help buffer
- New default key bindings for cursor movement, from GNU Emacs:
  - C-up    backward-paragraph
  - C-down  forward-paragraph
  - C-left  backward-word, also M-left
  - C-right forward-word, also M-right
  - C-PgUp  beginning-of-buffer
  - C-PgDn  end-of-buffer
- Sync with OpenBSD:
  - Update all $OpenBSD: id$ strings
  - Fix -Wshadow warnings
  - Fix missing return value checks
- Modeline changes to mimic GNU Emacs
  - Drop `Mg:`, similar to yur3i/mg/commit/@84ce23b
  - Use space instead of dash `-` as separator, same as @yur3i
  - Hard code std encoding and UNIX end-of-line mode
  - Show (line,column) and place before buffer modes
  - Upper case for each mode listed
  - New `display-time-mode`, toggle current time in modeline
- Enable column-number-mode by default
- Add new internal `mglog_misc()` debug API
- Clear status line after killing/switching buffer by name, fixes
  lingering prompt after said action
- Rename Debian package: mg -> mg2a, provides mg

### Fixes
- Check return value from all `fopen()` calls in internal log API
- Duplicate definitions of global variables in def.h, found by GCC-10.
  Patched by Ulrich Mueller of Gentoo, via OpenBSD and Han Boetes
- Avoid NULL deref in regexec when searching for empty lines, from OpenBSD
  by Hiltjo Posthuma
- Prevent segfault with query-replace-regex replacing ^, from OpenBSD
  by Mark Williamson
- Avoid running out of memory with query-replace-regex ^, from OpenBSD
  by Mark Williamson


[v3.3][] - 2019-12-11
---------------------

### Changes
- Initial support for scheme-like scripting functionality to `~/.mg`,
  by Mark Lumsden
- Add `set-case-replaced` to toggle case-preserving replace on or off.
  By Reyk Flöter, OpenBSD
- Complement `mg -R` with new function: `toggle-read-only-all`,
  by Mark Lumsden
- Distribute and install example `~/.mg` file in `/usr/shared/doc/mg`
- Improved internal support for debugging mg, by Mark Lumsden
- Add `dired-revert` to the dired funmap, by Mark Lumsden
- Display an error message if trying to copy or rename a file to itself,
  by Mark Lumsden
- Add `dired-goto-file`, by Mark Lumsden

### Fixes
- Fix undo in transpose-paragraph, by Mark Lumsden
- Fix GCC truncation warning in help.c
- Fixes to various GCC 8 compiler warnings, by Joachim Nilsson
- Fix `--with-startup=foo` and `--disable-all` configure options
- Fix #2: Update build instructions for Ubuntu 16.04
- Fix switch-to-buffer (`C-x b`) doesn't cancel properly if `C-g` is
  pressed, by Mark Lumsden
- Fix to always display correct file name in minibuffer, by Mark Lumsden
- Fix to allow fns with >0 param receive and process when eval from
  startup file, by Mark Lumsden


[v3.2][] - 2018-08-26
---------------------

Portability fixes for current and older UNIX and Linux distributions.
Extensive testing on many systems: Debian GNU/Linux, Ubuntu, Fedora,
CentOS, Alpine Linux, FreeBSD, NetBSD, OpenBSD, DragonFly BSD, Apple
macOS >= 10.10, Cygwin, and a few embedded Linux systems.

### Changes
- New function: toggle-newline-prompt.  From ibara/mg@befd2cf
- Continuous integration support, Travis-CI, for macOS > 10.10
- Support for Cygwin, tested on Windows 10
- Verified support for DragonFly BSD, NetBSD, FreeBSD, and OpenBSD
- Adopt Debian packaging and adapt to this project
- Add example `~/.mg` from Han Boetes' portable Mg project

### Fixes
- Fix missing `futimens()` on older UNIX or Linux distributions, in
  particular macOS < 10.13, by Martin Kühl.  From ibara/mg@4a4ac31
- Fix missing `libutil.h` detection on FreeBSD
- Fix missing `LOGIN_NAME_MAX` on macOS
- Fix missing `st_mtim` on macOS and NetBSD
- Fix missing `FIONREAD` on Cygwin
- Silence compiler warning, uninitialized variable.  From ibara/mg@f62f966


[v3.1][] - 2018-07-22
---------------------

The standalone release, with lots of OpenBSD fixes and improvements.

### Changes
- Remove libite (-lite) build/runtime requirement.  All OpenBSD compat
  functions now maintained in-tree, used automatically when missing
- Keep current buffer if switch-to-buffer is aborted, from OpenBSD
- Present the default choice before the colon in prompts, from OpenBSD
- Extract compile_mode command status with WEXITSTATUS, from OpenBSD
- Let the Insert key toggle overwrite mode, from OpenBSD
- GNU Emacs compatibility with query-replace & capitilisation, from OpenBSD
- When exiting i-search with ^M, drop mark, like GNU Emacs, from OpenBSD
- Remove theo analyzer from OpenBSD build, archived upstream
- Enable regexp search by default in configure script, now all features
  are on parity and can be disabled/enabled in the same fashion
- Clarify licensing of project, everything is in the public domain

### Fixes
- Fix #1: Enable `M-x no-tab-mode`, disabled in OpenBSD by default
- Fix line numbering bug, from OpenBSD
- Fix display of overlong lines containing non-ASCII bytes, from OpenBSD
- Fix description of delete-non-matching-lines, from OpenBSD
- Backups saved to wrong directory when running as another user, from OpenBSD
- Fix editing files in a directory without read permission, use relative
  paths if we cannot get the CWD, from OpenBSD
- Fixes to warnings from Coverity Scan (static code analyzer):
  - Insecure data handling in `getkeyname()`
  - Possible NULL pointer deref(s) in `dired.c`
  - Fix explicit NULL pointer deref in `dired.c`
  - Fix unchecked return value in `delleadwhite()` and `indent()`
  - Fix explicit NULL pointer deref in `excline()`
  - Fix many dereference after NULL check in `veread()`
  - Fix possible memory leak in error handling of `veread()`


[v3.0.2][] - 2016-08-28
-----------------------

Bugfix release.

### Fixes
- Fix segfault when closing `*scratch*` buffer with `C-x k RET` having
  issued `C-x b RET` from a fresh started `mg`.
- Bring `fileio.c` up to speed with OpenBSD, r1.102, replacing `TMPDIR`
  with the standard `/tmp` directory for temp files.


[v3.0.1][] - 2016-05-16
-----------------------

Bugfix release.

### Fixes
- Fix `C-a`, `C-e`, `C-space`, etc. regression when Cscope integration,
  `--disable-cscope` or `--disable-all` is selected.


[v3.0][] - 2016-05-15
---------------------

First release based on [Mg2a][] from OpenBSD 5.9.  The work on [Mg3a][],
by Bengt Larsson, is not a part of this project.  The version number was
chosen based on: 2A < 30 < 3A HEX.  The OpenBSD Mg is greatly improved
over the original Mg2a, from 1986, but does not have the same feature
set as Mg3a.

### Changes
- Import mg from OpenBSD 5.9
- Use libite (-lite) to provide missing OpenBSD/NetBSD API's
- Add GNU configure and build system for portability to other systems:
  - Detect existence and correct version of libite (v1.6.0 or later)
  - Detect `-ltermcap`, `-ltinfo`, or `-lcurses`.  We only use the termcap
    functionality in Mg, but can link with either of them
  - Detect `term.h`, we cannot use `termcap.h` because of cookies
  - Make OpenBSD developed features optional with configure,
    e.g. integrated ctags and cscope support
  - Add `--enable-size-optimizations` option
  - Add `--with-startup=FILE` for alternate init file
- Conditionalize OpenBSD specific API's and modules, e.g. the `pledge()`
  API and the `theo.c` module ... `#ifdef __OpenBSD__`
- Add missing `M-x version` for compatibility with GNU Emacs
- Add `-h` command line option for a simple usage text
- Change Mg built-in version to use configure script's `PACKAGE_STRING`
  rather than hardcoded, and rather outdated, `Mg 2a`
- Add LICENSE file, from licensing info (Public Domain) in README
- Add AUTHORS file, from author listing in README
- Create README.md from text in README and `mg.1` with information
  about this project and the motivation for it

### Fixes
- Convert from `fgetln()` to standard POSIX `getline()`
- Convert old `st_mtimespec` to POSIX `st_mtim`
- Add workaround for systems missing `TCSASOFT` flag to `tcsetattr()`
- Import `SO_NOSIGPIPE` patch for OX X from by Han Boetes' Mg porting
  project <http://homepage.boetes.org/software/mg/>
- Encapsulate private `globalwd`data in optional `grep.c` module
- Fix build warnings for missing `asprintf()` family of C API's
- Integration fixes:
  - `fisdir()` already exists in [libite][]
  - `makedir()` is a [libite][] function, rename to `make_dir()`
- Fix unsafe enabling of non-blocking mode on file descriptor used
  when piping buffer contents (`M-|`) to an external program.
- Collect forked off children in `M-|`, missing `waitpid()`
- Fixes for bugs found by Coverity Scan:
  - Fix file descriptor leaks
  - Add missing NULL pointer checks
  - Missing checks for return value from both internal and C library
	functions.  Some simply marked as "don't care"
  - Fix missing initialization of stack variables

[UNRELEASED]: https://github.com/troglobit/mg/compare/v4.8...HEAD
[v5.0]:       https://github.com/troglobit/mg/compare/v4.8...v5.0
[v4.8]:       https://github.com/troglobit/mg/compare/v4.7...v4.8
[v4.7]:       https://github.com/troglobit/mg/compare/v4.6...v4.7
[v4.6]:       https://github.com/troglobit/mg/compare/v4.5...v4.6
[v4.5]:       https://github.com/troglobit/mg/compare/v4.4...v4.5
[v4.4]:       https://github.com/troglobit/mg/compare/v4.3...v4.4
[v4.3]:       https://github.com/troglobit/mg/compare/v4.2...v4.3
[v4.2]:       https://github.com/troglobit/mg/compare/v4.1...v4.2
[v4.1]:       https://github.com/troglobit/mg/compare/v4.0...v4.1
[v4.0]:       https://github.com/troglobit/mg/compare/v3.7...v4.0
[v3.7]:       https://github.com/troglobit/mg/compare/v3.6...v3.7
[v3.6]:       https://github.com/troglobit/mg/compare/v3.5...v3.6
[v3.5]:       https://github.com/troglobit/mg/compare/v3.4...v3.5
[v3.4]:       https://github.com/troglobit/mg/compare/v3.3...v3.4
[v3.3]:       https://github.com/troglobit/mg/compare/v3.2...v3.3
[v3.2]:       https://github.com/troglobit/mg/compare/v3.1...v3.2
[v3.1]:       https://github.com/troglobit/mg/compare/v3.0.2...v3.1
[v3.0.2]:     https://github.com/troglobit/mg/compare/v3.0.1..v3.0.2
[v3.0.1]:     https://github.com/troglobit/mg/compare/v3.0..v3.0.1
[v3.0]:       https://github.com/troglobit/mg/compare/TAIL...v3.0
[Mg2a]:       https://cvsweb.openbsd.org/src/usr.bin/mg/
[Mg3a]:       https://web.archive.org/web/20170413230721/http://www.bengtl.net/files/mg3a/
[libite]:     https://github.com/troglobit/libite/
