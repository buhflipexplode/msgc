/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "charset.h"
#include "po.h"
#include "util.h"

enum state { ST_START, ST_CTXT, ST_ID, ST_PLURAL, ST_STR };

struct parser {
	const char *fname;
	struct po_list *out;
	int errors;
	enum state st;
	/* entry under construction */
	struct buf ctxt, id, plural;
	struct buf *str;      /* array of nstr buffers */
	int nstr, strcap;
	int have_ctxt, have_plural;
	int line_id, line_str;
	int fuzzy;
	signed char fmt[FK_COUNT];
	int poison;           /* entry had a syntax error: drop it */
	int empty_field;      /* keyword seen, its string not yet */
	int skipping;         /* stray text outside an entry: muted */
	struct buf *cur;      /* where continuation strings go */
	enum cs_mb *mb;       /* charset class of the file, shared */
	int main_parser;      /* sets *mb when the header entry is complete */
};

static void
err(struct parser *p, int line, int col, const char *msg)
{
	report_error(p->fname, line, col, "%s", msg);
	p->errors++;
}

/* A token in the wrong place; later problems in the entry are muted. */
static void
syntax(struct parser *p, int line, int col)
{
	if (p->st != ST_START) {
		if (p->poison)
			return;
		p->poison = 1;
	} else {
		if (p->skipping)
			return;
		p->skipping = 1;
	}
	err(p, line, col, "syntax error");
}

/* A word where a keyword or string was expected: two diagnostics. */
static void
unknown_keyword(struct parser *p, int line, const char *w)
{
	size_t n = 0;

	if (p->st != ST_START && p->poison)
		return;
	while (w[n] != '\0' && w[n] != '\n' && w[n] != ' ' && w[n] != '\t' &&
	    w[n] != '\r' && w[n] != '"')
		n++;
	if (n == 0)
		n = 1;
	report_error(p->fname, line, 0, "keyword \"%.*s\" unknown", (int)n, w);
	p->errors++;
	syntax(p, line, 1);
}

static void
reset_entry(struct parser *p)
{
	int i;

	p->ctxt.len = p->id.len = p->plural.len = 0;
	p->ctxt.p[0] = p->id.p[0] = p->plural.p[0] = '\0';
	for (i = 0; i < p->nstr; i++)
		buf_free(&p->str[i]);
	p->nstr = 0;
	p->have_ctxt = p->have_plural = 0;
	p->line_id = p->line_str = 0;
	p->fuzzy = 0;
	memset(p->fmt, 0, sizeof p->fmt);
	p->cur = NULL;
	p->poison = 0;
	p->empty_field = 0;
	p->st = ST_START;
}

static void
flush(struct parser *p)
{
	struct po_list *l = p->out;
	struct po_msg *m;
	int i;

	if (p->st == ST_START)
		return;
	if (p->poison) {
		reset_entry(p);
		return;
	}
	if (p->st != ST_STR) {
		err(p, p->line_id, 0, "missing 'msgstr' section");
		reset_entry(p);
		return;
	}
	if (l->n == l->cap) {
		l->cap = l->cap ? l->cap * 2 : 64;
		l->v = xrealloc(l->v, l->cap * sizeof *l->v);
	}
	m = &l->v[l->n++];
	memset(m, 0, sizeof *m);
	m->ctxt = p->have_ctxt ? xstrdup(p->ctxt.p) : NULL;
	m->msgid = xstrdup(p->id.p);
	m->msgid_plural = p->have_plural ? xstrdup(p->plural.p) : NULL;
	m->nstr = p->nstr;
	m->str = xmalloc((size_t)p->nstr * sizeof *m->str);
	for (i = 0; i < p->nstr; i++)
		m->str[i] = xstrdup(p->str[i].p);
	m->fuzzy = p->fuzzy;
	memcpy(m->fmt, p->fmt, sizeof m->fmt);
	m->c_format = p->fmt[FK_C];
	m->line = p->line_str;
	m->id_line = p->line_id;
	m->file = p->fname;
	if (p->main_parser && m->ctxt == NULL && m->msgid[0] == '\0') {
		char *cs = cs_header_charset(m->str[0]);

		*p->mb = cs_mb_kind(cs);
		free(cs);
	}
	reset_entry(p);
}

