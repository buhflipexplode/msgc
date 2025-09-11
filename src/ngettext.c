/* SPDX-License-Identifier: 0BSD */
/*
 * ngettext: print the translation of a message that has a plural form,
 * using the C library.
 */
#include "posix.h"

#include <libintl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "gtcommon.h"
#include "util.h"
#include "version.h"

enum { O_DOMAIN = 1, O_CONTEXT, O_ESCAPES, O_IGNORED, O_HELP, O_VERSION };

static const struct opt_def optdefs[] = {
	{ "domain", 'd', 1, O_DOMAIN },
	{ "context", 'c', 1, O_CONTEXT },
	{ NULL, 'e', 0, O_ESCAPES },
	{ NULL, 'E', 0, O_IGNORED },
	{ "help", 'h', 0, O_HELP },
	{ "version", 'V', 0, O_VERSION },
	{ NULL, 0, 0, 0 }
};

struct options {
	const char *domain, *context;
	int escapes;
};

/* The count used when the operand is not a number that fits. */
#define BAD_COUNT 99UL

static void
opt_cb(int id, const char *arg, void *ctx)
{
	struct options *o = ctx;

	switch (id) {
	case O_DOMAIN: o->domain = arg; break;
	case O_CONTEXT: o->context = arg; break;
	case O_ESCAPES: o->escapes = 1; break;
	case O_HELP:
		printf(
"Usage: ngettext [OPTION] [TEXTDOMAIN] MSGID MSGID-PLURAL COUNT\n"
"\n"
"Print the translation of MSGID, or of MSGID-PLURAL, in the form that the\n"
"current locale uses for COUNT.  With four operands the first one names the\n"
"text domain; otherwise the domain comes from -d or the TEXTDOMAIN\n"
"environment variable.  TEXTDOMAINDIR names the directory that holds the\n"
"catalogs.  A COUNT that is not a plain decimal number is taken as 99.\n"
"\n"
"  -d, --domain=TEXTDOMAIN  look the message up in this text domain\n"
"  -c, --context=CONTEXT    look the message up with this context\n"
"  -e                       expand \\n, \\t, \\\\ and octal escapes in the ids\n"
"  -E                       accepted, no effect\n"
"  -h, --help               display this help and exit\n"
"  -V, --version            output version information and exit\n");
		exit(0);
	case O_VERSION:
		print_version("ngettext");
		exit(0);
	default:
		break;
	}
}

/* A plain decimal count that fits an unsigned long, else BAD_COUNT. */
static unsigned long
parse_count(const char *s)
{
	unsigned long v = 0;

	if (*s == '\0')
		return BAD_COUNT;
	for (; *s != '\0'; s++) {
		unsigned d;

		if (*s < '0' || *s > '9')
			return BAD_COUNT;
		d = (unsigned)(*s - '0');
		if (v > (ULONG_MAX - d) / 10)
			return BAD_COUNT;
		v = v * 10 + d;
	}
	return v;
}

int
main(int argc, char **argv)
{
	struct options o;
	const char *domain, *r;
	char **ops, *id, *pl, *key = NULL;
	int nops, k;
	unsigned long n;

	prog_name = "ngettext";
	memset(&o, 0, sizeof o);
	opt_stop_at_operand = 1;
	ops = opt_parse(argc, argv, optdefs, opt_cb, &o, &nops);

	domain = o.domain != NULL ? o.domain : getenv("TEXTDOMAIN");
	if (nops < 3)
		die("missing arguments");
	if (nops > 4)
		die("too many arguments");
	k = nops - 3;
	if (k == 1)
		domain = ops[0];
	gt_init(domain);
	id = o.escapes ? gt_unescape(ops[k]) : xstrdup(ops[k]);
	pl = o.escapes ? gt_unescape(ops[k + 1]) : xstrdup(ops[k + 1]);
	n = parse_count(ops[k + 2]);

	if (o.context != NULL) {
		key = gt_ctxkey(o.context, id);
		r = domain != NULL ? dngettext(domain, key, pl, n) :
		    ngettext(key, pl, n);
		if (r == key)
			r = id;
	} else {
		r = domain != NULL ? dngettext(domain, id, pl, n) :
		    ngettext(id, pl, n);
	}
	gt_put(r);
	gt_finish();
	free(key);
	free(id);
	free(pl);
	free(ops);
	return 0;
}
