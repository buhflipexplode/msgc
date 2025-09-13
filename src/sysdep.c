/* SPDX-License-Identifier: 0BSD */
/*
 * System-dependent strings: <PRIxNN> macros and the "I" flag in the C
 * format strings of a catalog.  See docs/design.rst.
 */
#include "posix.h"

#include <stdlib.h>
#include <string.h>

#include "fmtcheck.h"
#include "sysdep.h"
#include "util.h"

/* ---- the macro table ---- */

static const char convs[] = "diouxX";
#define NWIDTH SD_NWIDTH
static const char *const widths[NWIDTH] = {
	"8", "16", "32", "64", "LEAST8", "LEAST16", "LEAST32", "LEAST64",
	"FAST8", "FAST16", "FAST32", "FAST64", "MAX", "PTR"
};
/* the text for a conversion, as is and with "l" and "ll" in front */
static const char *const conv_text[6][3] = {
	{ "d", "ld", "lld" }, { "i", "li", "lli" }, { "o", "lo", "llo" },
	{ "u", "lu", "llu" }, { "x", "lx", "llx" }, { "X", "lX", "llX" }
};

int
sd_macro_find(const char *name, size_t n)
{
	int c, w;

	if (n < 5 || strncmp(name, "PRI", 3) != 0)
		return -1;
	for (c = 0; c < 6; c++) {
		if (name[3] != convs[c])
			continue;
		for (w = 0; w < NWIDTH; w++)
			if (strlen(widths[w]) == n - 4 &&
			    strncmp(name + 4, widths[w], n - 4) == 0)
				return c * NWIDTH + w;
	}
	return -1;
}

const char *
sd_macro_name(int id)
{
	static char names[SD_MACROS][16];
	char *p = names[id];

	if (p[0] == '\0')
		snprintf(p, sizeof names[0], "PRI%c%s", convs[id / NWIDTH],
		    widths[id % NWIDTH]);
	return p;
}

/*
 * Platform 0 has 32-bit long and pointers, platform 1 has 64-bit long and
 * pointers; "long long" has 64 bits on both.
 */
const char *
sd_macro_value(int id, int plat)
{
	int w = id % NWIDTH;
	const char *const *t = conv_text[id / NWIDTH];

	if (w == 3 || w == 7 || w == 11 || w == 12)      /* 64 bits */
		return plat == 0 ? t[2] : t[1];
	if (w == 13)                                      /* PTR */
		return plat == 0 ? t[0] : t[1];
	return t[0];
}

/* ---- scanning ---- */

struct scan_ctx {
	struct sd_ref *ref;
	size_t n, cap;
	int has_i;
};

static void
scan_cb(void *ctx, int id, size_t start, size_t end)
{
	struct scan_ctx *c = ctx;

	if (c->n == c->cap) {
		c->cap = c->cap ? c->cap * 2 : 8;
		c->ref = xrealloc(c->ref, c->cap * sizeof *c->ref);
	}
	c->ref[c->n].start = start;
	c->ref[c->n].end = end;
	c->ref[c->n].id = id;
	c->n++;
	if (id == SD_FLAG_I)
		c->has_i = 1;
}

void
sd_scan(const char *s, int is_msgid, struct sd_scan *out)
{
	struct scan_ctx c;
	struct cfmt f;

	memset(&c, 0, sizeof c);
	cfmt_parse_refs(s, &f, scan_cb, &c);
	if (!f.valid || (is_msgid && c.has_i)) {
		free(c.ref);
		c.ref = NULL;
		c.n = 0;
	}
	out->ref = c.ref;
	out->n = c.n;
}

void
sd_scan_free(struct sd_scan *sc)
{
	free(sc->ref);
	sc->ref = NULL;
	sc->n = 0;
}

/* ---- the table of system-dependent strings ---- */

struct sdb {                       /* one string under construction */
	struct buf text;
	struct mo_sdpart *part;
	size_t np, cap, run;
};

struct sd_state {
	int *segid;                /* macro id or SD_FLAG_I per segment */
	char **segname;
	size_t nseg, segcap;
	struct mo_sdstr *orig, *trans;
	size_t n, cap;
	struct sd_expansion *exp;
	size_t nexp, expcap;
};

struct sd_state *
sd_new(void)
{
	return xcalloc(1, sizeof(struct sd_state));
}

static void
free_sdstr(struct mo_sdstr *s)
{
	free((void *)s->text);
	free((void *)s->part);
}

void
sd_free(struct sd_state *st)
{
	size_t i;

	if (st == NULL)
		return;
	for (i = 0; i < st->n; i++) {
		free_sdstr(&st->orig[i]);
		free_sdstr(&st->trans[i]);
	}
	for (i = 0; i < st->nseg; i++)
		free(st->segname[i]);
	for (i = 0; i < st->nexp; i++) {
		free(st->exp[i].key);
		free(st->exp[i].val);
	}
	free(st->segid);
	free(st->segname);
	free(st->orig);
	free(st->trans);
	free(st->exp);
	free(st);
}

static unsigned long
seg_index(struct sd_state *st, int id)
{
	size_t i;

	for (i = 0; i < st->nseg; i++)
		if (st->segid[i] == id)
			return i;
	if (st->nseg == st->segcap) {
		st->segcap = st->segcap ? st->segcap * 2 : 8;
		st->segid = xrealloc(st->segid, st->segcap * sizeof(int));
		st->segname = xrealloc(st->segname,
		    st->segcap * sizeof(char *));
	}
	st->segid[st->nseg] = id;
	st->segname[st->nseg] = xstrdup(id == SD_FLAG_I ? "I" :
	    sd_macro_name(id));
	return st->nseg++;
}