/*
 * Parses one quoted string starting at *S (which points at the opening
 * quote) and appends its bytes to OUT.  LSTART is the start of the line,
 * used for column numbers.  Returns the position after the closing quote,
 * or NULL after reporting an error.
 */
static const char *
parse_string(struct parser *p, const char *s, const char *lstart, int line,
    struct buf *out, int *failed)
{
	const unsigned char *q = (const unsigned char *)s + 1;
	size_t start = out->len;

	*failed = 0;
	for (;;) {
		int c = *q;

		if (c == '\0' || c == '\n') {
			err(p, line + 1, 0, "end-of-line within string");
			goto fail;
		}
		q++;
		if (c == '"')
			break;
		if (c >= 0x80 && *p->mb != CS_MB_NONE) {
			/* the second byte of a character may look like a
			 * quote or a backslash */
			int n = cs_mb_len(*p->mb, q - 1);

			if (n == 0) {
				err(p, line, (int)((const char *)q - lstart),
				    "invalid multibyte sequence");
				goto fail;
			}
			buf_addn(out, (const char *)q - 1, (size_t)n);
			q += n - 1;
			continue;
		}
		if (c != '\\') {
			buf_addc(out, c);
			continue;
		}
		c = *q;
		switch (c) {
		case 'a': buf_addc(out, '\a'); q++; break;
		case 'b': buf_addc(out, '\b'); q++; break;
		case 'f': buf_addc(out, '\f'); q++; break;
		case 'n': buf_addc(out, '\n'); q++; break;
		case 'r': buf_addc(out, '\r'); q++; break;
		case 't': buf_addc(out, '\t'); q++; break;
		case 'v': buf_addc(out, '\v'); q++; break;
		case '"': buf_addc(out, '"'); q++; break;
		case '\\': buf_addc(out, '\\'); q++; break;
		case '0': case '1': case '2': case '3':
		case '4': case '5': case '6': case '7': {
			unsigned v = 0;
			int k;

			for (k = 0; k < 3 && *q >= '0' && *q <= '7'; k++, q++)
				v = v * 8 + (unsigned)(*q - '0');
			buf_addc(out, (int)(v & 0xff));
			break;
		}
		case 'x': {
			unsigned v = 0;
			int k = 0;

			q++;
			while (isxdigit(*q)) {
				int d = *q <= '9' ? *q - '0' :
				    (*q | 0x20) - 'a' + 10;

				v = (v * 16 + (unsigned)d) & 0xffffu;
				q++;
				k++;
			}
			if (k == 0) {
				err(p, line,
				    (int)((const char *)q - lstart) + 1,
				    "invalid control sequence");
				goto fail;
			}
			buf_addc(out, (int)(v & 0xff));
			break;
		}
		default:
			err(p, line, (int)((const char *)q - lstart) + 1,
			    "invalid control sequence");
			goto fail;
		}
	}
	if (memchr(out->p + start, 4, out->len - start) != NULL) {
		err(p, line, 0, "context separator <EOT> within string");
		goto fail;
	}
	return (const char *)q;
fail:
	*failed = 1;
	return (const char *)q + strlen((const char *)q);
}

static int
is_kw(const char *s, const char *kw)
{
	size_t n = strlen(kw);

	return strncmp(s, kw, n) == 0 && !(isalnum((unsigned char)s[n]) ||
	    s[n] == '_');
}

