/* SPDX-License-Identifier: 0BSD */
/*
 * xgettext stand-in.  Extracts nothing: writes a template that holds only
 * the header entry.
 */
#include "posix.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "standin.h"
#include "util.h"

enum {
	O_HELP = 1, O_VERSION, O_OUTPUT, O_DOMAIN, O_OUTDIR, O_DIR, O_FILES,
	O_PKGNAME, O_PKGVER, O_BUGS, O_HOLDER, O_OMIT, O_JOIN, O_FORCE, O_IGNORED
};

static const struct opt_def optdefs[] = {
	{ "output", 'o', 1, O_OUTPUT },
	{ "default-domain", 'd', 1, O_DOMAIN },
	{ "output-dir", 'p', 1, O_OUTDIR },
	{ "directory", 'D', 1, O_DIR },
	{ "files-from", 'f', 1, O_FILES },
	{ "package-name", 0, 1, O_PKGNAME },
	{ "package-version", 0, 1, O_PKGVER },
	{ "msgid-bugs-address", 0, 1, O_BUGS },
	{ "copyright-holder", 0, 1, O_HOLDER },
	{ "omit-header", 0, 0, O_OMIT },
	{ "join-existing", 'j', 0, O_JOIN },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ "language", 'L', 1, O_IGNORED },
	{ "from-code", 0, 1, O_IGNORED },
	{ "keyword", 'k', 2, O_IGNORED },
	{ "flag", 0, 1, O_IGNORED },
	{ "exclude-file", 'x', 1, O_IGNORED },
	{ "add-comments", 'c', 2, O_IGNORED },
	{ "add-location", 0, 2, O_IGNORED },
	{ "extract-all", 'a', 0, O_IGNORED },
	{ "c++", 'C', 0, O_IGNORED },
	{ "escape", 'E', 0, O_IGNORED },
	{ "no-escape", 'e', 0, O_IGNORED },
	{ "foreign-user", 0, 0, O_IGNORED },
	{ "force-po", 0, 0, O_FORCE },
	{ "indent", 'i', 0, O_IGNORED },
	{ "line-number", 'n', 0, O_IGNORED },
	{ "no-location", 0, 0, O_IGNORED },
	{ "msgstr-prefix", 'm', 2, O_IGNORED },
	{ "msgstr-suffix", 'M', 2, O_IGNORED },
	{ "no-wrap", 0, 0, O_IGNORED },
	{ "width", 'w', 1, O_IGNORED },
	{ "sort-output", 's', 0, O_IGNORED },
	{ "sort-by-file", 'F', 0, O_IGNORED },
	{ "strict", 0, 0, O_IGNORED },
	{ "stringtable-output", 0, 0, O_IGNORED },
	{ "properties-output", 0, 0, O_IGNORED },
	{ "style", 0, 1, O_IGNORED },
	{ "color", 0, 2, O_IGNORED },
	{ "check", 0, 1, O_IGNORED },
	{ "boost", 0, 2, O_IGNORED },
	{ "debug", 0, 0, O_IGNORED },
	{ "sentence-end", 0, 1, O_IGNORED },
	{ "trigraphs", 'T', 0, O_IGNORED },
	{ "use-first", 0, 0, O_IGNORED },
	{ "verbose", 'v', 0, O_IGNORED },
	{ NULL, 0, 0, 0 }
};

struct state {
	const char *output, *domain, *outdir, *dir, *filesfrom;
	const char *pkgname, *pkgver, *bugs, *holder;
	int omit, join, force;
};

static void
cb(int id, const char *arg, void *ctx)
{
	struct state *s = ctx;

	switch (id) {
	case O_OUTPUT: s->output = arg; break;
	case O_DOMAIN: s->domain = arg; break;
	case O_OUTDIR: s->outdir = arg; break;
	case O_DIR: s->dir = arg; break;
	case O_FILES: s->filesfrom = arg; break;
	case O_PKGNAME: s->pkgname = arg; break;
	case O_PKGVER: s->pkgver = arg; break;
	case O_BUGS: s->bugs = arg; break;
	case O_HOLDER: s->holder = arg; break;
	case O_OMIT: s->omit = 1; break;
	case O_JOIN: s->join = 1; break;
	case O_FORCE: s->force = 1; break;
	case O_VERSION:
		print_version("xgettext");
		exit(0);
	case O_HELP:
		printf(
"Usage: xgettext [OPTION]... [INPUTFILE]...\n"
"\n"
"Stand-in: extracts no messages.  It writes a template (.pot) that has a\n"
"header entry only.\n"
"\n"
"  -o, --output=FILE          write to FILE ('-': standard output)\n"
"  -d, --default-domain=NAME  write to NAME.po (default: messages.po)\n"
"  -p, --output-dir=DIR       directory for the output file\n"
"  -D, --directory=DIR        directory searched for input files\n"
"  -f, --files-from=FILE      read the list of input files from FILE\n"
"      --package-name=NAME, --package-version=VER,\n"
"      --msgid-bugs-address=ADDR, --copyright-holder=STRING\n"
"                             fill in the header\n"
"      --omit-header          do not write the header entry\n"
"  -j, --join-existing        leave an existing output file untouched\n"
"      --force-po             write a file even when no input file is listed\n"
"  -h, --help                 display this help and exit\n"
"  -V, --version              output version information and exit\n"
"\n"
"All other xgettext options are accepted and ignored.\n");
		exit(0);
	default:
		break;
	}
}

