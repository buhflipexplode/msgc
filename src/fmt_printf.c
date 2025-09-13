/* SPDX-License-Identifier: 0BSD */
/*
 * The format types of languages whose formatting function is a variation
 * of printf: tcl, sh-printf, awk, php, librep and modula2.  One parser,
 * driven by a table of what each language allows (flags, widths, numbered
 * arguments, length modifiers) and a function that gives the class of the
 * argument for a conversion.  The tables were found by running the
 * reference tool on many strings.
 */
#include "posix.h"

#include <ctype.h>
#include <limits.h>
#include <string.h>

#include "fmtkind.h"

enum num_mode {
	NUM_NOMIX,      /* numbered and unnumbered directives must not mix */
	NUM_INDEP,      /* unnumbered ones count on, whatever the numbered do */
	NUM_LAST1       /* an unnumbered one is the number after the last */
};

struct pf_cfg {
	const char *flags;       /* flag characters */
	int pos;                 /* "N$" */
	int width;               /* digits after the flags */
	int star;                /* "*" for a width or precision */
	int prec;                /* ".N" */
	int mod_h, mod_l;        /* length modifiers "h" and "l" */
	int pct;                 /* "%" after flags and the like */
	int pad_quote;           /* "'C" sets the padding character */
	int star_follow;         /* "N$*" takes N for the star, N + 1 on */
	int star_pos;            /* "*N$" */
	int prec_digits;         /* a precision needs digits */
	const char *no_zero;     /* conversions that refuse the 0 flag */
	const char *no_hash;     /* conversions that refuse the # flag */
	enum num_mode num;
	unsigned (*cls)(int mod, char conv);
};

enum { M_NONE, M_H, M_L };
enum { PC_INT = 1, PC_UINT, PC_FLOAT, PC_CHAR, PC_STR, PC_S2 };
#define PC_STAR PC_INT       /* the value of a * is a plain integer */

/* The argument classes of the conversions of C that the languages share. */
static unsigned
std_class(char conv, int h_differs)
{
	switch (conv) {
	case 'd': case 'i':
		return PC_INT + (h_differs ? 10u : 0u);
	case 'o': case 'u': case 'x': case 'X':
		return PC_UINT + (h_differs ? 10u : 0u);
	case 'c':
		return PC_CHAR;
	case 's':
		return PC_STR;
	default:
		return 0;
	}
}

static unsigned
cls_tcl(int mod, char conv)
{
	switch (conv) {
	case 'e': case 'E': case 'f': case 'g': case 'G':
		return PC_FLOAT;
	default:
		return std_class(conv, mod == M_H);
	}
}

static unsigned
cls_sh(int mod, char conv)
{
	(void)mod;
	switch (conv) {
	case 'a': case 'A': case 'e': case 'E': case 'f': case 'F':
	case 'g': case 'G':
		return PC_FLOAT;
	default:
		return std_class(conv, 0);
	}
}

static unsigned
cls_awk(int mod, char conv)
{
	(void)mod;
	switch (conv) {
	case 'e': case 'E': case 'f': case 'g': case 'G':
		return PC_FLOAT;
	default:
		return std_class(conv, 0);
	}
}

static unsigned
cls_php(int mod, char conv)
{
	(void)mod;
	switch (conv) {
	case 'e': case 'E': case 'f': case 'F': case 'g': case 'G':
	case 'h': case 'H':
		return PC_FLOAT;
	case 'b': case 'd': case 'o': case 'u': case 'x': case 'X':
		return PC_INT;
	case 'c':
		return PC_CHAR;
	case 's':
		return PC_STR;
	default:
		return 0;
	}
}

static unsigned
cls_librep(int mod, char conv)
{
	(void)mod;
	switch (conv) {
	case 'S':
		return PC_S2;
	case 'd': case 'o': case 'x': case 'X':
		return PC_INT;
	case 'c':
		return PC_CHAR;
	case 's':
		return PC_STR;
	default:
		return 0;
	}
}

static unsigned
cls_modula2(int mod, char conv)
{
	(void)mod;
	switch (conv) {
	case 'c': return PC_CHAR;
	case 'd': return PC_INT;
	case 's': return PC_STR;
	case 'u': case 'x': return PC_UINT;
	default: return 0;
	}
}

static const struct pf_cfg cfg_tcl = {
	"-+ 0#", 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0, "", "", NUM_NOMIX, cls_tcl
};
static const struct pf_cfg cfg_sh = {
	"-+ 0#", 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, "cs", "cdisu", NUM_NOMIX, cls_sh
};
static const struct pf_cfg cfg_awk = {
	"-+ 0#", 1, 1, 1, 1, 0, 0, 1, 0, 0, 1, 0, "", "", NUM_NOMIX, cls_awk
};
static const struct pf_cfg cfg_php = {
	"- 0", 1, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, "", "", NUM_INDEP, cls_php
};
static const struct pf_cfg cfg_librep = {
	"-+ 0", 1, 1, 0, 1, 0, 0, 1, 0, 0, 0, 0, "", "", NUM_LAST1, cls_librep
};
static const struct pf_cfg cfg_modula2 = {
	"-0", 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, "", "", NUM_NOMIX, cls_modula2
};

