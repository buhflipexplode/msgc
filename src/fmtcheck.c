/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "fmtcheck.h"
#include "sysdep.h"

/* Argument type codes: class in the high byte, length in the low byte. */
enum {
	C_INT = 1, C_UINT, C_DOUBLE, C_CHAR, C_STR, C_PTR, C_COUNT, C_WCHAR,
	C_WSTR, C_MACRO
};
enum { L_NONE, L_HH, L_H, L_L, L_LL, L_J, L_Z, L_T, L_BIGL };

#define TYPE(c, l) ((unsigned short)(((c) << 8) | (l)))

static void
fail(struct cfmt *o, const char *msg)
{
	o->valid = 0;
	snprintf(o->why, sizeof o->why, "%s", msg);
}

void
cfmt_parse(const char *s, struct cfmt *o)
{
	cfmt_parse_refs(s, o, NULL, NULL);
}

void
cfmt_parse_refs(const char *s, struct cfmt *o, cfmt_ref_cb cb, void *ctx)
{
	const char *base = s;
	int numbered = 0, unnumbered = 0, seq = 0, maxarg = 0, i;
	unsigned short types[CFMT_MAXARGS] = {0};
	int used[CFMT_MAXARGS];

	memset(o, 0, sizeof *o);
	memset(used, 0, sizeof used);
	o->valid = 1;

	for (; *s != '\0'; s++) {
		int argno = 0, len = L_NONE, cls = 0;
		unsigned short t;

		if (*s != '%')
			continue;
		s++;
		if (*s == '%')
			continue;
		/* optional "N$" */
		{
			const char *q = s;
			int v = 0;

			while (isdigit((unsigned char)*q) && v < 10000)
				v = v * 10 + (*q++ - '0');
			if (q != s && *q == '$') {
				if (v < 1 || v > CFMT_MAXARGS) {
					fail(o, "argument number out of range");
					return;
				}
				argno = v;
				s = q + 1;
			}
		}
		while (*s == '-' || *s == '+' || *s == ' ' || *s == '#' ||
		    *s == '0' || *s == '\'' || *s == 'I') {
			if (*s == 'I' && cb != NULL)
				cb(ctx, SD_FLAG_I, (size_t)(s - base),
				    (size_t)(s - base) + 1);
			s++;
		}
		/* width and precision: digits or '*' / '*N$' */
		for (i = 0; i < 2; i++) {
			if (i == 1) {
				if (*s != '.')
					break;
				s++;
			}
			if (*s == '*') {
				const char *q = s + 1;
				int v = 0, an = 0;

				while (isdigit((unsigned char)*q) && v < 10000)
					v = v * 10 + (*q++ - '0');
				if (q != s + 1 && *q == '$') {
					if (v < 1 || v > CFMT_MAXARGS) {
						fail(o, "argument number out "
						    "of range");
						return;
					}
					an = v;
					s = q + 1;
				} else {
					s++;
				}
				if (an != 0) {
					numbered = 1;
					if (an > maxarg)
						maxarg = an;
					if (used[an - 1] && types[an - 1] !=
					    TYPE(C_INT, L_NONE)) {
						fail(o, "conflicting argument "
						    "types");
						return;
					}
					used[an - 1] = 1;
					types[an - 1] = TYPE(C_INT, L_NONE);
				} else {
					unnumbered = 1;
					if (seq >= CFMT_MAXARGS) {
						fail(o, "too many arguments");
						return;
					}
					used[seq] = 1;
					types[seq++] = TYPE(C_INT, L_NONE);
				}
			} else {
				while (isdigit((unsigned char)*s))
					s++;
			}
		}
		if (*s == '<') {
			/* <PRIxNN>: stands for the length modifier and the
			 * conversion of an integer type */
			const char *e = strchr(s, '>');
			int id = e != NULL ? sd_macro_find(s + 1,
			    (size_t)(e - s - 1)) : -1;

			if (id < 0) {
				fail(o, "'<' is not a valid conversion "
				    "specifier");
				return;
			}
			if (cb != NULL)
				cb(ctx, id, (size_t)(s - base),
				    (size_t)(e - base) + 1);
			s = e;
			t = TYPE(C_MACRO, id);
			goto typed;
		}
		/* length modifiers */
		switch (*s) {
		case 'h':
			s++;
			if (*s == 'h') {
				s++;
				len = L_HH;
			} else {
				len = L_H;
			}
			break;
		case 'l':
			s++;
			if (*s == 'l') {
				s++;
				len = L_LL;
			} else {
				len = L_L;
			}
			break;
		case 'q': s++; len = L_LL; break;
		case 'L': s++; len = L_BIGL; break;
		case 'j': s++; len = L_J; break;
		case 'z': case 'Z': s++; len = L_Z; break;
		case 't': s++; len = L_T; break;
		default: break;
		}
		switch (*s) {
		case '\0':
			fail(o, "the string ends in the middle of a directive");
			return;
		case 'd': case 'i': cls = C_INT; break;
		case 'o': case 'u': case 'x': case 'X': cls = C_UINT; break;
		case 'e': case 'E': case 'f': case 'F': case 'g': case 'G':
		case 'a': case 'A':
			cls = C_DOUBLE;
			if (len == L_L)
				len = L_NONE;
			break;
		case 'c': cls = len == L_L ? C_WCHAR : C_CHAR; len = L_NONE;
			break;
		case 'C': cls = C_WCHAR; len = L_NONE; break;
		case 's': cls = len == L_L ? C_WSTR : C_STR; len = L_NONE;
			break;
		case 'S': cls = C_WSTR; len = L_NONE; break;
		case 'p': cls = C_PTR; len = L_NONE; break;
		case 'n': cls = C_COUNT; break;
		case 'm':
		case '%':
			continue;     /* no argument */
		default: {
			char m[96];

			snprintf(m, sizeof m, "'%c' is not a valid "
			    "conversion specifier", *s);
			fail(o, m);
			return;
		}
		}
		t = TYPE(cls, len);
typed:
		if (argno != 0) {
			numbered = 1;
			if (argno > maxarg)
				maxarg = argno;
			if (used[argno - 1] && types[argno - 1] != t) {
				fail(o, "conflicting argument types");
				return;
			}
			used[argno - 1] = 1;
			types[argno - 1] = t;
		} else {
			unnumbered = 1;
			if (seq >= CFMT_MAXARGS) {
				fail(o, "too many arguments");
				return;
			}
			used[seq] = 1;
			types[seq++] = t;
		}
	}
	if (numbered && unnumbered) {
		fail(o, "mixes numbered and unnumbered arguments");
		return;
	}
	o->n = numbered ? maxarg : seq;
	for (i = 0; i < o->n; i++) {
		if (!used[i]) {
			fail(o, "an argument number is skipped");
			return;
		}
		o->type[i] = types[i];
	}
}

int
cfmt_compare(const struct cfmt *id, const struct cfmt *str, int fewer_ok,
    char *buf, unsigned buflen)
{
	int i, m = id->n < str->n ? id->n : str->n;

	for (i = 0; i < m; i++) {
		if (id->type[i] != str->type[i]) {
			snprintf(buf, buflen, "format specifications differ "
			    "for argument %d", i + 1);
			return 1;
		}
	}
	if (id->n != str->n && !(fewer_ok && str->n < id->n)) {
		snprintf(buf, buflen, "the number of format specifications "
		    "differs");
		return 1;
	}
	return 0;
}
