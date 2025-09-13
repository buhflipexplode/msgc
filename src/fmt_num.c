/* SPDX-License-Identifier: 0BSD */
/*
 * The format types whose directives are a percent sign and a number:
 * "ycp-format", "smalltalk-format" (both strict) and "qt-format".  The
 * arguments have no type; they are told apart by their number.
 */
#include "posix.h"

#include <ctype.h>

#include "fmtkind.h"

#define QT_NOT_SIMPLE 1u

/*
 * YCP and Smalltalk: "%" and one digit from 1 to 9 (a second digit is
 * text); "%%" is a percent sign.
 */
static void
parse_percent_number(const char *s, struct fspec *f)
{
	for (; *s != '\0'; s++) {
		if (*s != '%')
			continue;
		s++;
		if (*s == '%')
			continue;
		if (*s == '\0') {
			fspec_fail(f, "the string ends in the middle of a "
			    "directive");
			return;
		}
		if (*s < '1' || *s > '9') {
			fspec_fail(f, "a percent sign is not followed by a "
			    "digit from 1 to 9");
			return;
		}
		fspec_add_pos(f, (unsigned long)(*s - '0'), 0);
	}
}

void
fk_parse_ycp(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	parse_percent_number(s, f);
}

void
fk_parse_smalltalk(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	parse_percent_number(s, f);
}

/*
 * Qt: "%", an optional "L" and one or two digits.  Any other text is text.
 * A string without an "L" and with numbers of one digit is "simple"; a
 * translation of a simple string must be simple.
 */
void
fk_parse_qt(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	for (; *s != '\0'; s++) {
		unsigned long n;
		int digits = 0, l = 0;

		if (*s != '%')
			continue;
		if (s[1] == 'L') {
			l = 1;
			s++;
		}
		if (!isdigit((unsigned char)s[1]))
			continue;
		s++;
		n = (unsigned long)(*s - '0');
		digits = 1;
		if (isdigit((unsigned char)s[1])) {
			s++;
			n = n * 10 + (unsigned long)(*s - '0');
			digits = 2;
		}
		if (l || digits == 2)
			f->flags |= QT_NOT_SIMPLE;
		fspec_add_pos(f, n, 0);
	}
}

/* A translation of a simple original must be simple too. */
int
fk_qt_not_simple(const struct fspec *id, const struct fspec *str)
{
	return !(id->flags & QT_NOT_SIMPLE) && (str->flags & QT_NOT_SIMPLE);
}
