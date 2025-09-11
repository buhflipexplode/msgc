/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "mo.h"
#include "util.h"

#define MO_MAGIC 0x950412deUL

unsigned long
mo_hash(const char *s)
{
	uint32_t h = 0, g;

	for (; *s != '\0'; s++) {
		h = (h << 4) + (unsigned char)*s;
		g = h & 0xf0000000UL;
		if (g != 0) {
			h ^= g >> 24;
			h ^= g;
		}
	}
	return h;
}

static int
is_prime(unsigned v)
{
	unsigned d;

	if (v < 2)
		return 0;
	for (d = 2; (unsigned long)d * d <= v; d++)
		if (v % d == 0)
			return 0;
	return 1;
}

unsigned
mo_hash_size(size_t n)
{
	unsigned v = (unsigned)(n * 4 / 3);

	if (v < 3)
		v = 3;
	while (!is_prime(v))
		v++;
	return v;
}

static int
native_big(void)
{
	const uint32_t one = 1;

	return *(const unsigned char *)&one == 0;
}

static void
put32(unsigned char *p, uint32_t v, int big)
{
	if (big) {
		p[0] = (unsigned char)(v >> 24);
		p[1] = (unsigned char)(v >> 16);
		p[2] = (unsigned char)(v >> 8);
		p[3] = (unsigned char)v;
	} else {
		p[3] = (unsigned char)(v >> 24);
		p[2] = (unsigned char)(v >> 16);
		p[1] = (unsigned char)(v >> 8);
		p[0] = (unsigned char)v;
	}
}

static size_t
align_up(size_t v, unsigned a)
{
	return a > 1 ? (v + a - 1) / a * a : v;
}

static uint32_t
get32(const unsigned char *p, int big)
{
	if (big)
		return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
		    ((uint32_t)p[2] << 8) | p[3];
	return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
	    ((uint32_t)p[1] << 8) | p[0];
}

static size_t
sd_size(const struct mo_sdstr *s)
{
	return 4 + 8 * s->npart;
}