static void
check_readable(const struct state *s, const char *name)
{
	struct buf b;
	FILE *f;

	if (strcmp(name, "-") == 0)
		return;
	buf_init(&b);
	if (s->dir != NULL && name[0] != '/') {
		buf_adds(&b, s->dir);
		buf_addc(&b, '/');
	}
	buf_adds(&b, name);
	f = fopen(b.p, "rb");
	if (f == NULL)
		die("cannot open '%s' for reading: %s", b.p, strerror(errno));
	fclose(f);
	buf_free(&b);
}

int
main(int argc, char **argv)
{
	struct state s;
	char **ops;
	int nops, i, ninputs;
	struct buf out, path;
	char ts[64];
	const char *dest;

	prog_name = "xgettext";
	memset(&s, 0, sizeof s);
	ops = opt_parse(argc, argv, optdefs, cb, &s, &nops);
	ninputs = nops;
	for (i = 0; i < nops; i++)
		check_readable(&s, ops[i]);
	if (s.filesfrom != NULL) {
		size_t len, pos = 0;
		char *list = si_read_file(s.filesfrom, &len);

		while (pos < len) {
			const char *line = list + pos;
			const char *nl = memchr(line, '\n', len - pos);
			size_t ll = nl != NULL ? (size_t)(nl - line) : len - pos;
			char *name;

			pos += ll + (nl != NULL ? 1 : 0);
			while (ll > 0 && (line[ll - 1] == ' ' ||
			    line[ll - 1] == '\t' || line[ll - 1] == '\r'))
				ll--;
			while (ll > 0 && (*line == ' ' || *line == '\t')) {
				line++;
				ll--;
			}
			if (ll == 0 || *line == '#')
				continue;
			name = xstrndup(line, ll);
			check_readable(&s, name);
			free(name);
			ninputs++;
		}
		free(list);
	} else if (nops == 0) {
		free(ops);
		usage_error("no input file given");
	}
	if (ninputs == 0 && !s.force) {
		free(ops);
		return 0;
	}

	buf_init(&path);
	if (s.output != NULL && (strcmp(s.output, "-") == 0 ||
	    s.output[0] == '/' || s.outdir == NULL)) {
		buf_adds(&path, s.output);
	} else {
		if (s.outdir != NULL) {
			buf_adds(&path, s.outdir);
			buf_addc(&path, '/');
		}
		if (s.output != NULL) {
			buf_adds(&path, s.output);
		} else {
			buf_adds(&path, s.domain != NULL ? s.domain :
			    "messages");
			buf_adds(&path, ".po");
		}
	}
	dest = path.p;

	if (s.join && strcmp(dest, "-") != 0) {
		FILE *f = fopen(dest, "rb");

		if (f == NULL)
			die("cannot open '%s' for reading: %s", dest,
			    strerror(errno));
		fclose(f);
		buf_free(&path);
		free(ops);
		return 0;
	}

	buf_init(&out);
	if (!s.omit) {
		si_timestamp(ts, sizeof ts);
		buf_adds(&out, "# Message catalog template.\n");
		buf_printf(&out, "# Copyright (C) YEAR %s\n", s.holder != NULL ?
		    s.holder : "THE PACKAGE'S COPYRIGHT HOLDER");
		buf_adds(&out, "#\n#, fuzzy\nmsgid \"\"\nmsgstr \"\"\n");
		buf_printf(&out, "\"Project-Id-Version: %s %s\\n\"\n",
		    s.pkgname != NULL ? s.pkgname : "PACKAGE",
		    s.pkgver != NULL ? s.pkgver : "VERSION");
		buf_printf(&out, "\"Report-Msgid-Bugs-To: %s\\n\"\n",
		    s.bugs != NULL ? s.bugs : "");
		buf_printf(&out, "\"POT-Creation-Date: %s\\n\"\n", ts);
		buf_adds(&out,
		    "\"PO-Revision-Date: YEAR-MO-DA HO:MI+ZONE\\n\"\n"
		    "\"Last-Translator: FULL NAME <EMAIL@ADDRESS>\\n\"\n"
		    "\"Language-Team: LANGUAGE <LL@li.org>\\n\"\n"
		    "\"Language: \\n\"\n"
		    "\"MIME-Version: 1.0\\n\"\n"
		    "\"Content-Type: text/plain; charset=UTF-8\\n\"\n"
		    "\"Content-Transfer-Encoding: 8bit\\n\"\n");
	}
	si_write_file(dest, out.p, out.len);
	buf_free(&out);
	buf_free(&path);
	free(ops);
	return 0;
}
