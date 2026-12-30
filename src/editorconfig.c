/* This file is in the public domain. */

/*
 * EditorConfig: the indent style, indent size, tab width and line
 * length a project asks for in its .editorconfig files, applied to
 * a buffer when its file is read.  See https://editorconfig.org
 */

#include <sys/stat.h>
#include <ctype.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "def.h"

enum { EC_STYLE, EC_SIZE, EC_TABW, EC_MAXLEN, EC_NPROP };

static const char *ec_name[EC_NPROP] = {
	"indent_style", "indent_size", "tab_width", "max_line_length"
};

/* What a property is set to, when not a number. */
#define EC_NONE		0	/* not mentioned */
#define EC_UNSET	(-1)	/* "unset": the files further up do not count */
#define EC_TAB		(-2)	/* indent_style */
#define EC_SPACE	(-3)

static int	 ec_on = TRUE;
static int	 ec_steps;	/* ec_glob() calls left for a section */

int
ecmode(int f, int n)
{
	ec_on = (f & FFARG) ? n > 0 : !ec_on;
	ewprintf("EditorConfig mode %sabled", ec_on ? "en" : "dis");
	return (TRUE);
}

/*
 * Whether the glob p matches the path s: * and ? stay within a
 * directory, ** does not, [abc] and [!a-z] match one character and
 * {a,b} either of the names.
 */
static int
ec_glob(const char *p, const char *s)
{
	const char	*alt, *end, *q;
	char	 buf[NFILEN];
	int	 depth, neg, ok;

	if (--ec_steps < 0)
		return (FALSE);
	for (; *p != '\0'; p++, s++) {
		switch (*p) {
		case '*':
			depth = p[1] == '*';
			while (*p == '*')
				p++;
			do {
				if (ec_glob(p, s))
					return (TRUE);
			} while (*s != '\0' && (*s++ != '/' || depth));
			return (FALSE);
		case '?':
			if (*s == '\0' || *s == '/')
				return (FALSE);
			break;
		case '[':
			if (p[1] == '\0' || (end = strchr(p + 2, ']')) == NULL)
				goto literal;
			neg = p[1] == '!';
			ok = FALSE;
			for (q = p + 1 + neg; q < end; q++)
				if (q[1] == '-' && q + 2 < end) {
					ok |= *s >= q[0] && *s <= q[2];
					q += 2;
				} else
					ok |= *s == *q;
			if (*s == '\0' || *s == '/' || ok == neg)
				return (FALSE);
			p = end;
			break;
		case '{':
			for (end = p + 1, depth = 1, ok = FALSE; *end != '\0';
			    end++) {
				if (*end == '{')
					depth++;
				else if (*end == ',' && depth == 1)
					ok = TRUE;
				else if (*end == '}' && --depth == 0)
					break;
			}
			if (*end == '\0' || !ok)
				goto literal;
			/* each name with the rest of the glob after it */
			for (alt = q = p + 1, depth = 1; q <= end; q++) {
				if (*q == '{')
					depth++;
				else if (*q == '}')
					depth--;
				if (depth == 0 || (*q == ',' && depth == 1)) {
					if (snprintf(buf, sizeof(buf), "%.*s%s",
					    (int)(q - alt), alt, end + 1) <
					    (int)sizeof(buf) && ec_glob(buf, s))
						return (TRUE);
					alt = q + 1;
				}
			}
			return (FALSE);
		case '\\':
			if (p[1] != '\0')
				p++;
			/* FALLTHROUGH */
		default:
		literal:
			if (*p != *s)
				return (FALSE);
		}
	}
	return (*s == '\0');
}

/*
 * Whether the section glob matches the file path below the directory
 * of the .editorconfig, dirlen bytes of it.  A glob without a slash
 * goes by the name of the file alone.
 */
static int
ec_section(const char *glob, const char *path, size_t dirlen)
{
	const char	*name = strrchr(path, '/') + 1;

	ec_steps = 10000;	/* a glob can ask for endless backtracking */
	if (strchr(glob, '/') == NULL)
		return (ec_glob(glob, name));
	return (ec_glob(glob + (*glob == '/'), path + dirlen + 1));
}

/* The value of property i, or EC_NONE when it is not one mg knows. */
static int
ec_value(int i, const char *val)
{
	const char	*errstr;
	int	 n;

	/* indent_size = tab leaves it to tab_width */
	if (strcmp(val, "unset") == 0 ||
	    (i == EC_SIZE && strcmp(val, "tab") == 0))
		return (EC_UNSET);
	if (i == EC_STYLE)
		return (strcmp(val, "tab") == 0 ? EC_TAB :
		    strcmp(val, "space") == 0 ? EC_SPACE : EC_NONE);
	n = strtonum(val, 1, 1000, &errstr);
	return (errstr == NULL ? n : EC_NONE);
}

