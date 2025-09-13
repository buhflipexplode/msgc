/* SPDX-License-Identifier: 0BSD */
/*
 * The Perl format types: "perl-format" (the directives of sprintf) and
 * "perl-brace-format" (named placeholders in braces).  The rules were found
 * by running the reference tool on many strings.
 */
#include "posix.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>

#include "fmtkind.h"

/* A number at *S (digits only); *OVF is set when it does not fit. */
static unsigned long
number(const char **s, int *ovf)
{
	unsigned long v = 0;

	while (isdigit((unsigned char)**s)) {
		unsigned d = (unsigned)(**s - '0');

		if (v > (ULONG_MAX - d) / 10)
			*ovf = 1;
		else
			v = v * 10 + d;
		(*s)++;
	}
	return v;
}

/* "N$" with N starting in 1 to 9 at *S; moves *S past it when found. */
static int
position(const char **s, unsigned long *pos, int *ovf)
{
	const char *q = *s;
	unsigned long v;

	if (*q < '1' || *q > '9')
		return 0;
	v = number(&q, ovf);
	if (*q != '$')
		return 0;
	*pos = v;
	*s = q + 1;
	return 1;
}

/* ---- perl-format ---- */

enum { PS_NONE, PS_H, PS_L, PS_LL, PS_V, PS_I, PS_I32, PS_I64 };

/* Classes of arguments; the numbers only have to be different. */
enum {
	PT_LONG = 1, PT_DBL, PT_ULONG, PT_UINT, PT_CHAR, PT_INT, PT_COUNT,
	PT_PTR, PT_STR, PT_VEC, PT_UHALF, PT_HALF, PT_COUNT_H, PT_UL, PT_L,
	PT_COUNT_L, PT_LDBL, PT_UQ, PT_Q, PT_COUNT_Q, PT_VDBL, PT_COUNT_V,
	PT_IDBL, PT_UI, PT_IINT, PT_COUNT_I
};

/*
 * The class of an argument shown by size SZ and conversion CONV, or 0 if
 * the two do not go together.
 */
static unsigned
perl_class(int sz, char conv)
{
	switch (conv) {
	case 'D':
		return PT_LONG;
	case 'O': case 'U':
		return PT_ULONG;
	case 'c':
		return PT_CHAR;
	case 'p':
		return PT_PTR;
	case 's':
		return PT_STR;
	case '_':
		return PT_VEC;
	case 'e': case 'E': case 'f': case 'F': case 'g': case 'G':
		switch (sz) {
		case PS_NONE: case PS_I32: return PT_DBL;
		case PS_LL: case PS_I64: return PT_LDBL;
		case PS_V: return PT_VDBL;
		case PS_I: return PT_IDBL;
		default: return 0;
		}
	case 'd': case 'i':
		switch (sz) {
		case PS_NONE: case PS_I32: return PT_INT;
		case PS_H: return PT_HALF;
		case PS_L: return PT_L;
		case PS_LL: case PS_I64: return PT_Q;
		case PS_V: return PT_LONG;
		default: return PT_IINT;
		}
	case 'n':
		switch (sz) {
		case PS_NONE: case PS_I32: return PT_COUNT;
		case PS_H: return PT_COUNT_H;
		case PS_L: return PT_COUNT_L;
		case PS_LL: case PS_I64: return PT_COUNT_Q;
		case PS_V: return PT_COUNT_V;
		default: return PT_COUNT_I;
		}
	case 'o': case 'u': case 'x': case 'X': case 'b':
		switch (sz) {
		case PS_NONE: case PS_I32: return PT_UINT;
		case PS_H: return PT_UHALF;
		case PS_L: return PT_UL;
		case PS_LL: case PS_I64: return PT_UQ;
		case PS_V: return PT_ULONG;
		default: return PT_UI;
		}
	default:
		return 0;
	}
}

