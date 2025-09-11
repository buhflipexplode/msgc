/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <ctype.h>
#include <errno.h>
#include <iconv.h>
#include <stdlib.h>
#include <string.h>

#include "charset.h"
#include "util.h"

static int
ieq(const char *a, const char *b)
{
	for (; *a != '\0' && *b != '\0'; a++, b++)
		if (toupper((unsigned char)*a) != toupper((unsigned char)*b))
			return 0;
	return *a == *b;
}

/* Locates the value of the first "charset=" in the header text. */
static int
find_charset(const char *h, const char **vs, const char **ve)
{
	const char *p = strstr(h, "charset="), *e;

	if (p == NULL)
		return 0;
	p += 8;
	e = p;
	while (*e != '\0' && *e != ';' && *e != ' ' && *e != '\t' &&
	    *e != '\n' && *e != '\r')
		e++;
	*vs = p;
	*ve = e;
	return 1;
}

char *
cs_header_charset(const char *header)
{
	const char *s, *e;

	if (!find_charset(header, &s, &e) || e == s)
		return NULL;
	return xstrndup(s, (size_t)(e - s));
}

char *
cs_header_set_charset(const char *header, const char *newcs)
{
	const char *s, *e;
	struct buf b;
	char *r;

	if (!find_charset(header, &s, &e))
		return xstrdup(header);
	buf_init(&b);
	buf_addn(&b, header, (size_t)(s - header));
	buf_adds(&b, newcs);
	buf_adds(&b, e);
	r = b.p;
	return r;
}

int
cs_is_utf8(const char *name)
{
	return ieq(name, "UTF-8") || ieq(name, "UTF8");
}

int
cs_has_non_ascii(const char *s)
{
	for (; *s != '\0'; s++)
		if ((unsigned char)*s >= 0x80)
			return 1;
	return 0;
}

enum cs_mb
cs_mb_kind(const char *name)
{
	if (name == NULL)
		return CS_MB_NONE;
	if (ieq(name, "BIG5") || ieq(name, "CP950"))
		return CS_MB_BIG5;
	if (ieq(name, "BIG5-HKSCS"))
		return CS_MB_BIG5HKSCS;
	if (ieq(name, "GBK"))
		return CS_MB_GBK;
	if (ieq(name, "GB18030"))
		return CS_MB_GB18030;
	if (ieq(name, "SHIFT_JIS") || ieq(name, "CP932"))
		return CS_MB_SJIS;
	if (ieq(name, "JOHAB"))
		return CS_MB_JOHAB;
	return CS_MB_NONE;
}

static int
in(unsigned c, unsigned lo, unsigned hi)
{
	return c >= lo && c <= hi;
}

int
cs_mb_len(enum cs_mb kind, const unsigned char *s)
{
	unsigned c = s[0], t = s[1];

	switch (kind) {
	case CS_MB_BIG5:
	case CS_MB_BIG5HKSCS:
		if (c == 0x80)
			return 1;
		if (kind == CS_MB_BIG5 ? !in(c, 0xa1, 0xf9) :
		    !in(c, 0x87, 0xfe))
			return 0;
		return in(t, 0x40, 0x7e) || in(t, 0xa1, 0xfe) ? 2 : 0;
	case CS_MB_GBK:
		if (c == 0x80)
			return 1;
		if (!in(c, 0x81, 0xfe))
			return 0;
		return in(t, 0x40, 0x7e) || in(t, 0x80, 0xfe) ? 2 : 0;
	case CS_MB_GB18030:
		if (!in(c, 0x81, 0xfe))
			return 0;
		if (in(t, 0x40, 0x7e) || in(t, 0x80, 0xfe))
			return 2;
		return in(t, 0x30, 0x39) && in(s[2], 0x81, 0xfe) &&
		    in(s[3], 0x30, 0x39) ? 4 : 0;
	case CS_MB_SJIS:
		if (in(c, 0xa1, 0xdf))
			return 1;
		if (!in(c, 0x81, 0x9f) && !in(c, 0xe0, 0xfc))
			return 0;
		return in(t, 0x40, 0x7e) || in(t, 0x80, 0xfc) ? 2 : 0;
	case CS_MB_JOHAB:
		if (in(c, 0x84, 0xd3))
			return in(t, 0x41, 0x7e) || in(t, 0x81, 0xfe) ? 2 : 0;
		if (in(c, 0xd9, 0xde) || in(c, 0xe0, 0xf9))
			return in(t, 0x31, 0x7e) || in(t, 0x91, 0xfe) ? 2 : 0;
		return 0;
	default:
		return 1;
	}
}

static void
put_utf8(struct buf *out, unsigned c)
{
	if (c < 0x80) {
		buf_addc(out, (int)c);
	} else {
		buf_addc(out, (int)(0xc0 | (c >> 6)));
		buf_addc(out, (int)(0x80 | (c & 0x3f)));
	}
}

int
cs_to_utf8(const char *from, const char *s, struct buf *out)
{
	const unsigned char *p = (const unsigned char *)s;
	iconv_t cd;
	size_t inleft, outleft, cap;
	char *inp, *outp, *obuf;

	if (cs_is_utf8(from)) {
		buf_adds(out, s);
		return 0;
	}
	if (ieq(from, "ASCII") || ieq(from, "US-ASCII") ||
	    ieq(from, "ANSI_X3.4-1968")) {
		for (; *p != '\0'; p++) {
			if (*p >= 0x80)
				return -1;
			buf_addc(out, *p);
		}
		return 0;
	}
	if (ieq(from, "ISO-8859-1") || ieq(from, "ISO_8859-1") ||
	    ieq(from, "ISO8859-1") || ieq(from, "LATIN1") ||
	    ieq(from, "L1")) {
		for (; *p != '\0'; p++)
			put_utf8(out, *p);
		return 0;
	}
	cd = iconv_open("UTF-8", from);
	if (cd == (iconv_t)-1)
		return -2;
	inleft = strlen(s);
	cap = inleft * 4 + 16;
	obuf = xmalloc(cap);
	inp = (char *)s;
	outp = obuf;
	outleft = cap;
	if (iconv(cd, &inp, &inleft, &outp, &outleft) == (size_t)-1 ||
	    iconv(cd, NULL, NULL, &outp, &outleft) == (size_t)-1) {
		free(obuf);
		iconv_close(cd);
		return -1;
	}
	buf_addn(out, obuf, (size_t)(outp - obuf));
	free(obuf);
	iconv_close(cd);
	return 0;
}
