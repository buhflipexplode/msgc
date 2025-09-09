/* SPDX-License-Identifier: 0BSD */
/*
 * msgunfmt: turn binary .mo files back into PO text.
 */
#include "posix.h"

#include <stdlib.h>
#include <string.h>

#include "mo.h"
#include "po.h"
#include "standin.h"
#include "util.h"

enum { O_HELP = 1, O_VERSION, O_OUTPUT, O_IGNORED };

static const struct opt_def optdefs[] = {
	{ "output-file", 'o', 1, O_OUTPUT },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ "no-wrap", 0, 0, O_IGNORED },
	{ "width", 'w', 1, O_IGNORED },
	{ "indent", 'i', 0, O_IGNORED },
	{ "sort-output", 's', 0, O_IGNORED },
	{ "strict", 0, 0, O_IGNORED },
	{ "escape", 'E', 0, O_IGNORED },
	{ "no-escape", 'e', 0, O_IGNORED },
	{ "color", 0, 2, O_IGNORED },
	{ "style", 0, 1, O_IGNORED },
	{ "force-po", 0, 0, O_IGNORED },
	{ "verbose", 'v', 0, O_IGNORED },
	{ NULL, 0, 0, 0 }
};

static void
cb(int id, const char *arg, void *ctx)
{
	const char **out = ctx;

	switch (id) {
	case O_OUTPUT: *out = arg; break;
	case O_VERSION:
		print_version("msgunfmt");
		exit(0);
	case O_HELP:
		printf(
"Usage: msgunfmt [OPTION]... [FILE.mo]...\n"
"\n"
"Writes the messages of binary .mo catalogs as PO text.  Only the plain\n"
"file mode is available (no Java, C# or Tcl input).\n"
"\n"
"  -o, --output-file=FILE   write to FILE (default: standard output)\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n"
"\n"
"All other msgunfmt options are accepted and ignored.\n");
		exit(0);
	default:
		break;
	}
}

/* Splits S (LEN bytes) at NULs into a malloc'ed array of copies. */
static char **
split_nul(const char *s, size_t len, int *count)
{
	char **v = NULL;
	int n = 0;
	size_t i = 0;

	for (;;) {
		size_t e = i;

		while (e < len && s[e] != '\0')
			e++;
		v = xrealloc(v, (size_t)(n + 1) * sizeof *v);
		v[n++] = xstrndup(s + i, e - i);
		if (e >= len)
			break;
		i = e + 1;
	}
	*count = n;
	return v;
}

int
main(int argc, char **argv)
{
	const char *output = NULL;
	char **ops;
	int nops, fi, rc = 0;
	struct buf out;

	prog_name = "msgunfmt";
	ops = opt_parse(argc, argv, optdefs, cb, &output, &nops);
	if (nops == 0) {
		ops[0] = (char *)"-";
		nops = 1;
	}
	buf_init(&out);
	for (fi = 0; fi < nops; fi++) {
		size_t len, n, i;
		char *data = si_read_file(ops[fi], &len);
		struct mo_item *items;

		if (mo_read((unsigned char *)data, len, &items, &n) != 0) {
			fprintf(stderr, "%s: %s: not a valid .mo file\n",
			    prog_name, ops[fi]);
			rc = 1;
			free(data);
			continue;
		}
		for (i = 0; i < n; i++) {
			struct po_msg m;
			const char *k = items[i].key;
			size_t kl = strlen(k);
			const char *sep;
			char *idcopy;
			int j;

			memset(&m, 0, sizeof m);
			sep = memchr(k, 4, kl);
			if (sep != NULL) {
				m.ctxt = xstrndup(k, (size_t)(sep - k));
				k = sep + 1;
				kl = strlen(k);
			}
			idcopy = xstrndup(k, kl);
			m.msgid = idcopy;
			if (items[i].keylen > (size_t)(k - items[i].key) + kl)
				m.msgid_plural = xstrndup(k + kl + 1,
				    strlen(k + kl + 1));
			m.str = split_nul(items[i].val, items[i].vallen, &m.nstr);
			if (m.msgid_plural == NULL && m.nstr > 1) {
				for (j = 1; j < m.nstr; j++)
					free(m.str[j]);
				m.nstr = 1;
			}
			po_format_msg(&out, &m);
			free(m.ctxt);
			free(m.msgid);
			free(m.msgid_plural);
			for (j = 0; j < m.nstr; j++)
				free(m.str[j]);
			free(m.str);
		}
		free(items);
		free(data);
	}
	if (rc == 0)
		si_write_file(output != NULL ? output : "-", out.p, out.len);
	buf_free(&out);
	free(ops);
	return rc;
}