void
fk_parse_perl(const char *s, int is_msgid, struct fspec *f)
{
	unsigned long seq = 0;
	int ovf = 0;

	(void)is_msgid;
	for (; *s != '\0'; s++) {
		unsigned long pos = 0, jpos = 0, wpos = 0, ppos = 0;
		int has_pos, vec = 0, vstar = 0, vnum = 0;
		int wstar = 0, wnum = 0, pstar = 0, pnum = 0, sz = PS_NONE;
		unsigned type;
		char conv;

		if (*s != '%')
			continue;
		s++;
		if (*s == '%')
			continue;
		has_pos = position(&s, &pos, &ovf);
		while (*s == ' ' || *s == '+' || *s == '-' || *s == '0' ||
		    *s == '#')
			s++;
		/* the vector flag: v, *v or *N$v */
		if (*s == 'v') {
			vec = 1;
			s++;
		} else if (*s == '*') {
			const char *t = s + 1;
			unsigned long n = 0;

			if (position(&t, &n, &ovf)) {
				if (*t == 'v') {
					vec = vstar = vnum = 1;
					jpos = n;
					s = t + 1;
				}
			} else if (*t == 'v') {
				vec = vstar = 1;
				s = t + 1;
			}
		}
		/* width */
		if (*s == '*') {
			s++;
			wstar = 1;
			if (position(&s, &wpos, &ovf))
				wnum = 1;
		} else {
			(void)number(&s, &ovf);
		}
		/* precision */
		if (*s == '.') {
			s++;
			if (*s == '*') {
				s++;
				pstar = 1;
				if (position(&s, &ppos, &ovf))
					pnum = 1;
			} else {
				(void)number(&s, &ovf);
			}
		}
		/* size */
		if (*s == 'h') { sz = PS_H; s++; }
		else if (*s == 'q' || *s == 'L') { sz = PS_LL; s++; }
		else if (*s == 'V') { sz = PS_V; s++; }
		else if (*s == 'l') {
			s++;
			if (*s == 'l') {
				s++;
				sz = PS_LL;
			} else {
				sz = PS_L;
			}
		} else if (*s == 'I') {
			s++;
			if (s[0] == '3' && s[1] == '2') {
				sz = PS_I32;
				s += 2;
			} else if (s[0] == '6' && s[1] == '4') {
				sz = PS_I64;
				s += 2;
			} else {
				sz = PS_I;
			}
		}
		conv = *s;
		if (conv == '\0') {
			fspec_fail(f, "the string ends in the middle of a "
			    "directive");
			return;
		}
		/* '%' after flags and the like prints a percent sign */
		if (conv == '%') {
			type = 0;
		} else {
			type = strchr("DEFGOUXbcdefginopsux_", conv) != NULL ?
			    perl_class(sz, conv) : 0;
			if (type == 0) {
				fspec_fail(f, "the conversion or its size is "
				    "not usable");
				return;
			}
		}
		if (vec)
			type = PT_VEC;
		if (ovf) {
			fspec_fail(f, "a number is too large");
			return;
		}
		/* arguments, in the order perl reads them: the string that
		 * joins a vector, a vector (which comes before the width
		 * and the precision), the width, the precision, the value */
		if (vstar && !fspec_add_pos(f, vnum ? jpos : ++seq, PT_VEC))
			return;
		if (vec && !fspec_add_pos(f, has_pos ? pos : ++seq, PT_VEC))
			return;
		if (wstar && !fspec_add_pos(f, wnum ? wpos : ++seq, PT_INT))
			return;
		if (pstar && !fspec_add_pos(f, pnum ? ppos : ++seq, PT_INT))
			return;
		if (!vec && type != 0 &&
		    !fspec_add_pos(f, has_pos ? pos : ++seq, type))
			return;
	}
}

/* ---- perl-brace-format ---- */

static int
name_start(int c)
{
	return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static int
name_char(int c)
{
	return name_start(c) || (c >= '0' && c <= '9');
}

/*
 * A placeholder is a name in braces, with nothing else inside.  Any other
 * use of braces is plain text, so no string is invalid.
 */
void
fk_parse_perl_brace(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	for (; *s != '\0'; s++) {
		const char *p;

		if (*s != '{' || !name_start((unsigned char)s[1]))
			continue;
		p = s + 1;
		while (name_char((unsigned char)*p))
			p++;
		if (*p != '}')
			continue;
		if (!fspec_add_name(f, s + 1, (size_t)(p - s - 1), 0))
			return;
		s = p;
	}
}