static void
parse_flags(struct parser *p, const char *s)
{
	/* s points after "#," */
	while (*s != '\0' && *s != '\n') {
		const char *e;
		size_t n;

		while (*s == ' ' || *s == '\t' || *s == ',')
			s++;
		e = s;
		while (*e != '\0' && *e != '\n' && *e != ',' && *e != ' ' &&
		    *e != '\t')
			e++;
		n = (size_t)(e - s);
		if (n == 5 && strncmp(s, "fuzzy", 5) == 0)
			p->fuzzy = 1;
		else {
			int neg = n > 3 && strncmp(s, "no-", 3) == 0;
			int k = fk_find(s + (neg ? 3 : 0), n - (neg ? 3 : 0));

			if (k >= 0)
				p->fmt[k] = neg ? -1 : 1;
		}
		s = e;
	}
}

/* One or more adjacent string literals on a line, then a comment or EOL. */
static void
strings_on_line(struct parser *p, const char *s, const char *ls, int line,
    struct buf *dst)
{
	for (;;) {
		int failed;

		s = parse_string(p, s, ls, line, dst, &failed);
		if (failed)
			return;
		while (*s == ' ' || *s == '\t' || *s == '\r')
			s++;
		if (*s == '"')
			continue;
		if (*s != '\0' && *s != '\n' && *s != '#')
			unknown_keyword(p, line, s);
		return;
	}
}

static void
new_str_slot(struct parser *p)
{
	if (p->nstr == p->strcap) {
		p->strcap = p->strcap ? p->strcap * 2 : 4;
		p->str = xrealloc(p->str, (size_t)p->strcap * sizeof *p->str);
	}
	buf_init(&p->str[p->nstr]);
	p->nstr++;
}

/* Handles one line that is not blank and not a comment. */
static void
parse_line(struct parser *p, const char *ls, const char *q, int line)
{
	size_t ll = strlen(ls);

	if (ll > 0 && ls[ll - 1] == '\n')
		ll--;
	if (p->empty_field && *q != '"') {
		/* the previous keyword has no string at all */
		p->empty_field = 0;
		syntax(p, line, 1);
	}
	if (is_kw(q, "msgctxt") || is_kw(q, "msgid") ||
	    is_kw(q, "msgid_plural") || is_kw(q, "msgstr")) {
		int is_ctxt = is_kw(q, "msgctxt");
		int is_plural = is_kw(q, "msgid_plural");
		int is_id = !is_ctxt && !is_plural && is_kw(q, "msgid");
		const char *r;
		int idx = -1, bad = 0;

		if (is_ctxt || is_id)
			p->skipping = 0;
		struct buf *dst = NULL;

		if (is_ctxt)
			r = q + 7;
		else if (is_plural)
			r = q + 12;
		else if (is_id)
			r = q + 5;
		else
			r = q + 6;
		if (!is_ctxt && !is_id && !is_plural && *r == '[') {
			char *e2;
			long v = strtol(r + 1, &e2, 10);

			if (*e2 != ']' || v < 0 || e2 == r + 1) {
				syntax(p, line, (int)ll + 1);
				bad = 1;
			} else {
				idx = (int)v;
				r = e2 + 1;
			}
		}
		while (!bad && (*r == ' ' || *r == '\t'))
			r++;
		if (!bad && *r != '"' && *r != '\n') {
			/* the entry still starts here, so that the
			 * rest of it raises no further errors */
			if (is_ctxt || is_id) {
				if (p->st != ST_START && !(is_id &&
				    p->st == ST_CTXT))
					flush(p);
				p->st = is_ctxt ? ST_CTXT : ST_ID;
				p->line_id = line;
			}
			unknown_keyword(p, line, r);
			bad = 1;
		}
		if (!bad) {
			if (is_ctxt && p->st == ST_CTXT) {
				bad = 1;
				syntax(p, line, (int)ll + 1);
			} else if (is_ctxt) {
				if (p->st != ST_START)
					flush(p);
				p->st = ST_CTXT;
				p->have_ctxt = 1;
				p->line_id = line;
				dst = &p->ctxt;
			} else if (is_id) {
				if (p->st != ST_START && p->st != ST_CTXT)
					flush(p);
				p->st = ST_ID;
				p->line_id = line;
				dst = &p->id;
			} else if (is_plural) {
				if (p->st != ST_ID)
					bad = 1;
				else {
					p->st = ST_PLURAL;
					p->have_plural = 1;
					dst = &p->plural;
				}
			} else if (idx < 0) {
				if (p->st != ST_ID)
					bad = 1;
				else {
					p->st = ST_STR;
					p->line_str = line;
					new_str_slot(p);
					dst = &p->str[0];
				}
			} else {
				if (!p->have_plural ||
				    (p->st != ST_PLURAL && p->st != ST_STR))
					bad = 1;
				else if (idx != (p->st == ST_PLURAL ?
				    0 : p->nstr))
					bad = 1;
				if (!bad) {
					if (p->st == ST_PLURAL)
						p->line_str = line;
					p->st = ST_STR;
					new_str_slot(p);
					dst = &p->str[p->nstr - 1];
				}
			}
			if (bad && dst == NULL)
				syntax(p, line, (int)ll + 1);
		}
		if (!bad && dst != NULL) {
			p->cur = dst;
			if (*r == '"')
				strings_on_line(p, r, ls, line, dst);
			else
				p->empty_field = 1;
		} else if (bad) {
			p->cur = NULL;
		}
	} else if (*q == '"') {
		p->empty_field = 0;
		if (p->st == ST_START || p->cur == NULL)
			syntax(p, line, (int)ll + 1);
		else
			strings_on_line(p, q, ls, line, p->cur);
	} else {
		unknown_keyword(p, line, q);
	}
}

