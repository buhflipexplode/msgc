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
