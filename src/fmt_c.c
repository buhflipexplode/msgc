/* SPDX-License-Identifier: 0BSD */
/*
 * The C format type: the directives of printf as parsed by fmtcheck.c,
 * handed to the generic comparison.
 */
#include "posix.h"

#include "fmtcheck.h"
#include "fmtkind.h"

void
fk_parse_c(const char *s, int is_msgid, struct fspec *out)
{
	struct cfmt c;
	int i;

	if (is_msgid)
		cfmt_parse_msgid(s, &c);
	else
		cfmt_parse(s, &c);
	if (!c.valid) {
		fspec_fail(out, c.why);
		return;
	}
	for (i = 0; i < c.n; i++)
		fspec_add_pos(out, (unsigned long)i + 1, c.type[i]);
}

void
fk_parse_objc(const char *s, int is_msgid, struct fspec *out)
{
	struct cfmt c;
	int i;

	cfmt_parse_objc(s, &c, is_msgid);
	if (!c.valid) {
		fspec_fail(out, c.why);
		return;
	}
	for (i = 0; i < c.n; i++)
		fspec_add_pos(out, (unsigned long)i + 1, c.type[i]);
}
