/* SPDX-License-Identifier: 0BSD */
/*
 * Exercises every name provided by gettext.h.  No catalog is bound, so
 * with ENABLE_NLS=1 and ENABLE_NLS=0 the output must be identical.
 */
#include <stdio.h>
#include <string.h>

#include "gettext.h"

#define _(s) gettext(s)

static int calls;

static unsigned long
count(unsigned long n)
{
	calls++;
	return n;
}

int
main(void)
{
	const char *dom = "msgc-test";
	const char *ctx = "menu";
	const char *id = "Open";
	const char *s;

	(void) bindtextdomain(dom, "/nonexistent");
	(void) bind_textdomain_codeset(dom, "UTF-8");
	s = textdomain(dom);
	printf("textdomain: %s\n", s != NULL ? "set" : "null");

	printf("gettext: %s\n", _("hello"));
	printf("dgettext: %s\n", dgettext(dom, "hello"));
	printf("dcgettext: %s\n", dcgettext(dom, "hello", LC_MESSAGES));
	printf("ngettext 1: %s\n", ngettext("one file", "many files", 1));
	printf("ngettext 2: %s\n", ngettext("one file", "many files", 2));
	printf("ngettext 0: %s\n", ngettext("one file", "many files", 0));
	printf("dngettext: %s\n", dngettext(dom, "one file", "many files", 5));
	printf("dcngettext: %s\n",
	    dcngettext(dom, "one file", "many files", 1, LC_MESSAGES));
	printf("ngettext evaluates n once: %s\n",
	    ngettext("one", "many", count(1)));
	printf("calls: %d\n", calls);

	printf("pgettext: %s\n", pgettext("menu", "Open"));
	printf("dpgettext: %s\n", dpgettext(dom, "menu", "Open"));
	printf("dcpgettext: %s\n",
	    dcpgettext(dom, "menu", "Open", LC_MESSAGES));
	printf("npgettext 1: %s\n",
	    npgettext("dir", "one folder", "many folders", 1));
	printf("npgettext 3: %s\n",
	    npgettext("dir", "one folder", "many folders", 3));
	printf("dnpgettext: %s\n",
	    dnpgettext(dom, "dir", "one folder", "many folders", 2));
	printf("dcnpgettext: %s\n",
	    dcnpgettext(dom, "dir", "one folder", "many folders", 1,
	    LC_MESSAGES));

	printf("pgettext_expr: %s\n", pgettext_expr(ctx, id));
	printf("dpgettext_expr: %s\n", dpgettext_expr(dom, ctx, id));
	printf("dcpgettext_expr: %s\n",
	    dcpgettext_expr(dom, ctx, id, LC_MESSAGES));
	printf("npgettext_expr: %s\n",
	    npgettext_expr(ctx, "one thing", "many things", 1));
	printf("dnpgettext_expr: %s\n",
	    dnpgettext_expr(dom, ctx, "one thing", "many things", 4));
	printf("dcnpgettext_expr: %s\n",
	    dcnpgettext_expr(dom, ctx, "one thing", "many things", 0,
	    LC_MESSAGES));
	{
		char longctx[2000];
		char longid[2000];

		memset(longctx, 'c', sizeof longctx - 1);
		longctx[sizeof longctx - 1] = '\0';
		memset(longid, 'm', sizeof longid - 1);
		longid[sizeof longid - 1] = '\0';
		printf("long context: %d\n",
		    strcmp(pgettext_expr(longctx, longid), longid) == 0);
	}
	return 0;
}