/* s without the blanks around it. */
static char *
ec_trim(char *s)
{
	char	*end;

	while (isspace((unsigned char)*s))
		s++;
	for (end = s + strlen(s); end > s && isspace((unsigned char)end[-1]);
	    end--)
		;
	*end = '\0';
	return (s);
}

/*
 * Read the .editorconfig in the first dirlen bytes of path, a
 * directory, and take from its sections for path what prop does not
 * have yet.  Returns TRUE when the file is the root one.  Opening
 * does not wait, so a FIFO planted in its place cannot hang.
 */
static int
ec_read(const char *path, size_t dirlen, int *prop)
{
	struct stat	 st;
	FILE	*fp;
	char	 file[NFILEN], line[1024], *key, *val, *p;
	int	 here[EC_NPROP] = { EC_NONE }, fd, i, n, root = FALSE;
	int	 insect = FALSE, match = FALSE;

	if (snprintf(file, sizeof(file), "%.*s/.editorconfig", (int)dirlen,
	    path) >= (int)sizeof(file) ||
	    (fd = open(file, O_RDONLY | O_NONBLOCK)) == -1)
		return (FALSE);
	if (fstat(fd, &st) == -1 || !S_ISREG(st.st_mode) ||
	    (fp = fdopen(fd, "r")) == NULL) {
		close(fd);
		return (FALSE);
	}
	while (fgets(line, sizeof(line), fp) != NULL) {
		key = ec_trim(line);
		if (*key == '\0' || *key == '#' || *key == ';')
			continue;
		if (*key == '[' && key[strlen(key) - 1] == ']') {
			key[strlen(key) - 1] = '\0';
			insect = TRUE;
			match = ec_section(key + 1, path, dirlen);
			continue;
		}
		if ((val = strchr(key, '=')) == NULL || (insect && !match))
			continue;
		for (p = key; *p != '\0'; p++)
			*p = tolower((unsigned char)*p);
		*val++ = '\0';
		key = ec_trim(key);
		val = ec_trim(val);
		if (!insect) {
			if (strcmp(key, "root") == 0)
				root = strcmp(val, "true") == 0;
			continue;
		}
		for (i = 0; i < EC_NPROP; i++)
			if (strcmp(key, ec_name[i]) == 0 &&
			    (n = ec_value(i, val)) != EC_NONE)
				here[i] = n;
	}
	(void)fclose(fp);
	for (i = 0; i < EC_NPROP; i++)
		if (prop[i] == EC_NONE)
			prop[i] = here[i];
	return (root);
}

/*
 * Set the current buffer up as the .editorconfig files above fname
 * ask, the nearest one first, up to the root one.  Not in the secure
 * modes, which read nothing the user did not name, nor for a file the
 * startup file visits, where modes set the defaults.
 */
void
ec_apply(const char *fname)
{
	struct mgwin	*wp;
	int	 prop[EC_NPROP] = { EC_NONE }, size, tabw, width;
	size_t	 dirlen;

	if (!ec_on || secure || singlefile || inrc || fname[0] != '/')
		return;
	for (dirlen = strlen(fname); dirlen > 0; ) {
		while (fname[--dirlen] != '/')
			;
		if (ec_read(fname, dirlen, prop))
			break;
	}

	size = prop[EC_SIZE] > 0 ? prop[EC_SIZE] : 0;
	tabw = prop[EC_TABW] > 0 ? prop[EC_TABW] : 0;
	if (prop[EC_STYLE] == EC_SPACE || prop[EC_STYLE] == EC_TAB) {
		(void)notabmode(FFARG, prop[EC_STYLE] == EC_SPACE);
		modeflag(BFHARDTAB, prop[EC_STYLE] == EC_TAB);
	}
	if (prop[EC_STYLE] == EC_SPACE)
		width = size ? size : tabw;
	else
		width = tabw ? tabw : size;
	if (width > 0 && width <= 16 && width != curbp->b_tabw) {
		curbp->b_tabw = width;
		for (wp = wheadp; wp != NULL; wp = wp->w_wndp)
			if (wp->w_bufp == curbp)
				wp->w_rflag |= WFFRAME;
	}
	if (prop[EC_MAXLEN] > 0)
		curbp->b_fillcol = prop[EC_MAXLEN];
}