static void
init_parser(struct parser *p, const char *fname, struct po_list *out,
    enum cs_mb *mb, int main_parser)
{
	memset(p, 0, sizeof *p);
	p->mb = mb;
	p->main_parser = main_parser;
	p->fname = fname;
	p->out = out;
	buf_init(&p->ctxt);
	buf_init(&p->id);
	buf_init(&p->plural);
	p->st = ST_START;
}

static void
finish_parser(struct parser *p)
{
	flush(p);
	reset_entry(p);
	buf_free(&p->ctxt);
	buf_free(&p->id);
	buf_free(&p->plural);
	free(p->str);
}

/*
 * Obsolete entries ("#~") are checked like other entries and then dropped.
 */
int
po_parse(const char *fname, const char *text, size_t len, struct po_list *out)
{
	struct parser p, ob;
	struct po_list dropped = { NULL, 0, 0 };
	const char *s = text, *end = text + len;
	int line = 0, errors;
	enum cs_mb mb = CS_MB_NONE;

	init_parser(&p, fname, out, &mb, 1);
	init_parser(&ob, fname, &dropped, &mb, 0);

	while (s < end) {
		const char *ls, *q;
		const char *nl = memchr(s, '\n', (size_t)(end - s));
		char *lbuf;
		size_t ll = nl != NULL ? (size_t)(nl - s) : (size_t)(end - s);

		/* copy the line so that it is NUL-terminated */
		lbuf = xmalloc(ll + 2);
		memcpy(lbuf, s, ll);
		lbuf[ll] = '\n';
		lbuf[ll + 1] = '\0';
		s = nl != NULL ? nl + 1 : end;
		line++;
		ls = lbuf;
		q = ls;
		while (*q == ' ' || *q == '\t' || *q == '\r')
			q++;

		if (*q == '\n') {
			/* blank line */
		} else if (*q == '#') {
			if (q[1] == '~') {
				if (p.st == ST_STR && !p.empty_field)
					flush(&p);
				if (q[2] != '|') {
					const char *r = q + 2;

					while (*r == ' ' || *r == '\t')
						r++;
					if (*r != '\n')
						parse_line(&ob, ls, r, line);
				}
			} else {
				flush(&ob);
				if (p.st == ST_STR && !p.empty_field)
					flush(&p);
				if (q[1] == ',')
					parse_flags(&p, q + 2);
			}
		} else {
			flush(&ob);
			parse_line(&p, ls, q, line);
		}
		free(lbuf);
	}
	finish_parser(&ob);
	finish_parser(&p);
	po_list_free(&dropped);
	errors = p.errors + ob.errors;
	return errors;
}

