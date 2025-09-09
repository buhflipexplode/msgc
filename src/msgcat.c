/* SPDX-License-Identifier: 0BSD */
/*
 * msgcat, reduced: reads PO files and writes one catalog.  The first
 * definition of a message wins.  Comments and source references are not
 * preserved; no line wrapping is done.
 */
#include "posix.h"

#include <stdlib.h>
#include <string.h>

#include "po.h"
#include "standin.h"
#include "util.h"

enum { O_HELP = 1, O_VERSION, O_OUTPUT, O_FILES, O_IGNORED };

static const struct opt_def optdefs[] = {
	{ "output-file", 'o', 1, O_OUTPUT },
	{ "files-from", 'f', 1, O_FILES },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ "use-first", 0, 0, O_IGNORED },
	{ "directory", 'D', 1, O_IGNORED },
	{ "to-code", 't', 1, O_IGNORED },
	{ "no-wrap", 0, 0, O_IGNORED },
	{ "width", 'w', 1, O_IGNORED },
	{ "sort-output", 's', 0, O_IGNORED },
	{ "sort-by-file", 'F', 0, O_IGNORED },
	{ "no-location", 0, 0, O_IGNORED },
	{ "add-location", 0, 2, O_IGNORED },
	{ "strict", 0, 0, O_IGNORED },
	{ "force-po", 0, 0, O_IGNORED },
	{ "indent", 'i', 0, O_IGNORED },
	{ "escape", 'E', 0, O_IGNORED },
	{ "no-escape", 'e', 0, O_IGNORED },
	{ "color", 0, 2, O_IGNORED },
	{ "style", 0, 1, O_IGNORED },
	{ "more-than", 0, 1, O_IGNORED },
	{ "less-than", 0, 1, O_IGNORED },
	{ "unique", 'u', 0, O_IGNORED },
	{ "properties-input", 'P', 0, O_IGNORED },
	{ "properties-output", 0, 0, O_IGNORED },
	{ "stringtable-input", 0, 0, O_IGNORED },
	{ "stringtable-output", 0, 0, O_IGNORED },
	{ NULL, 0, 0, 0 }
};

struct state {
	const char *output;
};

static void
cb(int id, const char *arg, void *ctx)
{
	struct state *s = ctx;

	switch (id) {
	case O_OUTPUT: s->output = arg; break;
	case O_VERSION:
		print_version("msgcat");
		exit(0);
	case O_HELP:
		printf(
"Usage: msgcat [OPTION]... [FILE]...\n"
"\n"
"Reduced version: concatenates PO files, keeping the first definition of\n"
"each message.  Comments and source references are dropped.\n"
"\n"
"  -o, --output-file=FILE   write to FILE (default: standard output)\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n"
"\n"
"All other msgcat options are accepted and ignored.\n");
		exit(0);
	default:
		break;
	}
}

static int
same_key(const struct po_msg *a, const struct po_msg *b)
{
	if ((a->ctxt == NULL) != (b->ctxt == NULL))
		return 0;
	if (a->ctxt != NULL && strcmp(a->ctxt, b->ctxt) != 0)
		return 0;
	return strcmp(a->msgid, b->msgid) == 0;
}

int
main(int argc, char **argv)
{
	struct state s;
	char **ops;
	int nops, fi, rc = 0;
	size_t i, j;
	struct buf out;
	struct po_list *lists;
	char **texts;

	prog_name = "msgcat";
	memset(&s, 0, sizeof s);
	ops = opt_parse(argc, argv, optdefs, cb, &s, &nops);
	if (nops == 0) {
		ops[0] = (char *)"-";
		nops = 1;
	}
	lists = xcalloc((size_t)nops, sizeof *lists);
	texts = xcalloc((size_t)nops, sizeof *texts);
	buf_init(&out);
	for (fi = 0; fi < nops; fi++) {
		size_t len;

		texts[fi] = si_read_file(ops[fi], &len);
		if (po_parse(ops[fi], texts[fi], len, &lists[fi]) > 0)
			rc = 1;
	}
	if (rc == 0) {
		int fj;

		for (fi = 0; fi < nops; fi++)
			for (i = 0; i < lists[fi].n; i++) {
				const struct po_msg *m = &lists[fi].v[i];
				int dup = 0;

				for (fj = 0; fj <= fi && !dup; fj++)
					for (j = 0; j < (fj == fi ? i :
					    lists[fj].n); j++)
						if (same_key(&lists[fj].v[j],
						    m)) {
							dup = 1;
							break;
						}
				if (!dup)
					po_format_msg(&out, m);
			}
		si_write_file(s.output != NULL ? s.output : "-", out.p,
		    out.len);
	}
	for (fi = 0; fi < nops; fi++) {
		po_list_free(&lists[fi]);
		free(texts[fi]);
	}
	buf_free(&out);
	free(lists);
	free(texts);
	free(ops);
	return rc;
}
