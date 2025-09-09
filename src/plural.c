/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <ctype.h>
#include <stdlib.h>

#include "plural.h"

struct pctx {
	const char *s;
	unsigned long n;
	int err;
};

static unsigned long expr(struct pctx *c, int skip);

static void
ws(struct pctx *c)
{
	while (*c->s == ' ' || *c->s == '\t' || *c->s == '\n' ||
	    *c->s == '\r')
		c->s++;
}

static int
eat(struct pctx *c, const char *tok)
{
	const char *t = tok, *p;

	ws(c);
	p = c->s;
	while (*t != '\0' && *p == *t)
		t++, p++;
	if (*t != '\0')
		return 0;
	/* "<" must not match "<=", "=" never stands alone, etc. */
	if ((tok[0] == '<' || tok[0] == '>') && tok[1] == '\0' && *p == '=')
		return 0;
	if (tok[0] == '!' && tok[1] == '\0' && *p == '=')
		return 0;
	c->s = p;
	return 1;
}

static unsigned long
primary(struct pctx *c, int skip)
{
	unsigned long v;

	ws(c);
	if (*c->s == '(') {
		c->s++;
		v = expr(c, skip);
		if (!eat(c, ")"))
			c->err = 1;
		return v;
	}
	if (*c->s == 'n') {
		c->s++;
		return c->n;
	}
	if (isdigit((unsigned char)*c->s)) {
		v = 0;
		while (isdigit((unsigned char)*c->s))
			v = v * 10 + (unsigned long)(*c->s++ - '0');
		return v;
	}
	c->err = 1;
	return 0;
}

static unsigned long
unary(struct pctx *c, int skip)
{
	if (eat(c, "!"))
		return !unary(c, skip);
	return primary(c, skip);
}

static unsigned long
mul(struct pctx *c, int skip)
{
	unsigned long v = unary(c, skip), r;

	for (;;) {
		if (eat(c, "*")) {
			v *= unary(c, skip);
		} else if (eat(c, "/")) {
			r = unary(c, skip);
			if (r == 0) {
				if (!skip)
					c->err = 1;
				v = 0;
			} else {
				v /= r;
			}
		} else if (eat(c, "%")) {
			r = unary(c, skip);
			if (r == 0) {
				if (!skip)
					c->err = 1;
				v = 0;
			} else {
				v %= r;
			}
		} else {
			return v;
		}
	}
}

static unsigned long
add(struct pctx *c, int skip)
{
	unsigned long v = mul(c, skip);

	for (;;) {
		if (eat(c, "+"))
			v += mul(c, skip);
		else if (eat(c, "-"))
			v -= mul(c, skip);
		else
			return v;
	}
}

static unsigned long
rel(struct pctx *c, int skip)
{
	unsigned long v = add(c, skip);

	for (;;) {
		if (eat(c, "<="))
			v = v <= add(c, skip);
		else if (eat(c, ">="))
			v = v >= add(c, skip);
		else if (eat(c, "<"))
			v = v < add(c, skip);
		else if (eat(c, ">"))
			v = v > add(c, skip);
		else
			return v;
	}
}

static unsigned long
eq(struct pctx *c, int skip)
{
	unsigned long v = rel(c, skip);

	for (;;) {
		if (eat(c, "=="))
			v = v == rel(c, skip);
		else if (eat(c, "!="))
			v = v != rel(c, skip);
		else
			return v;
	}
}

static unsigned long
land(struct pctx *c, int skip)
{
	unsigned long v = eq(c, skip);

	while (eat(c, "&&")) {
		unsigned long r = eq(c, skip || !v);

		v = v && r;
	}
	return v;
}

static unsigned long
lor(struct pctx *c, int skip)
{
	unsigned long v = land(c, skip);

	while (eat(c, "||")) {
		unsigned long r = land(c, skip || v);

		v = v || r;
	}
	return v;
}

static unsigned long
expr(struct pctx *c, int skip)
{
	unsigned long v = lor(c, skip);

	if (eat(c, "?")) {
		unsigned long a = expr(c, skip || !v), b;

		if (!eat(c, ":")) {
			c->err = 1;
			return 0;
		}
		b = expr(c, skip || v);
		return v ? a : b;
	}
	return v;
}

int
plural_eval(const char *e, unsigned long n, unsigned long *res)
{
	struct pctx c;
	unsigned long v;

	c.s = e;
	c.n = n;
	c.err = 0;
	v = expr(&c, 0);
	ws(&c);
	if (c.err || *c.s != '\0')
		return -1;
	*res = v;
	return 0;
}

int
plural_valid(const char *e)
{
	struct pctx c;

	/* syntax is independent of n; division by zero is not a syntax error */
	c.s = e;
	c.n = 1;
	c.err = 0;
	(void)expr(&c, 1);
	ws(&c);
	return !c.err && *c.s == '\0';
}
