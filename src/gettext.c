/* SPDX-License-Identifier: 0BSD */
/*
 * gettext: print the translation of a message, using the C library.
 */
#include "posix.h"

#include <libintl.h>
#include <stdlib.h>
#include <string.h>

#include "gtcommon.h"
#include "util.h"
#include "version.h"

enum { O_DOMAIN = 1, O_CONTEXT, O_ESCAPES, O_IGNORED, O_NONL, O_SHELL,
	O_HELP, O_VERSION };

static const struct opt_def optdefs[] = {
	{ "domain", 'd', 1, O_DOMAIN },
	{ "context", 'c', 1, O_CONTEXT },
	{ NULL, 'e', 0, O_ESCAPES },
	{ NULL, 'E', 0, O_IGNORED },
	{ NULL, 'n', 0, O_NONL },
	{ NULL, 's', 0, O_SHELL },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ NULL, 0, 0, 0 }
};

struct options {
	const char *domain, *context;
	int escapes, nonl, shell;
};

static void
opt_cb(int id, const char *arg, void *ctx)
{
	struct options *o = ctx;

	switch (id) {
	case O_DOMAIN: o->domain = arg; break;
	case O_CONTEXT: o->context = arg; break;
	case O_ESCAPES: o->escapes = 1; break;
	case O_NONL: o->nonl = 1; break;
	case O_SHELL: o->shell = 1; break;
	case O_HELP:
		printf(
"Usage: gettext [OPTION] [[TEXTDOMAIN] MSGID]\n"
"   or: gettext [OPTION] -s [MSGID]...\n"
"\n"
"Print the translation of MSGID in the current locale.  With two operands\n"
"the first one names the text domain; otherwise the domain comes from -d\n"
"or the TEXTDOMAIN environment variable.  TEXTDOMAINDIR names the directory\n"
"that holds the catalogs.\n"
"\n"
"  -d, --domain=TEXTDOMAIN  look the message up in this text domain\n"
"  -c, --context=CONTEXT    look the message up with this context\n"
"  -e                       expand \\n, \\t, \\\\ and octal escapes in MSGID\n"
"  -E                       accepted, no effect\n"
"  -n                       with -s, leave out the final newline\n"
"  -s                       translate every operand, join the results with\n"
"                           spaces and end with a newline\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n");
		exit(0);
	case O_VERSION:
		print_version("gettext");
		exit(0);
	default:
		break;
	}
}

/* Writes the translation of MSGID. */
static void
put_lookup(const struct options *o, const char *domain, const char *msgid)
{
	if (o->context != NULL) {
		char *key = gt_ctxkey(o->context, msgid);
		const char *r = domain != NULL ? dgettext(domain, key) :
		    gettext(key);

		gt_put(r == key ? msgid : r);
		free(key);
		return;
	}
	gt_put(domain != NULL ? dgettext(domain, msgid) : gettext(msgid));
}

int
main(int argc, char **argv)
{
	struct options o;
	const char *domain;
	char **ops;
	int nops, i;

	prog_name = "gettext";
	memset(&o, 0, sizeof o);
	opt_stop_at_operand = 1;
	ops = opt_parse(argc, argv, optdefs, opt_cb, &o, &nops);

	domain = o.domain != NULL ? o.domain : getenv("TEXTDOMAIN");
	if (o.shell) {
		gt_init(domain);
		for (i = 0; i < nops; i++) {
			char *id = o.escapes ? gt_unescape(ops[i]) :
			    xstrdup(ops[i]);

			if (i > 0)
				gt_put(" ");
			put_lookup(&o, domain, id);
			free(id);
		}
		if (!o.nonl)
			gt_put("\n");
	} else {
		char *id;

		if (nops == 0)
			die("missing arguments");
		if (nops > 2)
			die("too many arguments");
		if (nops == 2)
			domain = ops[0];
		gt_init(domain);
		id = o.escapes ? gt_unescape(ops[nops - 1]) :
		    xstrdup(ops[nops - 1]);
		put_lookup(&o, domain, id);
		free(id);
	}
	gt_finish();
	free(ops);
	return 0;
}
