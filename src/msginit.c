/* SPDX-License-Identifier: 0BSD */
/*
 * msginit stand-in.  Copies a template and fills in the header fields; no
 * messages are pre-translated.
 */
#include "posix.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "standin.h"
#include "util.h"

enum {
	O_HELP = 1, O_VERSION, O_INPUT, O_OUTPUT, O_LOCALE, O_DIR, O_IGNORED
};

static const struct opt_def optdefs[] = {
	{ "input", 'i', 1, O_INPUT },
	{ "output-file", 'o', 1, O_OUTPUT },
	{ "locale", 'l', 1, O_LOCALE },
	{ "directory", 'D', 1, O_DIR },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ "no-translator", 0, 0, O_IGNORED },
	{ "no-wrap", 0, 0, O_IGNORED },
	{ "width", 'w', 1, O_IGNORED },
	{ "color", 0, 2, O_IGNORED },
	{ "style", 0, 1, O_IGNORED },
	{ "properties-input", 0, 0, O_IGNORED },
	{ "properties-output", 0, 0, O_IGNORED },
	{ "stringtable-input", 0, 0, O_IGNORED },
	{ "stringtable-output", 0, 0, O_IGNORED },
	{ NULL, 0, 0, 0 }
};

struct state {
	const char *input, *output, *locale, *dir;
};

static void
cb(int id, const char *arg, void *ctx)
{
	struct state *s = ctx;

	switch (id) {
	case O_INPUT: s->input = arg; break;
	case O_OUTPUT: s->output = arg; break;
	case O_LOCALE: s->locale = arg; break;
	case O_DIR: s->dir = arg; break;
	case O_VERSION:
		print_version("msginit");
		exit(0);
	case O_HELP:
		printf(
"Usage: msginit [OPTION]...\n"
"\n"
"Stand-in: creates a PO file from a template and fills in the header.\n"
"\n"
"  -i, --input=FILE         the template (default: the only .pot file in\n"
"                           the directory)\n"
"  -o, --output-file=FILE   write to FILE ('-': standard output; default:\n"
"                           LOCALE.po)\n"
"  -l, --locale=LL[_CC]     language of the new catalog\n"
"  -D, --directory=DIR      directory searched for the template\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n"
"\n"
"All other msginit options are accepted and ignored.\n");
		exit(0);
	default:
		break;
	}
}

/* Plural-Forms for a few languages; other languages get the English rule. */
static const struct {
	const char *lang;
	const char *forms;
} plurals[] = {
	{ "ja", "nplurals=1; plural=0;" },
	{ "ko", "nplurals=1; plural=0;" },
	{ "zh", "nplurals=1; plural=0;" },
	{ "vi", "nplurals=1; plural=0;" },
	{ "th", "nplurals=1; plural=0;" },
	{ "id", "nplurals=1; plural=0;" },
	{ "fr", "nplurals=2; plural=(n > 1);" },
	{ "pt_BR", "nplurals=2; plural=(n > 1);" },
	{ "ru", "nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : "
	    "n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);" },
	{ "uk", "nplurals=3; plural=(n%10==1 && n%100!=11 ? 0 : "
	    "n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);" },
	{ "pl", "nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && "
	    "(n%100<10 || n%100>=20) ? 1 : 2);" },
	{ "cs", "nplurals=3; plural=(n==1) ? 0 : (n>=2 && n<=4) ? 1 : 2;" },
	{ "sk", "nplurals=3; plural=(n==1) ? 0 : (n>=2 && n<=4) ? 1 : 2;" },
	{ NULL, NULL }
};

/* "de_DE.UTF-8@euro" -> "de_DE"; returns a malloc'ed string. */
static char *
clean_locale(const char *l)
{
	size_t n = strcspn(l, ".@");

	return xstrndup(l, n);
}

static const char *
plural_for(const char *loc)
{
	int i;
	size_t lang = strcspn(loc, "_");

	for (i = 0; plurals[i].lang != NULL; i++)
		if (strcmp(plurals[i].lang, loc) == 0)
			return plurals[i].forms;
	for (i = 0; plurals[i].lang != NULL; i++)
		if (strlen(plurals[i].lang) == lang &&
		    strncmp(plurals[i].lang, loc, lang) == 0)
			return plurals[i].forms;
	return "nplurals=2; plural=(n != 1);";
}

static char *
find_template(const char *dir)
{
	DIR *d = opendir(dir != NULL ? dir : ".");
	struct dirent *e;
	char *found = NULL;
	int count = 0;

	if (d == NULL)
		die("cannot read directory '%s': %s", dir != NULL ? dir : ".",
		    strerror(errno));
	while ((e = readdir(d)) != NULL) {
		size_t n = strlen(e->d_name);

		if (n > 4 && strcmp(e->d_name + n - 4, ".pot") == 0) {
			free(found);
			found = xstrdup(e->d_name);
			count++;
		}
	}
	closedir(d);
	if (count != 1) {
		free(found);
		die(count == 0 ? "no input file given and no .pot file found"
		    : "more than one .pot file found; use --input");
	}
	return found;
}

