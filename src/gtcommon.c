/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <libintl.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>

#include "gtcommon.h"
#include "util.h"

char *
gt_unescape(const char *s)
{
	struct buf b;
	char *r;

	buf_init(&b);
	while (*s != '\0') {
		int c = (unsigned char)*s++;

		if (c != '\\') {
			buf_addc(&b, c);
			continue;
		}
		switch (*s) {
		case 'a': buf_addc(&b, '\a'); s++; break;
		case 'b': buf_addc(&b, '\b'); s++; break;
		case 'f': buf_addc(&b, '\f'); s++; break;
		case 'n': buf_addc(&b, '\n'); s++; break;
		case 'r': buf_addc(&b, '\r'); s++; break;
		case 't': buf_addc(&b, '\t'); s++; break;
		case 'v': buf_addc(&b, '\v'); s++; break;
		case '\\': buf_addc(&b, '\\'); s++; break;
		case '0': case '1': case '2': case '3':
		case '4': case '5': case '6': case '7': {
			unsigned v = 0;
			int k;

			for (k = 0; k < 3 && *s >= '0' && *s <= '7'; k++, s++)
				v = v * 8 + (unsigned)(*s - '0');
			if ((v & 0xff) == 0)
				goto done;
			buf_addc(&b, (int)(v & 0xff));
			break;
		}
		default:
			buf_addc(&b, '\\');
			break;
		}
	}
done:
	r = xstrdup(b.p);
	buf_free(&b);
	return r;
}

void
gt_init(const char *domain)
{
	const char *dir = getenv("TEXTDOMAINDIR");

	setlocale(LC_ALL, "");
	if (domain != NULL && dir != NULL && dir[0] != '\0')
		bindtextdomain(domain, dir);
}

char *
gt_ctxkey(const char *ctx, const char *msgid)
{
	struct buf b;
	char *r;

	buf_init(&b);
	buf_adds(&b, ctx);
	buf_addc(&b, 4);
	buf_adds(&b, msgid);
	r = b.p;
	return r;
}

void
gt_put(const char *s)
{
	if (fputs(s, stdout) == EOF)
		die("write error");
}

void
gt_finish(void)
{
	if (fflush(stdout) != 0 || ferror(stdout))
		die("write error");
}
