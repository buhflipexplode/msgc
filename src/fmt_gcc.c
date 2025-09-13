/* SPDX-License-Identifier: 0BSD */
/*
 * The format types of the GNU compiler collection's diagnostics:
 * "gcc-internal-format" (the C family front ends and the middle end) and
 * "gfc-internal-format" (the Fortran front end).  Both look like printf
 * formats with a few extra directives; the rules below were found by
 * running the reference tool on many strings.
 */
#include "posix.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>

#include "fmtkind.h"

/* A decimal number at *S, or 0 if there is none; *OVF is set on overflow. */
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

/* "N$" at *S: the number N and *S moves past the "$"; 0 if absent. */
static int
position(const char **s, unsigned long *pos, int *ovf)
{
	const char *q = *s;
	unsigned long v;

	if (!isdigit((unsigned char)*q))
		return 0;
	v = number(&q, ovf);
	if (*q != '$')
		return 0;
	*pos = v;
	*s = q + 1;
	return 1;
}

/* ---- gcc-internal-format ---- */

enum { GL_NONE, GL_L, GL_LL, GL_Z, GL_T, GL_W };

/* Conversion characters that take an argument.  Their class is the
 * character itself, except for d i (signed) and o u x (unsigned), where the
 * length modifier counts too, and for C, which is another class with a
 * modifier. */
static const char gcc_convs[] = "@ACDEFHILOPQSTVXZcdefiopsuvx{r";

/* Marks: "%C" and "%m" on their own take no value; a translation must use
 * them exactly when the original does. */
#define GCC_USES_C 1u
#define GCC_USES_M 2u

#define GCC_INT 1000u
#define GCC_UINT 2000u
#define GCC_CHAR(c) (3000u + (unsigned char)(c))
#define GCC_MOD_C 4000u
#define GCC_ZCOUNT 5000u

void
fk_parse_gcc(const char *s, int is_msgid, struct fspec *f)
{
	int numbered = 0, unnumbered = 0, ovf = 0;
	unsigned long seq = 0;
	int quote = 0, url = 0, color = 0;

	(void)is_msgid;
	for (; *s != '\0'; s++) {
		unsigned long pos = 0, prec_pos = 0;
		int has_pos, q = 0, plus = 0, hash = 0, nl = 0, len = GL_NONE;
		int prec = 0, prec_star = 0, prec_numbered = 0;
		char conv;
		unsigned type;

		if (*s != '%')
			continue;
		s++;
		switch (*s) {
		case '\0':
			fspec_fail(f, "the string ends in the middle of a "
			    "directive");
			return;
		case '%': case '\'':
			continue;
		case 'C':
			f->flags |= GCC_USES_C;
			continue;
		case 'm':
			f->flags |= GCC_USES_M;
			continue;
		case '<':
			if (quote) {
				fspec_fail(f, "a quote group opens inside "
				    "another");
				return;
			}
			quote = 1;
			continue;
		case '>':
			if (!quote) {
				fspec_fail(f, "a quote group is closed "
				    "without being opened");
				return;
			}
			quote = 0;
			continue;
		case '}':
			if (!url) {
				fspec_fail(f, "a URL group is closed without "
				    "being opened");
				return;
			}
			url = 0;
			continue;
		case 'R':
			if (!color) {
				fspec_fail(f, "a color group is closed "
				    "without being opened");
				return;
			}
			color = 0;
			continue;
		default:
			break;
		}
		has_pos = position(&s, &pos, &ovf);
		if (has_pos && (pos == 0 || ovf)) {
			fspec_fail(f, "the argument number is not usable");
			return;
		}
		/* flags and length modifiers, in any order */
		for (;; s++) {
			if (*s == 'q' && !q)
				q = 1;
			else if (*s == '+' && !plus)
				plus = 1;
			else if (*s == '#' && !hash)
				hash = 1;
			else if (*s == 'l' && nl < 2 && (len == GL_NONE ||
			    len == GL_L || len == GL_LL))
				len = ++nl == 2 ? GL_LL : GL_L;
			else if ((*s == 'z' || *s == 't' || *s == 'w') &&
			    len == GL_NONE)
				len = *s == 'z' ? GL_Z : *s == 't' ? GL_T :
				    GL_W;
			else
				break;
		}
		if (*s == '.') {
			s++;
			if (*s == '*') {
				const char *t = s + 1;

				prec_star = 1;
				if (position(&t, &prec_pos, &ovf)) {
					prec_numbered = 1;
					s = t;
				} else {
					s++;
				}
			} else if (isdigit((unsigned char)*s)) {
				(void)number(&s, &ovf);
			} else {
				fspec_fail(f, "the precision is not usable");
				return;
			}
			prec = 1;
		}
		conv = *s;
		if (conv == '\0') {
			fspec_fail(f, "the string ends in the middle of a "
			    "directive");
			return;
		}
		if (prec && conv != 's') {
			fspec_fail(f, "a precision is only allowed before "
			    "'s'");
			return;
		}
		if (conv == '\0' || strchr(gcc_convs, conv) == NULL) {
			fspec_fail(f, "the conversion character is not "
			    "known");
			return;
		}
		if (conv == 'd' || conv == 'i')
			type = GCC_INT + (unsigned)len;
		else if (conv == 'o' || conv == 'u' || conv == 'x')
			type = GCC_UINT + (unsigned)len;
		else if (conv == 'C')      /* here it is not the plain %C */
			type = GCC_MOD_C;
		else
			type = GCC_CHAR(conv);
		if (conv == '{') {
			if (url) {
				fspec_fail(f, "a URL group opens inside "
				    "another");
				return;
			}
			url = 1;
		} else if (conv == 'r') {
			if (color) {
				fspec_fail(f, "a color group opens inside "
				    "another");
				return;
			}
			color = 1;
		}
		/* the arguments of the directive */
		if (has_pos) {
			numbered = 1;
			if (prec_star && !prec_numbered) {
				fspec_fail(f, "mixes numbered and unnumbered "
				    "arguments");
				return;
			}
			if (prec_numbered) {
				if (pos < 2 || prec_pos != pos - 1) {
					fspec_fail(f, "the precision argument "
					    "must precede its string");
					return;
				}
				if (!fspec_add_pos(f, prec_pos, GCC_INT))
					return;
			}
			if (!fspec_add_pos(f, pos, type))
				return;
			/* %Z takes a count after the value */
			if (conv == 'Z' && !fspec_add_pos(f, pos + 1, GCC_ZCOUNT))
				return;
		} else {
			if (prec_numbered) {
				fspec_fail(f, "mixes numbered and unnumbered "
				    "arguments");
				return;
			}
			unnumbered = 1;
			if (prec_star && !fspec_add_pos(f, ++seq, GCC_INT))
				return;
			if (!fspec_add_pos(f, ++seq, type))
				return;
			if (conv == 'Z' && !fspec_add_pos(f, ++seq, GCC_ZCOUNT))
				return;
		}
	}
	if (numbered && unnumbered)
		fspec_fail(f, "mixes numbered and unnumbered arguments");
	else if (quote)
		fspec_fail(f, "a quote group is not closed");
	else if (url)
		fspec_fail(f, "a URL group is not closed");
	else if (color)
		fspec_fail(f, "a color group is not closed");
	if (ovf)
		fspec_fail(f, "a number is too large");
}