int
mo_write(FILE *f, const struct mo_item *it, size_t n, const struct mo_opts *o,
    const struct mo_sysdep *sd)
{
	int big = o->big_endian < 0 ? native_big() : o->big_endian;
	unsigned a = o->align < 1 ? 1 : o->align;
	size_t nsd = sd != NULL ? sd->n : 0, nseg = nsd > 0 ? sd->nseg : 0;
	unsigned hs = o->no_hash && nsd == 0 ? 0 : mo_hash_size(n + nsd);
	size_t hdr = nsd > 0 ? 48 : 28;
	size_t otab = hdr, ttab = hdr + 8 * n, htab = ttab + 8 * n;
	size_t segtab = htab + 4 * (size_t)hs, sdo = segtab + 8 * nseg;
	size_t sdt = sdo + 4 * nsd, sds = sdt + 4 * nsd;
	size_t pos, i, total;
	unsigned char *img, *p;
	uint32_t *hash = NULL;
	int rc;

	pos = sds;
	for (i = 0; i < nsd; i++)
		pos += sd_size(&sd->orig[i]) + sd_size(&sd->trans[i]);

	/* lay out the strings: all originals, then all translations, then
	 * the system-dependent segments and texts; each string starts on
	 * an ALIGN boundary, nothing follows the last one */
	total = pos;
	for (i = 0; i < n; i++)
		total = align_up(total, a) + it[i].keylen + 1;
	for (i = 0; i < n; i++)
		total = align_up(total, a) + it[i].vallen + 1;
	for (i = 0; i < nseg; i++)
		total = align_up(total, a) + strlen(sd->seg[i]) + 1;
	for (i = 0; i < nsd; i++)
		total = align_up(total, a) + sd->orig[i].textlen + 1;
	for (i = 0; i < nsd; i++)
		total = align_up(total, a) + sd->trans[i].textlen + 1;
	img = xcalloc(total, 1);

	put32(img, (uint32_t)MO_MAGIC, big);
	put32(img + 4, nsd > 0 ? (uint32_t)sd->revision : 0, big);
	put32(img + 8, (uint32_t)n, big);
	put32(img + 12, (uint32_t)otab, big);
	put32(img + 16, (uint32_t)ttab, big);
	put32(img + 20, hs, big);
	put32(img + 24, (uint32_t)htab, big);
	if (nsd > 0) {
		put32(img + 28, (uint32_t)nseg, big);
		put32(img + 32, (uint32_t)segtab, big);
		put32(img + 36, (uint32_t)nsd, big);
		put32(img + 40, (uint32_t)sdo, big);
		put32(img + 44, (uint32_t)sdt, big);
	}

	/* the structures of the system-dependent strings come first, with
	 * their text offsets filled in below */
	pos = sds;
	for (i = 0; i < nsd; i++) {
		put32(img + sdo + 4 * i, (uint32_t)pos, big);
		pos += sd_size(&sd->orig[i]);
	}
	for (i = 0; i < nsd; i++) {
		put32(img + sdt + 4 * i, (uint32_t)pos, big);
		pos += sd_size(&sd->trans[i]);
	}

	for (i = 0; i < n; i++) {
		p = img + otab + 8 * i;
		pos = align_up(pos, a);
		put32(p, (uint32_t)it[i].keylen, big);
		put32(p + 4, (uint32_t)pos, big);
		memcpy(img + pos, it[i].key, it[i].keylen);
		pos += it[i].keylen + 1;
	}
	for (i = 0; i < n; i++) {
		p = img + ttab + 8 * i;
		pos = align_up(pos, a);
		put32(p, (uint32_t)it[i].vallen, big);
		put32(p + 4, (uint32_t)pos, big);
		memcpy(img + pos, it[i].val, it[i].vallen);
		pos += it[i].vallen + 1;
	}
	for (i = 0; i < nseg; i++) {
		size_t l = strlen(sd->seg[i]);

		p = img + segtab + 8 * i;
		pos = align_up(pos, a);
		put32(p, (uint32_t)(l + 1), big);
		put32(p + 4, (uint32_t)pos, big);
		memcpy(img + pos, sd->seg[i], l);
		pos += l + 1;
	}
	for (i = 0; i < 2 * nsd; i++) {
		const struct mo_sdstr *s = i < nsd ? &sd->orig[i] :
		    &sd->trans[i - nsd];
		size_t k, off = get32(img + (i < nsd ? sdo + 4 * i :
		    sdt + 4 * (i - nsd)), big);

		pos = align_up(pos, a);
		memcpy(img + pos, s->text, s->textlen);
		put32(img + off, (uint32_t)pos, big);
		for (k = 0; k < s->npart; k++) {
			put32(img + off + 4 + 8 * k,
			    (uint32_t)s->part[k].size, big);
			put32(img + off + 8 + 8 * k,
			    (uint32_t)s->part[k].ref, big);
		}
		pos += s->textlen + 1;
	}
	if (hs > 0) {
		hash = xcalloc(hs, sizeof *hash);
		for (i = 0; i < n; i++) {
			unsigned long h = mo_hash(it[i].key);
			unsigned idx = (unsigned)(h % hs);
			unsigned incr = 1 + (unsigned)(h % (hs - 2));

			while (hash[idx] != 0)
				idx = (idx + incr) % hs;
			hash[idx] = (uint32_t)(i + 1);
		}
		for (i = 0; i < hs; i++)
			put32(img + htab + 4 * i, hash[i], big);
		free(hash);
	}
	rc = fwrite(img, 1, total, f) == total ? 0 : -1;
	free(img);
	return rc;
}

int
mo_read(const unsigned char *d, size_t len, struct mo_item **items, size_t *np)
{
	int big;
	uint32_t n, o, t, i;
	struct mo_item *v;

	if (len < 28)
		return -1;
	if (get32(d, 0) == MO_MAGIC)
		big = 0;
	else if (get32(d, 1) == MO_MAGIC)
		big = 1;
	else
		return -1;
	n = get32(d + 8, big);
	o = get32(d + 12, big);
	t = get32(d + 16, big);
	if ((uint64_t)o + 8 * (uint64_t)n > len ||
	    (uint64_t)t + 8 * (uint64_t)n > len)
		return -1;
	v = xcalloc(n, sizeof *v);
	for (i = 0; i < n; i++) {
		uint32_t ol = get32(d + o + 8 * (size_t)i, big);
		uint32_t oo = get32(d + o + 8 * (size_t)i + 4, big);
		uint32_t tl = get32(d + t + 8 * (size_t)i, big);
		uint32_t to = get32(d + t + 8 * (size_t)i + 4, big);

		if ((uint64_t)oo + ol + 1 > len ||
		    (uint64_t)to + tl + 1 > len) {
			free(v);
			return -1;
		}
		v[i].key = (const char *)d + oo;
		v[i].keylen = ol;
		v[i].val = (const char *)d + to;
		v[i].vallen = tl;
	}
	*items = v;
	*np = n;
	return 0;
}
