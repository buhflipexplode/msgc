/* SPDX-License-Identifier: 0BSD */
/*
 * Looks messages up in catalogs written by msgfmt, using the C library's
 * libintl through gettext.h.  Usage: runtime DIR [bulk COUNT]
 * Exit status 77 means that the environment cannot run the test.
 */
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gettext.h"

static void
plurals(void)
{
	static const unsigned long ns[] = { 0, 1, 2, 4, 5, 11, 12, 21, 22, 25,
	    101, 102, 111, 112, 122, 1000 };
	size_t i;

	for (i = 0; i < sizeof ns / sizeof ns[0]; i++) {
		printf("files %lu: ", ns[i]);
		printf(ngettext("%d file", "%d files", ns[i]), (int)ns[i]);
		printf(" | ");
		printf(npgettext("dir", "%d folder", "%d folders", ns[i]),
		    (int)ns[i]);
		printf("\n");
	}
}

static int
bulk(int count)
{
	char id[64], want[64], ctx[64];
	int i, bad = 0;

	for (i = 1; i <= count; i++) {
		sprintf(id, "key%d", i);
		sprintf(want, "val%d", i);
		if (strcmp(dgettext("rt", id), want) != 0) {
			printf("bulk: %s gave %s\n", id, dgettext("rt", id));
			bad++;
		}
		sprintf(ctx, "ctx%d", i % 7);
		sprintf(want, "cval%d_%d", i % 7, i);
		if (strcmp(dpgettext_expr("rt", ctx, id), want) != 0) {
			printf("bulk: %s/%s gave %s\n", ctx, id,
			    dpgettext_expr("rt", ctx, id));
			bad++;
		}
	}
	sprintf(id, "key%d", count + 1);
	if (strcmp(dgettext("rt", id), id) != 0) {
		printf("bulk: missing key found\n");
		bad++;
	}
	printf("bulk %d: %s\n", count, bad ? "FAILED" : "ok");
	return bad != 0;
}

int
main(int argc, char **argv)
{
	if (argc < 2)
		return 2;
	if (setlocale(LC_ALL, "") == NULL ||
	    strcmp(setlocale(LC_MESSAGES, NULL), "C") == 0) {
		fprintf(stderr, "no usable locale\n");
		return 77;
	}
	bindtextdomain("rt", argv[1]);
	bind_textdomain_codeset("rt", "UTF-8");
	bindtextdomain("rt2", argv[1]);
	bind_textdomain_codeset("rt2", "UTF-8");
	textdomain("rt");

	if (argc >= 4 && strcmp(argv[2], "bulk") == 0)
		return bulk(atoi(argv[3]));

	printf("hello: %s\n", gettext("hello"));
	printf("accent: %s\n", gettext("caf\303\251"));
	printf("missing: %s\n", gettext("not in the catalog"));
	printf("fuzzy: %s\n", gettext("fuzzy"));
	printf("empty: %s\n", gettext("empty"));
	printf("no context: %s\n", gettext("Open"));
	printf("menu: %s\n", pgettext("menu", "Open"));
	printf("verb: %s\n", pgettext("verb", "Open"));
	printf("unknown context: %s\n", pgettext("other", "Open"));
	printf("expr: %s\n", pgettext_expr("menu", "Open"));
	printf("newline: %s\n", gettext("line\nbreak"));
	plurals();
	printf("untranslated plural 1: %s\n", ngettext("x", "xs", 1));
	printf("untranslated plural 2: %s\n", ngettext("x", "xs", 2));
	printf("unknown ctx plural 1: %s\n", npgettext("q", "one", "many", 1));
	printf("unknown ctx plural 5: %s\n", npgettext("q", "one", "many", 5));
	printf("rt2 hello: %s\n", dgettext("rt2", "hello"));
	printf("rt2 apple 0: %s\n", dngettext("rt2", "apple", "apples", 0));
	printf("rt2 apple 1: %s\n", dngettext("rt2", "apple", "apples", 1));
	printf("rt2 apple 2: %s\n", dngettext("rt2", "apple", "apples", 2));
	printf("rt2 other: %s\n", dgettext("rt2", "Open"));
	return 0;
}