static void
sdb_init(struct sdb *b)
{
	memset(b, 0, sizeof *b);
	buf_init(&b->text);
}

static void
sdb_text(struct sdb *b, const char *s, size_t n)
{
	buf_addn(&b->text, s, n);
	b->run += n;
}

static void
sdb_part(struct sdb *b, unsigned long ref)
{
	if (b->np == b->cap) {
		b->cap = b->cap ? b->cap * 2 : 8;
		b->part = xrealloc(b->part, b->cap * sizeof *b->part);
	}
	b->part[b->np].size = b->run;
	b->part[b->np].ref = ref;
	b->np++;
	b->run = 0;
}

/* Adds S, whose references are SC, to B. */
static void
sdb_string(struct sdb *b, struct sd_state *st, const char *s,
    const struct sd_scan *sc)
{
	size_t pos = 0, i;

	for (i = 0; i < sc->n; i++) {
		sdb_text(b, s + pos, sc->ref[i].start - pos);
		sdb_part(b, seg_index(st, sc->ref[i].id));
		pos = sc->ref[i].end;
	}
	sdb_text(b, s + pos, strlen(s + pos));
}

static void
sdb_finish(struct sdb *b, struct mo_sdstr *out)
{
	b->run += 1;                 /* the terminating NUL */
	sdb_part(b, MO_SD_END);
	out->text = b->text.p;
	out->textlen = b->text.len;
	out->part = b->part;
	out->npart = b->np;
}

/* S with its references replaced by their values on platform PLAT. */
static void
expand(struct buf *b, const char *s, const struct sd_scan *sc, int plat)
{
	size_t pos = 0, i;

	for (i = 0; i < sc->n; i++) {
		buf_addn(b, s + pos, sc->ref[i].start - pos);
		buf_adds(b, sd_macro_value(sc->ref[i].id, plat));
		pos = sc->ref[i].end;
	}
	buf_adds(b, s + pos);
}

int
sd_message(struct sd_state *st, struct po_msg *m, int redundant)
{
	struct sd_scan idsc, *strsc;
	struct sdb ob, tb;
	size_t total, nforms, i;
	int j, plat, has_i = 0;

	nforms = (size_t)m->nstr;
	strsc = xcalloc(nforms ? nforms : 1, sizeof *strsc);
	sd_scan(m->msgid, 1, &idsc);
	total = idsc.n;
	for (i = 0; i < nforms; i++) {
		sd_scan(m->str[i], 0, &strsc[i]);
		total += strsc[i].n;
		for (j = 0; (size_t)j < strsc[i].n; j++)
			if (strsc[i].ref[j].id == SD_FLAG_I)
				has_i = 1;
	}
	if (total == 0) {
		sd_scan_free(&idsc);
		free(strsc);
		return 0;
	}

	if (st->n == st->cap) {
		st->cap = st->cap ? st->cap * 2 : 16;
		st->orig = xrealloc(st->orig, st->cap * sizeof *st->orig);
		st->trans = xrealloc(st->trans, st->cap * sizeof *st->trans);
	}
	sdb_init(&ob);
	if (m->ctxt != NULL) {
		sdb_text(&ob, m->ctxt, strlen(m->ctxt));
		sdb_text(&ob, "\004", 1);
	}
	sdb_string(&ob, st, m->msgid, &idsc);
	if (m->msgid_plural != NULL) {
		sdb_text(&ob, "", 1);
		sdb_text(&ob, m->msgid_plural, strlen(m->msgid_plural));
	}
	sdb_finish(&ob, &st->orig[st->n]);
	sdb_init(&tb);
	for (i = 0; i < nforms; i++) {
		if (i > 0)
			sdb_text(&tb, "", 1);
		sdb_string(&tb, st, m->str[i], &strsc[i]);
	}
	sdb_finish(&tb, &st->trans[st->n]);
	st->n++;
	m->sysdep = 1;

	if (redundant && !has_i) {
		for (plat = 0; plat < SD_PLATFORMS; plat++) {
			struct buf k, v;
			struct sd_expansion *e;

			buf_init(&k);
			buf_init(&v);
			if (m->ctxt != NULL) {
				buf_adds(&k, m->ctxt);
				buf_addc(&k, 4);
			}
			expand(&k, m->msgid, &idsc, plat);
			if (m->msgid_plural != NULL) {
				buf_addc(&k, 0);
				buf_adds(&k, m->msgid_plural);
			}
			for (i = 0; i < nforms; i++) {
				if (i > 0)
					buf_addc(&v, 0);
				expand(&v, m->str[i], &strsc[i], plat);
			}
			if (st->nexp == st->expcap) {
				st->expcap = st->expcap ? st->expcap * 2 : 16;
				st->exp = xrealloc(st->exp,
				    st->expcap * sizeof *st->exp);
			}
			e = &st->exp[st->nexp++];
			e->key = k.p;
			e->keylen = k.len;
			e->val = v.p;
			e->vallen = v.len;
		}
	}
	sd_scan_free(&idsc);
	for (i = 0; i < nforms; i++)
		sd_scan_free(&strsc[i]);
	free(strsc);
	return 1;
}

const struct sd_expansion *
sd_expansions(const struct sd_state *st, size_t *n)
{
	*n = st->nexp;
	return st->exp;
}

void
sd_table(const struct sd_state *st, struct mo_sysdep *out)
{
	size_t i;

	out->seg = (const char *const *)st->segname;
	out->nseg = st->nseg;
	out->orig = st->orig;
	out->trans = st->trans;
	out->n = st->n;
	out->revision = 1;
	for (i = 0; i < st->nseg; i++)
		if (st->segid[i] == SD_FLAG_I)
			out->revision = 0x10001UL;   /* major 1, minor 1 */
}