void
po_list_free(struct po_list *l)
{
	size_t i;
	int j;

	for (i = 0; i < l->n; i++) {
		struct po_msg *m = &l->v[i];

		free(m->ctxt);
		free(m->msgid);
		free(m->msgid_plural);
		for (j = 0; j < m->nstr; j++)
			free(m->str[j]);
		free(m->str);
	}
	free(l->v);
	l->v = NULL;
	l->n = l->cap = 0;
}

struct po_msg *
po_find_header(struct po_list *l)
{
	size_t i;

	for (i = 0; i < l->n; i++)
		if (l->v[i].ctxt == NULL && l->v[i].msgid[0] == '\0')
			return &l->v[i];
	return NULL;
}

static void
put_quoted(struct buf *b, const char *kw, const char *s)
{
	const char *p;
	int multi = strchr(s, '\n') != NULL && strchr(s, '\n')[1] != '\0';

	buf_adds(b, kw);
	buf_adds(b, multi ? " \"\"\n\"" : " \"");
	for (p = s; *p != '\0'; p++) {
		unsigned char c = (unsigned char)*p;

		switch (c) {
		case '\n':
			buf_adds(b, "\\n");
			if (p[1] != '\0')
				buf_adds(b, "\"\n\"");
			break;
		case '\t': buf_adds(b, "\\t"); break;
		case '\r': buf_adds(b, "\\r"); break;
		case '\a': buf_adds(b, "\\a"); break;
		case '\b': buf_adds(b, "\\b"); break;
		case '\f': buf_adds(b, "\\f"); break;
		case '\v': buf_adds(b, "\\v"); break;
		case '"': buf_adds(b, "\\\""); break;
		case '\\': buf_adds(b, "\\\\"); break;
		default:
			if (c < 0x20 || c == 0x7f)
				buf_printf(b, "\\%03o", c);
			else
				buf_addc(b, c);
		}
	}
	buf_adds(b, "\"\n");
}

void
po_format_msg(struct buf *b, const struct po_msg *m)
{
	int i, k, any = m->fuzzy;
	char kw[32];

	for (k = 0; k < FK_COUNT; k++)
		if (m->fmt[k] != 0)
			any = 1;
	if (any) {
		int first = 1;

		buf_adds(b, "#,");
		if (m->fuzzy) {
			buf_adds(b, " fuzzy");
			first = 0;
		}
		for (k = 0; k < FK_COUNT; k++) {
			if (m->fmt[k] == 0)
				continue;
			buf_adds(b, first ? " " : ", ");
			if (m->fmt[k] < 0)
				buf_adds(b, "no-");
			buf_adds(b, fk_flag(k));
			first = 0;
		}
		buf_addc(b, '\n');
	}
	if (m->ctxt != NULL)
		put_quoted(b, "msgctxt", m->ctxt);
	put_quoted(b, "msgid", m->msgid);
	if (m->msgid_plural != NULL)
		put_quoted(b, "msgid_plural", m->msgid_plural);
	if (m->msgid_plural == NULL) {
		put_quoted(b, "msgstr", m->str[0]);
	} else {
		for (i = 0; i < m->nstr; i++) {
			snprintf(kw, sizeof kw, "msgstr[%d]", i);
			put_quoted(b, kw, m->str[i]);
		}
	}
	buf_addc(b, '\n');
}