static int
is_header_line(const char *line, size_t len, const char *field)
{
	size_t fl = strlen(field);

	return len > fl + 2 && line[0] == '"' &&
	    strncmp(line + 1, field, fl) == 0 && line[1 + fl] == ':';
}

#define NFIELDS 7
static const char *const field_names[NFIELDS] = {
	"PO-Revision-Date", "Last-Translator", "Language-Team", "Language",
	"Content-Type", "Content-Transfer-Encoding", "Plural-Forms"
};

/* Writes header field K; Plural-Forms is written only when absent. */
static void
emit_field(struct buf *out, int k, const char *loc, const char *ts)
{
	switch (k) {
	case 0:
		buf_printf(out, "\"PO-Revision-Date: %s\\n\"\n", ts);
		break;
	case 1:
		buf_adds(out, "\"Last-Translator: Automatically generated"
		    "\\n\"\n");
		break;
	case 2:
		buf_adds(out, "\"Language-Team: none\\n\"\n");
		break;
	case 3:
		buf_printf(out, "\"Language: %s\\n\"\n", loc);
		break;
	case 4:
		buf_adds(out, "\"Content-Type: text/plain; charset=UTF-8"
		    "\\n\"\n");
		break;
	case 5:
		buf_adds(out, "\"Content-Transfer-Encoding: 8bit\\n\"\n");
		break;
	default:
		buf_printf(out, "\"Plural-Forms: %s\\n\"\n", plural_for(loc));
		break;
	}
}

static void
emit_missing(struct buf *out, const int *done, const char *loc,
    const char *ts)
{
	int k;

	for (k = 0; k < NFIELDS; k++)
		if (!done[k])
			emit_field(out, k, loc, ts);
}

int
main(int argc, char **argv)
{
	struct state s;
	char **ops;
	int nops;
	char *text, *loc, *auto_in = NULL, *path;
	size_t len, pos = 0;
	struct buf out, in_path;
	char ts[64];
	int state = 0, done[NFIELDS] = { 0 };
	const char *tmpl;

	prog_name = "msginit";
	memset(&s, 0, sizeof s);
	ops = opt_parse(argc, argv, optdefs, cb, &s, &nops);
	free(ops);

	if (s.input != NULL) {
		tmpl = s.input;
	} else {
		auto_in = find_template(s.dir);
		tmpl = auto_in;
	}
	buf_init(&in_path);
	if (s.dir != NULL && tmpl[0] != '/' && strcmp(tmpl, "-") != 0) {
		buf_adds(&in_path, s.dir);
		buf_addc(&in_path, '/');
	}
	buf_adds(&in_path, tmpl);
	text = si_read_file(in_path.p, &len);

	if (s.locale != NULL) {
		loc = clean_locale(s.locale);
	} else {
		const char *e = getenv("LC_ALL");

		if (e == NULL || *e == '\0')
			e = getenv("LC_MESSAGES");
		if (e == NULL || *e == '\0')
			e = getenv("LANG");
		loc = clean_locale(e != NULL ? e : "");
	}
	if (strcmp(loc, "C") == 0 || strcmp(loc, "POSIX") == 0) {
		free(loc);
		loc = xstrdup("");
	}
	if (s.output != NULL) {
		path = xstrdup(s.output);
	} else {
		struct buf b;

		buf_init(&b);
		buf_adds(&b, loc[0] != '\0' ? loc : "messages");
		buf_adds(&b, ".po");
		path = b.p;
	}

	si_timestamp(ts, sizeof ts);
	buf_init(&out);
	while (pos < len) {
		const char *line = text + pos;
		const char *nl = memchr(line, '\n', len - pos);
		size_t ll = nl != NULL ? (size_t)(nl - line) : len - pos;
		int k, handled = 0;

		pos += ll + (nl != NULL ? 1 : 0);
		if (state == 0 && ll == 8 && strncmp(line, "#, fuzzy", 8) == 0)
			continue;
		if (state == 0 && ll == 8 && strncmp(line, "msgid \"\"", 8) == 0)
			state = 1;
		else if (state == 1 && ll >= 9 &&
		    strncmp(line, "msgstr \"\"", 9) == 0)
			state = 2;
		else if (state == 2 && ll > 0 && line[0] == '"') {
			for (k = 0; k < NFIELDS; k++) {
				if (!is_header_line(line, ll, field_names[k]))
					continue;
				done[k] = 1;
				if (k != 6) {
					emit_field(&out, k, loc, ts);
					handled = 1;
				}
				break;
			}
			if (handled)
				continue;
		} else if (state == 2) {
			emit_missing(&out, done, loc, ts);
			state = 3;
		}
		buf_addn(&out, line, ll);
		buf_addc(&out, '\n');
	}
	if (state == 2)
		emit_missing(&out, done, loc, ts);
	si_write_file(path, out.p, out.len);
	buf_free(&out);
	buf_free(&in_path);
	free(text);
	free(path);
	free(loc);
	free(auto_in);
	return 0;
}
