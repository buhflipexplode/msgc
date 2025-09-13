/* SPDX-License-Identifier: 0BSD */
/* The flag words of the format types, shared by every program that reads PO
 * files. */
#include "posix.h"

#include <string.h>

#include "fmtkind.h"

static const char *const flags[FK_COUNT] = {
	"c-format",
	"gcc-internal-format",
	"gfc-internal-format",
	"perl-format",
	"perl-brace-format",
	"objc-format",
	"tcl-format",
	"sh-printf-format",
	"awk-format",
	"php-format",
	"librep-format",
	"modula2-format",
	"ycp-format",
	"smalltalk-format",
	"qt-format",
};

int
fk_find(const char *word, size_t n)
{
	int k;

	for (k = 0; k < FK_COUNT; k++)
		if (strlen(flags[k]) == n && strncmp(flags[k], word, n) == 0)
			return k;
	return -1;
}

const char *
fk_flag(int kind)
{
	return flags[kind];
}
