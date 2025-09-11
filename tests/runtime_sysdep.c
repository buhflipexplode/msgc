/* SPDX-License-Identifier: 0BSD */
/*
 * Looks up messages whose ids contain <inttypes.h> macros, as C programs
 * write them, in the catalog that msgfmt makes from data/sysdep.po.
 * Usage: runtime_sysdep DIR [full].  Without "full" only the lookups that
 * every reader of system-dependent strings resolves are made.  The first
 * output line says which kind of C library this is.
 */
#include <inttypes.h>
#include <locale.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gettext.h"

#define D "sd"

int
main(int argc, char **argv)
{
	int full = argc > 2 && strcmp(argv[2], "full") == 0;

	if (argc < 2)
		return 2;
	if (setlocale(LC_ALL, "") == NULL)
		return 77;
	bindtextdomain(D, argv[1]);
	bind_textdomain_codeset(D, "UTF-8");
	textdomain(D);
#ifdef __GLIBC__
	puts("reader: glibc");
#else
	puts("reader: other");
#endif
	printf(dgettext(D, "count=%" PRId64), (int64_t)42);
	putchar('\n');
	printf(dgettext(D, "u32=%" PRIu32 " and max=%" PRIuMAX), (uint32_t)7,
	    (uintmax_t)9);
	putchar('\n');
	printf(dgettext(D, "ptr=%5" PRIxPTR " same=%" PRIxPTR),
	    (uintptr_t)255, (uintptr_t)255);
	putchar('\n');
	printf(dgettext(D, "mixed %" PRIdPTR " %" PRId64), (intptr_t)1,
	    (int64_t)2);
	putchar('\n');
	printf(pgettext("ctx", "with context %" PRIo16), (uint16_t)8);
	putchar('\n');
	printf(ngettext("%" PRId64 " file", "%" PRId64 " files", 1),
	    (int64_t)1);
	putchar('\n');
	printf(ngettext("%" PRId64 " file", "%" PRId64 " files", 2),
	    (int64_t)2);
	putchar('\n');
	puts(gettext("not in the catalog"));
	if (full) {
		/* forms for the other platform, and precedence rules */
		printf(gettext("long %ld"), 5L);
		putchar('\n');
		printf(gettext("long %lld"), 6LL);
		putchar('\n');
		puts(gettext("first %lu"));
		puts(gettext("first %llu"));
		puts(gettext("literal <PRId64> and %%<PRId64> and "
		    "%<PRIfoo>"));
	}
	return 0;
}