/* A number at *S, or 0 when there is none; *OVF is set on overflow. */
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

/* "N$" with N from 1 to 9 first at *S; moves *S past it when found. */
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

struct pf_state {
	struct fspec *f;
	const struct pf_cfg *cfg;
	unsigned long seq;       /* unnumbered arguments so far */
	unsigned long next;      /* NUM_LAST1: the number an unnumbered one gets */
	int numbered, unnumbered;
};

/* Registers an argument; POS is its number or 0 for the next unnumbered. */
static int
add_arg(struct pf_state *st, unsigned long pos, unsigned type)
{
	unsigned long n;

	if (pos != 0) {
		st->numbered = 1;
		n = pos;
	} else {
		st->unnumbered = 1;
		n = st->cfg->num == NUM_LAST1 ? st->next : ++st->seq;
	}
	st->next = n + 1;
	return fspec_add_pos(st->f, n, type);
}

static void
pf_parse(const struct pf_cfg *cfg, const char *s, struct fspec *f)
{
	struct pf_state st;
	int ovf = 0;

	memset(&st, 0, sizeof st);
	st.f = f;
	st.cfg = cfg;
	st.next = 1;
	for (; *s != '\0'; s++) {
		unsigned long pos = 0, wpos = 0, ppos = 0;
		int wstar = 0, wnum = 0, pstar = 0, pnum = 0, mod = M_NONE;
		int zero = 0, hash = 0;
		unsigned type;
		char conv;

		if (*s != '%')
			continue;
		s++;
		if (*s == '%')
			continue;
		if (cfg->pos)
			(void)position(&s, &pos, &ovf);
		for (;; s++) {
			if (*s == '\0')
				break;
			if (cfg->pad_quote && *s == '\'' && s[1] != '\0') {
				s++;
				continue;
			}
			if (strchr(cfg->flags, *s) == NULL)
				break;
			if (*s == '0')
				zero = 1;
			else if (*s == '#')
				hash = 1;
		}
		if (cfg->star && *s == '*') {
			s++;
			wstar = 1;
			if (cfg->star_pos && position(&s, &wpos, &ovf))
				wnum = 1;
		} else if (cfg->width) {
			(void)number(&s, &ovf);
		}
		if (cfg->prec && *s == '.') {
			s++;
			if (cfg->star && *s == '*') {
				s++;
				pstar = 1;
				if (cfg->star_pos && position(&s, &ppos, &ovf))
					pnum = 1;
			} else {
				if (cfg->prec_digits && !isdigit((unsigned char)*s)) {
					fspec_fail(f, "a precision needs digits");
					return;
				}
				(void)number(&s, &ovf);
			}
		}
		if (*s == 'h' && cfg->mod_h) {
			mod = M_H;
			s++;
		} else if (*s == 'l' && cfg->mod_l) {
			mod = M_L;
			s++;
		}
		conv = *s;
		if (conv == '\0') {
			fspec_fail(f, "the string ends in the middle of a "
			    "directive");
			return;
		}
		if (conv == '%' && !cfg->pct) {
			fspec_fail(f, "the conversion is not known");
			return;
		}
		if (conv == '%' && !wstar && !pstar)
			continue;
		type = conv == '%' ? 0 : cfg->cls(mod, conv);
		if (type == 0 && conv != '%') {
			fspec_fail(f, "the conversion is not known");
			return;
		}
		if (conv != '%' && ((zero && strchr(cfg->no_zero, conv)) ||
		    (hash && strchr(cfg->no_hash, conv)))) {
			fspec_fail(f, "a flag does not fit the conversion");
			return;
		}
		if (ovf) {
			fspec_fail(f, "a number is too large");
			return;
		}
		if (cfg->star_follow && pos != 0) {
			/* the stars take the numbers from POS on */
			if (wstar && !wnum && !add_arg(&st, pos++, PC_STAR))
				return;
			if (pstar && !pnum && !add_arg(&st, pos++, PC_STAR))
				return;
		}
		if (wstar && !(cfg->star_follow && pos != 0 && !wnum) &&
		    !add_arg(&st, wnum ? wpos : 0, PC_STAR))
			return;
		if (pstar && !(cfg->star_follow && pos != 0 && !pnum) &&
		    !add_arg(&st, pnum ? ppos : 0, PC_STAR))
			return;
		if (type != 0 && !add_arg(&st, pos, type))
			return;
	}
	if (st.numbered && st.unnumbered && cfg->num == NUM_NOMIX)
		fspec_fail(f, "mixes numbered and unnumbered arguments");
}

void
fk_parse_tcl(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	pf_parse(&cfg_tcl, s, f);
}

void
fk_parse_sh_printf(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	pf_parse(&cfg_sh, s, f);
}

void
fk_parse_awk(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	pf_parse(&cfg_awk, s, f);
}

void
fk_parse_php(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	pf_parse(&cfg_php, s, f);
}

void
fk_parse_librep(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	pf_parse(&cfg_librep, s, f);
}

void
fk_parse_modula2(const char *s, int is_msgid, struct fspec *f)
{
	(void)is_msgid;
	pf_parse(&cfg_modula2, s, f);
}