/* The two must agree in their use of %C and %m. */
int
fk_gcc_flags_differ(const struct fspec *id, const struct fspec *str)
{
	return id->flags != str->flags;
}

/* ---- gfc-internal-format ---- */

/*
 * %C takes no value: it stands for the current location.  It does use an
 * argument number, so that the numbers stay consistent, but it is left out
 * of the comparison; whether it is used is a mark of its own.
 */
#define GFC_LOC 5
#define GFC_USES_LOC 1u

void
fk_parse_gfc(const char *s, int is_msgid, struct fspec *f)
{
	unsigned long next = 1;
	int ovf = 0;
	size_t i, k;

	(void)is_msgid;
	for (; *s != '\0'; s++) {
		unsigned long pos = 0, arg;
		int has_pos, l = 0;
		unsigned type;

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
		has_pos = position(&s, &pos, &ovf);
		if (has_pos && (pos == 0 || ovf)) {
			fspec_fail(f, "the argument number is not usable");
			return;
		}
		if (*s == 'l') {
			l = 1;
			s++;
		}
		switch (*s) {
		case 'd': case 'i': type = 1; break;
		case 'u': type = 2; break;
		case 'c': type = 3; break;
		case 's': type = 4; break;
		case 'C': type = GFC_LOC; break;
		case 'L': type = 6; break;
		case '\0':
			fspec_fail(f, "the string ends in the middle of a "
			    "directive");
			return;
		default:
			fspec_fail(f, "the conversion character is not "
			    "known");
			return;
		}
		if (l) {
			if (type > 2) {
				fspec_fail(f, "the length modifier does not "
				    "fit the conversion");
				return;
			}
			type += 10;
		}
		/* an unnumbered directive takes the number after the one
		 * before it */
		arg = has_pos ? pos : next;
		next = arg + 1;
		if (!fspec_add_pos(f, arg, type))
			return;
	}
	if (!f->valid)
		return;
	/* the numbers in use must be 1 to the highest, without gaps */
	for (i = 0; i < f->n; i++)
		if (f->arg[i].pos != (unsigned long)i + 1) {
			fspec_fail(f, "an argument number is skipped");
			return;
		}
	/* take the locations out; the others are numbered afresh */
	for (i = 0, k = 0; i < f->n; i++) {
		if (f->arg[i].type == GFC_LOC) {
			f->flags |= GFC_USES_LOC;
			continue;
		}
		f->arg[k] = f->arg[i];
		k++;
		f->arg[k - 1].pos = (unsigned long)k;
	}
	f->n = k;
}

/* The two must agree in whether they use %C; the rest is by number. */
int
fk_gfc_flags_differ(const struct fspec *id, const struct fspec *str)
{
	return ((id->flags ^ str->flags) & GFC_USES_LOC) != 0;
}
