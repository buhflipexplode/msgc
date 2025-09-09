/* SPDX-License-Identifier: 0BSD */
/*
 * msgmerge stand-in.  Does not merge: DEF.po is copied to the output
 * unchanged, or left alone with --update.
 */
#include "posix.h"

#include <stdlib.h>
#include <string.h>

#include "standin.h"
#include "util.h"

enum { O_HELP = 1, O_VERSION, O_OUTPUT, O_UPDATE, O_IGNORED };

static const struct opt_def optdefs[] = {
	{ "output-file", 'o', 1, O_OUTPUT },
	{ "update", 'U', 0, O_UPDATE },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ "directory", 'D', 1, O_IGNORED },
	{ "compendium", 'C', 1, O_IGNORED },
	{ "width", 'w', 1, O_IGNORED },
	{ "lang", 0, 1, O_IGNORED },
	{ "suffix", 0, 1, O_IGNORED },
	{ "backup", 0, 1, O_IGNORED },
	{ "color", 0, 2, O_IGNORED },
	{ "style", 0, 1, O_IGNORED },
	{ "add-location", 0, 2, O_IGNORED },
	{ "multi-domain", 'm', 0, O_IGNORED },
	{ "for-msgfmt", 0, 0, O_IGNORED },
	{ "no-fuzzy-matching", 'N', 0, O_IGNORED },
	{ "previous", 0, 0, O_IGNORED },
	{ "properties-input", 0, 0, O_IGNORED },
	{ "properties-output", 0, 0, O_IGNORED },
	{ "stringtable-input", 0, 0, O_IGNORED },
	{ "stringtable-output", 0, 0, O_IGNORED },
	{ "quiet", 'q', 0, O_IGNORED },
	{ "silent", 0, 0, O_IGNORED },
	{ "verbose", 'v', 0, O_IGNORED },
	{ "indent", 'i', 0, O_IGNORED },
	{ "escape", 'E', 0, O_IGNORED },
	{ "no-escape", 'e', 0, O_IGNORED },
	{ "force-po", 0, 0, O_IGNORED },
	{ "line-number", 'n', 0, O_IGNORED },
	{ "no-location", 0, 0, O_IGNORED },
	{ "no-wrap", 0, 0, O_IGNORED },
	{ "sort-output", 's', 0, O_IGNORED },
	{ "sort-by-file", 'F', 0, O_IGNORED },
	{ "strict", 0, 0, O_IGNORED },
	{ "update-backup", 0, 0, O_IGNORED },
	{ NULL, 0, 0, 0 }
};

struct state {
	const char *output;
	int update;
};

static void
cb(int id, const char *arg, void *ctx)
{
	struct state *s = ctx;

	switch (id) {
	case O_OUTPUT: s->output = arg; break;
	case O_UPDATE: s->update = 1; break;
	case O_VERSION:
		print_version("msgmerge");
		exit(0);
	case O_HELP:
		printf(
"Usage: msgmerge [OPTION]... DEF.po REF.pot\n"
"\n"
"Stand-in: copies DEF.po unchanged to the output; no merging is done.\n"
"\n"
"  -o, --output-file=FILE   write to FILE ('-' or default: standard output)\n"
"  -U, --update             leave DEF.po untouched\n"
"      --for-msgfmt         accepted, no effect\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n"
"\n"
"All other msgmerge options are accepted and ignored.\n");
		exit(0);
	default:
		break;
	}
}

int
main(int argc, char **argv)
{
	struct state s;
	char **ops;
	int nops;
	char *def, *ref;
	size_t dl, rl;

	prog_name = "msgmerge";
	memset(&s, 0, sizeof s);
	ops = opt_parse(argc, argv, optdefs, cb, &s, &nops);
	if (nops != 2) {
		free(ops);
		usage_error(nops < 2 ? "missing arguments" :
		    "too many arguments");
	}
	def = si_read_file(ops[0], &dl);
	ref = si_read_file(ops[1], &rl);
	if (!s.update)
		si_write_file(s.output != NULL ? s.output : "-", def, dl);
	free(def);
	free(ref);
	free(ops);
	return 0;
}
